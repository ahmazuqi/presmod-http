#include "samp_bridge.h"
#include "aml.h"
#include "util.h"

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>

namespace sx::samp {

namespace {

// -------------------------------------------------------------------------
// RakNet BitStream minimal — hanya ReadString yang dibutuhkan.
// Layout BitStream: offset 0 = data ptr, offset 8 = readOffset (bits).
// -------------------------------------------------------------------------
struct BitStream {
    uint8_t*  data;
    uint32_t  dataSize;      // in bits (numberOfBitsAllocated)
    uint32_t  readOffset;    // in bits
    // ... lebih banyak field, tapi kita hanya butuh readOffset dan data
};

// Baca encoded string SA-MP dari BitStream:
// 1 byte panjang N, diikuti N byte teks.
static bool ReadSAMPString(BitStream* bs, char* buf, size_t bufSize) {
    if (!bs || !buf || bufSize < 1) return false;
    // readOffset dalam bits
    size_t byteOff = bs->readOffset / 8;
    uint8_t* p = bs->data + byteOff;
    uint8_t len = p[0];
    if (len == 0 || len >= bufSize) return false;
    memcpy(buf, p + 1, len);
    buf[len] = '\0';
    return true;
}

// -------------------------------------------------------------------------
// Chat filter — dipanggil dengan teks pesan dari server
// -------------------------------------------------------------------------
ChatFilter g_filter = nullptr;
bool g_sawChat = false;

// -------------------------------------------------------------------------
// Send state
// -------------------------------------------------------------------------
enum class SendArgs { ThisText, Text };
SendArgs    g_sendArgs  = SendArgs::ThisText;
uintptr_t   g_sendFn    = 0;
uintptr_t   g_sendThis  = 0;

// -------------------------------------------------------------------------
// Hook state
// -------------------------------------------------------------------------
bool     g_hooked    = false;
bool     g_warned    = false;
uint32_t g_firstTry  = 0;
uint32_t g_hookTime  = 0;

// -------------------------------------------------------------------------
// Hook: ClientMessage(RakNet::BitStream&)
// Signature: void ClientMessage(RakNet::BitStream&)  — C function (non-member)
// -------------------------------------------------------------------------
void* g_origClientMsg = nullptr;

void HookClientMessage(BitStream* bs) {
    // Panggil original dulu
    reinterpret_cast<void(*)(BitStream*)>(g_origClientMsg)(bs);

    // Baca teks dari BitStream untuk filter
    char buf[256];
    if (ReadSAMPString(bs, buf, sizeof buf)) {
        g_sawChat = true;
        if (g_filter) g_filter(buf);
    }
}

// -------------------------------------------------------------------------
// Resolve symbol atau offset dari config
// -------------------------------------------------------------------------
uintptr_t Resolve(const std::string& lib, const char* symKey, const char* offKey) {
    std::string sym = aml::CfgString("samp", symKey, "");
    if (!sym.empty()) {
        uintptr_t a = aml::Sym(lib.c_str(), sym.c_str());
        if (!a) a = aml::Sym("libMultiSA.so", sym.c_str());
        if (a) return a;
    }
    std::string off = aml::CfgString("samp", offKey, "0");
    uintptr_t offset = static_cast<uintptr_t>(std::strtoul(off.c_str(), nullptr, 16));
    if (!offset) return 0;
    uintptr_t base = aml::LibBase(lib.c_str());
    return base ? base + offset : 0;
}

} // namespace

bool Init(ChatFilter filter) {
    if (g_hooked) return true;
    if (!g_firstTry) g_firstTry = Ticks();

    std::string lib = aml::CfgString("samp", "library", "libsamp.so");
    if (!aml::LibBase(lib.c_str())) {
        // Coba libMultiSA.so sebagai fallback
        if (!aml::LibBase("libMultiSA.so")) return false;
        lib = "libMultiSA.so";
    }

    // ---- Chat hook: ClientMessage(RakNet::BitStream&) ----
    // Ini yang membawa semua pesan teks dari server termasuk #SX:
    uintptr_t chatFn = aml::Sym(lib.c_str(), "_Z13ClientMessageRN6RakNet9BitStreamE");
    if (!chatFn) chatFn = aml::Sym("libMultiSA.so", "_Z13ClientMessageRN6RakNet9BitStreamE");

    // Fallback ke chat_symbol dari config jika ClientMessage tidak ditemukan
    if (!chatFn) chatFn = Resolve(lib, "chat_symbol", "chat_offset");

    // ---- Send: SAMPNetwork::SendChatCommand(const char*) ----
    g_sendFn   = Resolve(lib, "send_symbol", "send_offset");
    g_sendThis = Resolve(lib, "send_this_symbol", "send_this_offset");
    g_sendArgs = aml::CfgString("samp", "send_args", "this_text") == "text"
                 ? SendArgs::Text : SendArgs::ThisText;

    if (!chatFn || !g_sendFn) {
        if (!g_warned && Ticks() - g_firstTry > 10000) {
            g_warned = true;
            Log("samp bridge: chat=0x%X send=0x%X — not configured, see net.aufaaaq.sampx.ini",
                (unsigned)chatFn, (unsigned)g_sendFn);
        }
        return false;
    }

    g_filter = filter;
    g_hooked = aml::Hook(chatFn,
                         reinterpret_cast<void*>(&HookClientMessage),
                         &g_origClientMsg);
    if (g_hooked) g_hookTime = Ticks();
    Log("samp bridge %s (%s, clientmsg 0x%X, send 0x%X)",
        g_hooked ? "ready" : "failed", lib.c_str(),
        (unsigned)chatFn, (unsigned)g_sendFn);
    return g_hooked;
}

bool IsConnected() {
    if (!g_hooked) return false;
    // Fallback: jika tidak ada chat masuk dalam 5 detik, anggap connected
    if (!g_sawChat && g_hookTime && Ticks() - g_hookTime > 5000) {
        g_sawChat = true;
        Log("samp bridge: no chat received after 5s, assuming connected");
    }
    return g_sawChat;
}

void SendCommand(const char* text) {
    if (!g_sendFn) {
        Log("SendCommand: g_sendFn=0, skip '%s'", text);
        return;
    }
    if (g_sendArgs == SendArgs::Text) {
        reinterpret_cast<void(*)(const char*)>(g_sendFn)(text);
        return;
    }
    // this_text: deref g_sendThis untuk dapat SAMPNetwork*
    void* self = nullptr;
    if (g_sendThis) {
        void* deref = *reinterpret_cast<void**>(g_sendThis);
        self = deref ? deref : reinterpret_cast<void*>(g_sendThis);
    }
    if (!self) {
        Log("SendCommand: self=null, skip '%s'", text);
        return;
    }
    reinterpret_cast<void(*)(void*, const char*)>(g_sendFn)(self, text);
}

} // namespace sx::samp
