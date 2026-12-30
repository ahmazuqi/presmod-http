#include "samp_bridge.h"
#include "aml.h"
#include "util.h"

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>

namespace sx::samp {

namespace {

ChatFilter g_filter  = nullptr;
bool g_sawChat       = false;
bool g_hooked        = false;
bool g_warned        = false;
uint32_t g_firstTry  = 0;
uint32_t g_hookTime  = 0;

// -----------------------------------------------------------------------
// send: ClientCMD::CheckAndRunCommand(const std::string&)
// Ini yang dipakai keyboard sistem Android — terbukti mengirim command.
// Signature: void(this, const std::string&)
// -----------------------------------------------------------------------
uintptr_t g_sendFn   = 0;
uintptr_t g_sendThis = 0;  // tidak dipakai (static/global), tapi tetap disimpan

// -----------------------------------------------------------------------
// Hook: Java::addClientMessage(const std::string& text, const ImColor& color)
// Dipanggil setelah server message di-decode, teks sudah siap.
// Signature ARM: r0=this(Java*), r1=&text(std::string*), r2=&color(ImColor*)
// -----------------------------------------------------------------------
void* g_origAddClientMsg = nullptr;

// Baca teks dari std::string Android libc++ (SSO-aware)
static const char* ReadStdString(void* str_ptr) {
    if (!str_ptr) return nullptr;
    // libc++ std::string layout (32-bit ARM):
    //   offset 0: union { char[12] SSO_buf ; char* long_ptr }
    //   offset 11 (0x0B): size/cap marker — bit 0 set = short string
    //   short: data di offset 0, size di offset 11 >> 1
    //   long : data di offset 0 (ptr), size di offset 4
    uint8_t* p = reinterpret_cast<uint8_t*>(str_ptr);
    bool is_short = (p[11] & 0x01) == 0;  // libc++ SSO: low bit of [11] = 0 for short
    if (is_short) {
        // inline data mulai offset 0
        return reinterpret_cast<const char*>(p);
    } else {
        // long: ptr di offset 0
        char** pptr = reinterpret_cast<char**>(str_ptr);
        return pptr[0];
    }
}

void HookAddClientMessage(void* self, void* str_ptr, void* color_ptr) {
    // Panggil original dulu — tampilkan pesan ke layar seperti biasa
    reinterpret_cast<void(*)(void*, void*, void*)>(g_origAddClientMsg)(self, str_ptr, color_ptr);

    const char* text = ReadStdString(str_ptr);
    if (!text || text[0] == '\0') return;

    g_sawChat = true;
    if (g_filter) g_filter(text);
}

// -----------------------------------------------------------------------
// send: ClientCMD::CheckAndRunCommand(const std::string& cmd)
// Buat std::string sementara di stack dan panggil fungsi.
// -----------------------------------------------------------------------
struct StdString {
    union {
        char   sso[12];
        char*  ptr;
    };
    uint32_t size;
    uint32_t cap;  // cap | 1 jika long
};

void SendViaCheckAndRun(uintptr_t fn, const char* text) {
    size_t len = strlen(text);
    StdString s;
    memset(&s, 0, sizeof s);
    if (len < 12) {
        // SSO: data inline
        memcpy(s.sso, text, len);
        s.sso[11] = 0;        // short string marker
        s.size = static_cast<uint32_t>(len << 1); // libc++ size in high bits of [11] area
    } else {
        s.ptr  = const_cast<char*>(text);
        s.size = static_cast<uint32_t>(len);
        s.cap  = static_cast<uint32_t>(len) | 1; // long string marker
    }
    // ClientCMD::CheckAndRunCommand tidak butuh 'this' yang valid —
    // fungsinya hampir static, tapi ada pointer 'this'. Pakai null; kalau
    // crash ganti ke g_sendThis.
    void* fake_this = g_sendThis ? reinterpret_cast<void*>(g_sendThis) : nullptr;
    reinterpret_cast<void(*)(void*, StdString*)>(fn)(fake_this, &s);
}

} // namespace

bool Init(ChatFilter filter) {
    if (g_hooked) return true;
    if (!g_firstTry) g_firstTry = Ticks();

    std::string lib = aml::CfgString("samp", "library", "libsamp.so");
    if (!aml::LibBase(lib.c_str())) {
        if (!aml::LibBase("libMultiSA.so")) return false;
        lib = "libMultiSA.so";
    }

    // Chat hook: Java::addClientMessage(const std::string&, const ImColor&)
    uintptr_t chatFn = aml::Sym(lib.c_str(),
        "_ZN4Java16addClientMessageERKNSt6__ndk112basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEERK7ImColor");
    if (!chatFn)
        chatFn = aml::Sym("libMultiSA.so",
        "_ZN4Java16addClientMessageERKNSt6__ndk112basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEERK7ImColor");

    // Send: ClientCMD::CheckAndRunCommand(const std::string&)
    g_sendFn = aml::Sym(lib.c_str(),
        "_ZN9ClientCMD18CheckAndRunCommandERKNSt6__ndk112basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEE");
    if (!g_sendFn)
        g_sendFn = aml::Sym("libMultiSA.so",
        "_ZN9ClientCMD18CheckAndRunCommandERKNSt6__ndk112basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEE");

    if (!chatFn || !g_sendFn) {
        if (!g_warned && Ticks() - g_firstTry > 10000) {
            g_warned = true;
            Log("samp bridge: chat=0x%X send=0x%X — symbols not found in %s",
                (unsigned)chatFn, (unsigned)g_sendFn, lib.c_str());
        }
        return false;
    }

    g_filter = filter;
    g_hooked = aml::Hook(chatFn,
                         reinterpret_cast<void*>(&HookAddClientMessage),
                         &g_origAddClientMsg);
    if (g_hooked) g_hookTime = Ticks();
    Log("samp bridge %s (%s, addClientMsg 0x%X, sendCmd 0x%X)",
        g_hooked ? "ready" : "failed", lib.c_str(),
        (unsigned)chatFn, (unsigned)g_sendFn);
    return g_hooked;
}

bool IsConnected() {
    if (!g_hooked) return false;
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
    SendViaCheckAndRun(g_sendFn, text);
}

} // namespace sx::samp
