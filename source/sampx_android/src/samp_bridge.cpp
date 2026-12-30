#include "samp_bridge.h"
#include "aml.h"
#include "util.h"

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>

namespace sx::samp {

namespace {

// Hapus struct BitStream minimal yang sudah tidak dipakai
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
// Hook: Chat::addClientMessage(const std::string& text, const ImColor& color)
// Dipanggil setelah server message di-decode — teks sudah siap pakai.
// Signature ARM: r0 = this (Chat*), r1 = &text (std::string*), r2 = &color
// std::string layout: [0..7] = data ptr atau inline buf, [8..11] = size, ...
// Untuk small string optimization: jika size <= 15, data inline di offset 0.
// -------------------------------------------------------------------------
void* g_origAddClientMsg = nullptr;

void HookAddClientMessage(void* self, void* str_ptr, void* color_ptr) {
    // Panggil original dulu
    reinterpret_cast<void(*)(void*, void*, void*)>(g_origAddClientMsg)(self, str_ptr, color_ptr);

    if (!str_ptr) return;
    // std::string: 3 kemungkinan layout (SSO):
    //   offset 0 = char* data (long string) ATAU inline buffer (short string)
    //   offset 8 = size (uint32_t atau uint64_t)
    // Cara aman: baca size dulu, lalu tentukan pointer data
    uintptr_t* sptr = reinterpret_cast<uintptr_t*>(str_ptr);
    size_t sz = static_cast<size_t>(sptr[1]) & 0xFFFFFF; // cap 16MB
    if (sz == 0 || sz > 2048) return;

    const char* data = nullptr;
    // SSO threshold Android libc++ = 22 (or 15) — coba baca sebagai pointer dulu
    // Kalau pointer valid (bukan stack noise), pakai itu
    uintptr_t maybe_ptr = sptr[0];
    if (maybe_ptr > 0x1000) {
        data = reinterpret_cast<const char*>(maybe_ptr);
    } else {
        // inline buffer mulai dari offset 0
        data = reinterpret_cast<const char*>(str_ptr);
    }

    if (!data) return;
    g_sawChat = true;
    if (g_filter) g_filter(data);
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

    // ---- Chat hook: Chat::addClientMessage(const std::string&, const ImColor&) ----
    // Dipanggil setelah decode — teks sudah siap, tidak perlu baca BitStream.
    uintptr_t chatFn = aml::Sym(lib.c_str(), "_ZN4Chat16addClientMessageERKNSt6__ndk112basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEERK7ImColor");
    if (!chatFn) chatFn = aml::Sym("libMultiSA.so", "_ZN4Chat16addClientMessageERKNSt6__ndk112basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEERK7ImColor");
    // Fallback ke chat_symbol dari config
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
                         reinterpret_cast<void*>(&HookAddClientMessage),
                         &g_origAddClientMsg);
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
