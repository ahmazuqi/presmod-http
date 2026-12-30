#include "samp_bridge.h"
#include "aml.h"
#include "util.h"

#include <cstdint>
#include <cstdlib>
#include <string>

namespace sx::samp {

namespace {

enum class ChatArgs { ThisText, ThisColorText, ThisTextColor, Text };
enum class SendArgs { ThisText, Text };

ChatFilter g_filter = nullptr;
ChatArgs g_chatArgs = ChatArgs::ThisText;
SendArgs g_sendArgs = SendArgs::ThisText;
uintptr_t g_sendFn = 0;
uintptr_t g_sendThis = 0;
bool g_hooked = false;
bool g_sawChat = false;
bool g_warned = false;
uint32_t g_firstTry = 0;
uint32_t g_hookTime = 0;  // waktu hook terpasang — fallback jika tidak ada chat

void* g_origChat = nullptr;

bool Filter(const char* text) {
    g_sawChat = true;
    return g_filter && text && g_filter(text);
}

void HookThisText(void* self, const char* text) {
    if (Filter(text)) return;
    reinterpret_cast<void (*)(void*, const char*)>(g_origChat)(self, text);
}

void HookThisColorText(void* self, uint32_t color, const char* text) {
    if (Filter(text)) return;
    reinterpret_cast<void (*)(void*, uint32_t, const char*)>(g_origChat)(self, color, text);
}

void HookThisTextColor(void* self, const char* text, uint32_t color) {
    if (Filter(text)) return;
    reinterpret_cast<void (*)(void*, const char*, uint32_t)>(g_origChat)(self, text, color);
}

void HookText(const char* text) {
    if (Filter(text)) return;
    reinterpret_cast<void (*)(const char*)>(g_origChat)(text);
}

uintptr_t Resolve(const std::string& lib, const char* symKey, const char* offKey) {
    std::string sym = aml::CfgString("samp", symKey, "");
    if (!sym.empty()) {
        if (uintptr_t a = aml::Sym(lib.c_str(), sym.c_str())) return a;
    }
    std::string off = aml::CfgString("samp", offKey, "0");
    uintptr_t offset = static_cast<uintptr_t>(std::strtoul(off.c_str(), nullptr, 16));
    if (!offset) return 0;
    uintptr_t base = aml::LibBase(lib.c_str());
    return base ? base + offset : 0;
}

ChatArgs ParseChatArgs(const std::string& s) {
    if (s == "this_color_text") return ChatArgs::ThisColorText;
    if (s == "this_text_color") return ChatArgs::ThisTextColor;
    if (s == "text") return ChatArgs::Text;
    return ChatArgs::ThisText;
}

void* ChatHookFn(ChatArgs a) {
    switch (a) {
    case ChatArgs::ThisColorText: return reinterpret_cast<void*>(&HookThisColorText);
    case ChatArgs::ThisTextColor: return reinterpret_cast<void*>(&HookThisTextColor);
    case ChatArgs::Text: return reinterpret_cast<void*>(&HookText);
    default: return reinterpret_cast<void*>(&HookThisText);
    }
}

}

bool Init(ChatFilter filter) {
    if (g_hooked) return true;
    if (!g_firstTry) g_firstTry = Ticks();
    std::string lib = aml::CfgString("samp", "library", "libsamp.so");
    if (!aml::LibBase(lib.c_str())) return false;

    uintptr_t chat = Resolve(lib, "chat_symbol", "chat_offset");
    g_sendFn = Resolve(lib, "send_symbol", "send_offset");
    g_sendThis = Resolve(lib, "send_this_symbol", "send_this_offset");
    g_chatArgs = ParseChatArgs(aml::CfgString("samp", "chat_args", "this_text"));
    g_sendArgs = aml::CfgString("samp", "send_args", "this_text") == "text" ? SendArgs::Text : SendArgs::ThisText;

    if (!chat || !g_sendFn) {
        // Fallback: coba Keyboard::submit dari libMultiSA sebagai chat hook
        // dan send function sekaligus.
        uintptr_t kbSubmit = aml::Sym(lib.c_str(), "_ZN8Keyboard6submitERKNSt6__ndk112basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEE");
        if (!kbSubmit) kbSubmit = aml::Sym("libMultiSA.so", "_ZN8Keyboard6submitERKNSt6__ndk112basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEE");
        if (kbSubmit) {
            // Keyboard::submit(const std::string&) — this_text style
            chat = kbSubmit;
            g_sendFn = kbSubmit;
            g_chatArgs = ChatArgs::ThisText;
            g_sendArgs = SendArgs::ThisText;
            Log("using Keyboard::submit as chat/send fallback");
        }
    }

    if (!chat || !g_sendFn) {
        if (!g_warned && Ticks() - g_firstTry > 10000) {
            g_warned = true;
            Log("%s found but chat/send addresses are not configured, see sampx.ini", lib.c_str());
        }
        return false;
    }

    g_filter = filter;
    g_hooked = aml::Hook(chat, ChatHookFn(g_chatArgs), &g_origChat);
    if (g_hooked) g_hookTime = Ticks();
    Log("samp bridge %s (%s, chat 0x%X, send 0x%X)", g_hooked ? "ready" : "failed", lib.c_str(), static_cast<unsigned>(chat), static_cast<unsigned>(g_sendFn));
    return g_hooked;
}

bool IsConnected() {
    if (!g_hooked) return false;
    // Fallback: jika tidak ada chat masuk dalam 5 detik setelah hook terpasang,
    // anggap sudah terhubung — server sepi atau pesan pertama terlewat.
    if (!g_sawChat && g_hookTime && Ticks() - g_hookTime > 5000) {
        g_sawChat = true;
        Log("samp bridge: no chat received after 5s, assuming connected");
    }
    return g_sawChat;
}

void SendCommand(const char* text) {
    if (!g_sendFn) return;
    if (g_sendArgs == SendArgs::Text) {
        reinterpret_cast<void (*)(const char*)>(g_sendFn)(text);
        return;
    }
    // this_text: ambil this pointer dari g_sendThis sebagai pointer-ke-pointer
    void* self = nullptr;
    if (g_sendThis) {
        // pNetwork adalah pointer langsung ke SAMPNetwork*, bukan pointer-ke-pointer
        self = reinterpret_cast<void*>(g_sendThis);
        // Jika nilai di alamat itu adalah pointer lain (pointer-ke-pointer), deref sekali
        void* deref = *reinterpret_cast<void**>(g_sendThis);
        if (deref) self = deref;
    }
    if (!self) {
        Log("SendCommand: self is null, cannot send '%s'", text);
        return;
    }
    // Buat std::string di stack dan panggil fungsi
    // Fungsi yang accept const std::string& dari C++ tidak bisa dipanggil
    // langsung dengan (void*, const char*) — gunakan SendChatCommand(const char*)
    // yang ada di SAMPNetwork sebagai static-style call dengan this di r0
    reinterpret_cast<void (*)(void*, const char*)>(g_sendFn)(self, text);
}

}
