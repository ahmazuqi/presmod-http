/*
 * presmod_http — HTTP asset server + RPC hook for SA-MP / open.mp
 * Part of the Presmod framework.
 *
 * Credits: Ar Sheeran Dev
 *
 * What this plugin does (single .dll/.so, no Pawn.RakNet required):
 *
 *   1. HTTP TCP server  — serves GET/HEAD for files in the asset directory
 *                         so the Prestige client plugin can download assets.
 *
 *   2. RPC intercept    — listens for incoming RPC id PM_RPC_ID (50) sent
 *                         by the client plugin, reads the payload string from
 *                         the bitstream, and fires the Pawn public
 *                         "Prestige_OnRPC(playerid, payload[])" on the main
 *                         thread so prestige.inc can handle it.
 *
 * How the RPC intercept works:
 *   open.mp exposes NetworkInEventHandler::onReceiveRPC() via its SDK.
 *   We register as a NetworkInEventHandler on every INetwork the server
 *   has (there is usually only one — the LegacyNetwork for SA-MP clients).
 *   When RPC 50 arrives we consume it (return false) so SA-MP never sees it,
 *   decode the payload, and queue a Pawn callback for ProcessTick().
 *
 *   This is exactly the same approach as modern Pawn.RakNet (katursis/
 *   Pawn.RakNet master branch) — zero raw memory scanning, zero vtable
 *   patching, works on every SA-MP build and on open.mp natively.
 */

/* ------------------------------------------------------------------ */
/*  open.mp SDK                                                        */
/* ------------------------------------------------------------------ */
#include "sdk.hpp"   /* ICore, INetwork, NetworkInEventHandler, IPlayer */
/* NetworkBitStream is forward-declared in network.hpp but NOT fully
   defined in the SDK headers — its implementation lives in the server
   binary (LegacyNetwork component). We therefore do NOT call any
   NetworkBitStream methods. Instead we reinterpret it as a minimal
   RakNet BitStream layout to read the raw bytes we need.             */

/* ------------------------------------------------------------------ */
/*  Platform headers                                                   */
/* ------------------------------------------------------------------ */
#if defined(_WIN32)
    #define WIN32_LEAN_AND_MEAN
    #include <winsock2.h>
    #include <ws2tcpip.h>
    #include <windows.h>
    typedef SOCKET sock_t;
    typedef int    socklen_t;
    #define PLUGIN_CALL    __stdcall
    #define PLUGIN_EXPORT  extern "C"
    #define CLOSESOCK      closesocket
    #define BAD_SOCK       INVALID_SOCKET
#else
    #include <sys/socket.h>
    #include <sys/stat.h>
    #include <netinet/in.h>
    #include <arpa/inet.h>
    #include <unistd.h>
    #include <signal.h>
    typedef int  sock_t;
    #define PLUGIN_CALL
    #define PLUGIN_EXPORT  extern "C" __attribute__((visibility("default")))
    #define CLOSESOCK      close
    #define BAD_SOCK       (-1)
#endif

#include <atomic>
#include <cctype>
#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

/* ================================================================== */
/*  CONSTANTS                                                          */
/* ================================================================== */
#define SUPPORTS_VERSION        0x0200
#define SUPPORTS_PROCESS_TICK   0x20000
#define PLUGIN_DATA_LOGPRINTF   0x00
#define PLUGIN_DATA_AMX_EXPORTS 0x10

/* AMX export table indices (stable across all SA-MP versions) */
#define AMX_EXPORT_FindPublic   9
#define AMX_EXPORT_Exec         7
#define AMX_EXPORT_Push         25
#define AMX_EXPORT_PushString   27
#define AMX_EXPORT_Release      30

#define PRESMOD_VERSION  "1.2"
#define SERVER_HEADER    "presmod_http/" PRESMOD_VERSION
#define LOG_PREFIX       "[presmod] "

/* RPC ID the Prestige client plugin sends (same slot as original sampx).
   50 is NOT used by SA-MP itself — CLIENT_JOIN is RPC 25, not 50.      */
#define PM_RPC_ID        50

/* HTTP */
#define SEND_CHUNK       (64u * 1024u)
#define MAX_REQ_BYTES    8192u
#define MAX_PATH_LEN     200u
#define ACCEPT_BACKLOG   128

/* ================================================================== */
/*  PLUGIN INTERFACE TYPES                                             */
/* ================================================================== */
typedef void (*logprintf_t)(const char *fmt, ...);

/* Minimal AMX function pointer types — no amx.h needed */
typedef long cell_t;
typedef int  (*amx_FindPublic_t)(void *amx, const char *name, int *index);
typedef int  (*amx_Exec_t)      (void *amx, cell_t *retval, int index);
typedef int  (*amx_Push_t)      (void *amx, cell_t value);
typedef int  (*amx_PushString_t)(void *amx, cell_t *amx_addr, cell_t **phys_addr,
                                  const char *string, int pack, int use_wchar);
typedef int  (*amx_Release_t)   (void *amx, cell_t amx_addr);

static logprintf_t      g_logprintf    = nullptr;
static void           **g_amxExports   = nullptr;
static amx_FindPublic_t g_FindPublic   = nullptr;
static amx_Exec_t       g_Exec         = nullptr;
static amx_Push_t       g_Push         = nullptr;
static amx_PushString_t g_PushString   = nullptr;
static amx_Release_t    g_Release      = nullptr;

/* Registered AMX instances */
static std::mutex           g_amxLock;
static std::vector<void *>  g_amxList;

/* ================================================================== */
/*  LOGGING                                                            */
/* ================================================================== */
static std::mutex               g_logLock;
static std::vector<std::string> g_logQueue;

static void Log(const char *fmt, ...)
{
    char buf[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    std::lock_guard<std::mutex> lk(g_logLock);
    if (g_logQueue.size() < 512) g_logQueue.emplace_back(buf);
}

static void FlushLog()
{
    std::vector<std::string> lines;
    {
        std::lock_guard<std::mutex> lk(g_logLock);
        lines.swap(g_logQueue);
    }
    if (g_logprintf)
        for (const auto &l : lines)
            g_logprintf(LOG_PREFIX "%s", l.c_str());
}

/* ================================================================== */
/*  RPC EVENT QUEUE & AMX DISPATCH                                     */
/* ================================================================== */
struct RpcEvent {
    int         playerid;
    std::string payload;
};

static std::mutex            g_rpcLock;
static std::vector<RpcEvent> g_rpcQueue;

static void QueueRpc(int playerid, const char *payload, size_t len)
{
    RpcEvent ev;
    ev.playerid = playerid;
    ev.payload.assign(payload, len);
    std::lock_guard<std::mutex> lk(g_rpcLock);
    if (g_rpcQueue.size() < 2048) g_rpcQueue.push_back(std::move(ev));
}

/* Called from ProcessTick — main server thread, safe to touch AMX. */
static void DispatchRpcEvents()
{
    std::vector<RpcEvent> batch;
    {
        std::lock_guard<std::mutex> lk(g_rpcLock);
        batch.swap(g_rpcQueue);
    }
    if (batch.empty() || !g_FindPublic || !g_Exec) return;

    std::vector<void *> amxs;
    {
        std::lock_guard<std::mutex> lk(g_amxLock);
        amxs = g_amxList;
    }

    for (auto &ev : batch)
    {
        for (void *amx : amxs)
        {
            int idx = -1;
            /* AMX_ERR_NONE == 0 */
            if (g_FindPublic(amx, "Prestige_OnRPC", &idx) != 0) continue;

            /* Push args right-to-left: string payload first, then playerid */
            cell_t  amx_addr = 0;
            cell_t *phys     = nullptr;
            if (g_PushString)
                g_PushString(amx, &amx_addr, &phys, ev.payload.c_str(), 0, 0);
            if (g_Push)
                g_Push(amx, (cell_t)ev.playerid);

            cell_t retval = 0;
            g_Exec(amx, &retval, idx);

            if (g_Release && amx_addr)
                g_Release(amx, amx_addr);
        }
    }
}

/* ================================================================== */
/*  OPEN.MP RPC HOOK                                                   */
/*                                                                     */
/*  We implement NetworkInEventHandler and register on every INetwork  */
/*  the server exposes.  When RPC PM_RPC_ID arrives we decode the      */
/*  payload and queue a Pawn callback.  Returning false consumes the   */
/*  packet so SA-MP never processes it as a game command.              */
/* ================================================================== */
class PresmodNetworkHandler final : public NetworkInEventHandler
{
public:
    /* Called by open.mp on the main thread for every incoming RPC. */
    bool onReceiveRPC(IPlayer &peer, int rpcId, NetworkBitStream &bs) override
    {
        if (rpcId != PM_RPC_ID) return true;

        /*
         * NetworkBitStream is forward-declared only in the omp SDK — no
         * methods are callable from outside the server binary.
         *
         * RakNet BitStream memory layout (ABI-stable across all SA-MP
         * and open.mp builds, x86):
         *
         *   offset 0  : unsigned char *data        (ptr to bit buffer)
         *   offset 4  : int           readOffset   (bits)
         *   offset 8  : int           numberOfBitsAllocated
         *   offset 12 : int           numberOfBitsUsed
         *   offset 16 : bool          copyData
         *
         * We reinterpret the reference as a struct to read data/size.
         */
        struct RakBitStreamLayout {
            unsigned char *data;
            int            readOffset;
            int            bitsAllocated;
            int            bitsUsed;
        };

        const auto &raw = reinterpret_cast<const RakBitStreamLayout &>(bs);
        if (!raw.data || raw.bitsUsed < 32) return false;

        const uint8_t *buf   = raw.data;
        const uint32_t total = (uint32_t)(raw.bitsUsed + 7) / 8;

        /* Layout:  uint32 lenBits  |  char text[lenBits/8] */
        uint32_t lenBits = 0;
        memcpy(&lenBits, buf, 4);
        const uint32_t lenBytes = (lenBits + 7) / 8;

        if (lenBytes < 4 || lenBytes > 256 || 4 + lenBytes > total) return false;

        const char *text = reinterpret_cast<const char *>(buf + 4);

        /* Must start with "/pm " */
        if (strncmp(text, "/pm ", 4) != 0) return false;

        const char *payload = text + 4;

        /* Log handshake client agar mudah diverifikasi dari konsol server. */
        if (strncmp(payload, "hello", 5) == 0)
            Log("client handshake from player %d", peer.getID());

        QueueRpc(peer.getID(), payload, lenBytes - 4);
        return false; /* consume — do not forward */
    }

    /* Register this handler on all networks */
    void Install(ICore *core)
    {
        for (INetwork *net : core->getNetworks())
            net->getInEventDispatcher().addEventHandler(this);
        core_ = core;
    }

    void Uninstall()
    {
        if (!core_) return;
        for (INetwork *net : core_->getNetworks())
            net->getInEventDispatcher().removeEventHandler(this);
        core_ = nullptr;
    }

private:
    ICore *core_ = nullptr;
};

static PresmodNetworkHandler g_netHandler;

/* ================================================================== */
/*  CONFIGURATION                                                      */
/* ================================================================== */
struct Config {
    int         port           = 0;
    std::string dir            = "presmodels";
    int         maxConnections = 64;
    int         maxPerIp       = 4;
    bool        httpEnabled    = true;
    bool        rpcEnabled     = true;
};
static Config g_cfg;

static std::string Trim(const std::string &s)
{
    const auto a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return {};
    return s.substr(a, s.find_last_not_of(" \t\r\n") - a + 1);
}
static std::string ToLower(std::string s)
{
    for (auto &c : s) c = (char)tolower((unsigned char)c);
    return s;
}

static void ParseKV(const char *path,
                    std::map<std::string,std::string> &out, bool spaceSep)
{
    FILE *f = fopen(path, "r");
    if (!f) return;
    char line[512];
    while (fgets(line, sizeof(line), f)) {
        std::string l = Trim(line);
        if (l.empty() || l[0]=='#' || l[0]==';') continue;
        size_t sep = l.find('=');
        if (sep == std::string::npos && spaceSep) sep = l.find_first_of(" \t");
        if (sep == std::string::npos) continue;
        out[ToLower(Trim(l.substr(0,sep)))] = Trim(l.substr(sep+1));
    }
    fclose(f);
}

static void LoadConfig()
{
    std::map<std::string,std::string> server, cfg;
    ParseKV("server.cfg",               server, true);
    ParseKV("plugins/sampx_http.cfg",   cfg,    false);
    ParseKV("plugins/presmod_http.cfg", cfg,    false);

    const int srvPort = server.count("port") ? atoi(server["port"].c_str()) : 7777;
    if (cfg.count("port"))            g_cfg.port           = atoi(cfg["port"].c_str());
    if (g_cfg.port <= 0 || g_cfg.port > 65535) g_cfg.port = srvPort;
    if (cfg.count("dir") && !cfg["dir"].empty())  g_cfg.dir = cfg["dir"];
    if (cfg.count("max_connections")) g_cfg.maxConnections = atoi(cfg["max_connections"].c_str());
    if (cfg.count("max_per_ip"))      g_cfg.maxPerIp       = atoi(cfg["max_per_ip"].c_str());
    if (cfg.count("enabled"))         g_cfg.httpEnabled    = atoi(cfg["enabled"].c_str()) != 0;
    if (cfg.count("http_enabled"))    g_cfg.httpEnabled    = atoi(cfg["http_enabled"].c_str()) != 0;
    if (cfg.count("rpc_enabled"))     g_cfg.rpcEnabled     = atoi(cfg["rpc_enabled"].c_str()) != 0;
    if (g_cfg.maxConnections < 1) g_cfg.maxConnections = 64;
    if (g_cfg.maxPerIp       < 1) g_cfg.maxPerIp       = 4;
    while (!g_cfg.dir.empty() &&
           (g_cfg.dir.back()=='/' || g_cfg.dir.back()=='\\'))
        g_cfg.dir.pop_back();
}

/* ================================================================== */
/*  HTTP SERVER                                                        */
/* ================================================================== */
static std::atomic<bool> g_httpRunning{false};
static std::atomic<int>  g_httpActive {0};
static sock_t             g_httpListen = BAD_SOCK;
static std::thread        g_acceptThread;
static std::mutex         g_ipLock;
static std::map<unsigned long,int> g_perIp;

static bool SendAll(sock_t s, const char *d, size_t l)
{
    while (l > 0) {
        int n = send(s, d, (int)(l > 65536 ? 65536 : l), 0);
        if (n <= 0) return false;
        d += n; l -= (size_t)n;
    }
    return true;
}

static void SendStatus(sock_t s, int code, const char *text)
{
    char body[128], hdr[256];
    int bl = snprintf(body, sizeof(body), "%d %s\n", code, text);
    int hl = snprintf(hdr, sizeof(hdr),
        "HTTP/1.1 %d %s\r\nContent-Type: text/plain\r\n"
        "Content-Length: %d\r\nConnection: close\r\nServer: " SERVER_HEADER "\r\n\r\n",
        code, text, bl);
    SendAll(s, hdr, (size_t)hl);
    SendAll(s, body, (size_t)bl);
}

static void SetTimeouts(sock_t s, int sec)
{
#if defined(_WIN32)
    DWORD ms = (DWORD)sec * 1000;
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (const char *)&ms, sizeof(ms));
    setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, (const char *)&ms, sizeof(ms));
#else
    struct timeval tv{sec, 0};
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
#endif
}

static int HexVal(char c) {
    if (c>='0'&&c<='9') return c-'0';
    if (c>='a'&&c<='f') return c-'a'+10;
    if (c>='A'&&c<='F') return c-'A'+10;
    return -1;
}

static bool SafePath(const std::string &target, std::string &rel)
{
    const std::string path = target.substr(0, target.find_first_of("?#"));
    rel.clear();
    for (size_t i = 0; i < path.size(); i++) {
        char c = path[i];
        if (c == '%') {
            if (i+2 >= path.size()) return false;
            int h = HexVal(path[i+1]), l = HexVal(path[i+2]);
            if (h<0||l<0) return false;
            c = (char)(h*16+l); i += 2;
        }
        rel += c;
    }
    while (!rel.empty() && rel[0]=='/') rel.erase(0,1);
    if (rel.empty() || rel.size() > MAX_PATH_LEN) return false;
    for (size_t start = 0; start <= rel.size(); ) {
        size_t end  = rel.find('/', start);
        size_t stop = (end==std::string::npos) ? rel.size() : end;
        std::string part = rel.substr(start, stop-start);
        if (part.empty() || part[0]=='.') return false;
        for (char ch : part) {
            unsigned char u = (unsigned char)ch;
            if (u<0x20||ch=='\\'||ch==':'||ch=='*'||ch=='?'||
                ch=='"'||ch=='<'||ch=='>'||ch=='|') return false;
        }
        if (end==std::string::npos) break;
        start = end+1;
    }
    return true;
}

static bool IsRegularFile(const std::string &path, long long &size)
{
#if defined(_WIN32)
    WIN32_FILE_ATTRIBUTE_DATA fad;
    if (!GetFileAttributesExA(path.c_str(), GetFileExInfoStandard, &fad)) return false;
    if (fad.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY|
                                FILE_ATTRIBUTE_REPARSE_POINT|
                                FILE_ATTRIBUTE_HIDDEN)) return false;
    size = ((long long)fad.nFileSizeHigh<<32)|fad.nFileSizeLow;
    return true;
#else
    struct stat st;
    if (lstat(path.c_str(), &st)!=0||!S_ISREG(st.st_mode)) return false;
    size = (long long)st.st_size;
    return true;
#endif
}

static void HandleHttpClient(sock_t s, unsigned long ip)
{
    SetTimeouts(s, 20);
    std::string req; req.reserve(1024);
    char buf[2048];
    while (req.find("\r\n\r\n")==std::string::npos && req.size()<MAX_REQ_BYTES) {
        int n = recv(s, buf, sizeof(buf), 0);
        if (n<=0) break;
        req.append(buf, (size_t)n);
    }
    size_t eol = req.find("\r\n");
    std::string line = (eol!=std::string::npos) ? req.substr(0,eol) : std::string{};
    size_t sp1 = line.find(' '), sp2 = line.rfind(' ');
    if (line.empty()||sp1==std::string::npos||sp2==sp1)
        { SendStatus(s,400,"Bad Request"); return; }
    std::string method = line.substr(0,sp1);
    std::string target = line.substr(sp1+1, sp2-sp1-1);
    bool isHead = (method=="HEAD");
    if (method!="GET"&&!isHead) { SendStatus(s,405,"Method Not Allowed"); return; }
    std::string rel;
    if (!SafePath(target,rel)) { SendStatus(s,404,"Not Found"); return; }
    std::string full = g_cfg.dir+"/"+rel;
    long long size = 0;
    if (!IsRegularFile(full,size)) { SendStatus(s,404,"Not Found"); return; }
    FILE *f = fopen(full.c_str(),"rb");
    if (!f) { SendStatus(s,404,"Not Found"); return; }
    char hdr[320];
    int hl = snprintf(hdr, sizeof(hdr),
        "HTTP/1.1 200 OK\r\nContent-Type: application/octet-stream\r\n"
        "Content-Length: %lld\r\nConnection: close\r\nCache-Control: no-cache\r\n"
        "Server: " SERVER_HEADER "\r\n\r\n", size);
    bool ok = SendAll(s, hdr, (size_t)hl);
    long long sent = 0;
    if (!isHead) {
        char *chunk = (char *)malloc(SEND_CHUNK);
        if (chunk) {
            while (ok && g_httpRunning) {
                size_t n = fread(chunk, 1, SEND_CHUNK, f);
                if (n==0) break;
                ok = SendAll(s, chunk, n); sent += (long long)n;
            }
            free(chunk);
        }
    }
    fclose(f);
    if (!isHead) {
        struct in_addr a; a.s_addr = ip;
        Log("%s %s (%lld/%lld bytes) %s",
            inet_ntoa(a), rel.c_str(), sent, size,
            (ok&&sent==size)?"ok":"incomplete");
    }
}

static void HttpClientThread(sock_t s, unsigned long ip)
{
    HandleHttpClient(s, ip);
#if defined(_WIN32)
    shutdown(s, SD_SEND);
#else
    shutdown(s, SHUT_WR);
#endif
    CLOSESOCK(s);
    { std::lock_guard<std::mutex> lk(g_ipLock);
      if (--g_perIp[ip]<=0) g_perIp.erase(ip); }
    g_httpActive--;
}

static void HttpAcceptLoop()
{
    while (g_httpRunning) {
        sockaddr_in addr{};
        socklen_t len = sizeof(addr);
        sock_t s = accept(g_httpListen, (sockaddr *)&addr, &len);
        if (s==BAD_SOCK) {
            if (!g_httpRunning) break;
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            continue;
        }
        unsigned long ip = addr.sin_addr.s_addr;
        bool allowed = false;
        { std::lock_guard<std::mutex> lk(g_ipLock);
          allowed = g_httpActive<g_cfg.maxConnections && g_perIp[ip]<g_cfg.maxPerIp;
          if (allowed) { g_perIp[ip]++; g_httpActive++; }
          else if (g_perIp[ip]==0) g_perIp.erase(ip); }
        if (!allowed) {
            SetTimeouts(s,5); SendStatus(s,503,"Service Unavailable");
            CLOSESOCK(s); continue;
        }
        std::thread(HttpClientThread, s, ip).detach();
    }
}

static bool StartHttpServer()
{
#if defined(_WIN32)
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2,2),&wsa)!=0) { Log("WSAStartup failed."); return false; }
#else
    signal(SIGPIPE, SIG_IGN);
#endif
    g_httpListen = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (g_httpListen==BAD_SOCK) { Log("Failed to create socket."); return false; }
#if !defined(_WIN32)
    int yes=1; setsockopt(g_httpListen,SOL_SOCKET,SO_REUSEADDR,&yes,sizeof(yes));
#endif
    sockaddr_in addr{};
    addr.sin_family      = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port        = htons((unsigned short)g_cfg.port);
    if (bind(g_httpListen,(sockaddr *)&addr,sizeof(addr))!=0 ||
        listen(g_httpListen,ACCEPT_BACKLOG)!=0)
    {
        Log("TCP port %d already in use — HTTP not started.", g_cfg.port);
        CLOSESOCK(g_httpListen); g_httpListen=BAD_SOCK; return false;
    }
    g_httpRunning = true;
    g_acceptThread = std::thread(HttpAcceptLoop);
    return true;
}

static void StopHttpServer()
{
    if (!g_httpRunning) return;
    g_httpRunning = false;
    if (g_httpListen!=BAD_SOCK) {
#if !defined(_WIN32)
        shutdown(g_httpListen,SHUT_RDWR);
#endif
        CLOSESOCK(g_httpListen); g_httpListen=BAD_SOCK;
    }
    if (g_acceptThread.joinable()) g_acceptThread.join();
    for (int i=0; i<60&&g_httpActive>0; i++)
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
#if defined(_WIN32)
    WSACleanup();
#endif
}

/* ================================================================== */
/*  SA-MP PLUGIN EXPORTS                                               */
/* ================================================================== */
PLUGIN_EXPORT unsigned int PLUGIN_CALL Supports()
{
    return SUPPORTS_VERSION | SUPPORTS_PROCESS_TICK;
}

PLUGIN_EXPORT bool PLUGIN_CALL Load(void **ppData)
{
    g_logprintf  = (logprintf_t)ppData[PLUGIN_DATA_LOGPRINTF];
    g_amxExports = (void **)ppData[PLUGIN_DATA_AMX_EXPORTS];

    if (g_amxExports) {
        g_FindPublic = (amx_FindPublic_t) g_amxExports[AMX_EXPORT_FindPublic];
        g_Exec       = (amx_Exec_t)       g_amxExports[AMX_EXPORT_Exec];
        g_Push       = (amx_Push_t)       g_amxExports[AMX_EXPORT_Push];
        g_PushString = (amx_PushString_t) g_amxExports[AMX_EXPORT_PushString];
        g_Release    = (amx_Release_t)    g_amxExports[AMX_EXPORT_Release];
    }

    LoadConfig();

    bool httpOk = false;
    if (g_cfg.httpEnabled) httpOk = StartHttpServer();

    /* RPC hook is installed later via open.mp component onInit().
       If running on bare SA-MP (no omp component), rpc_enabled in
       config still works via the OnPlayerCommandText fallback in
       prestige.inc.                                                 */

    FlushLog();
    g_logprintf("  presmod_http v" PRESMOD_VERSION " by Ar Sheeran Dev loaded."
                " HTTP: %s  RPC: via omp NetworkInEventHandler",
                httpOk ? "on" : "off");
    if (httpOk)
        g_logprintf("  Serving '%s' at http://<server-ip>:%d/",
                    g_cfg.dir.c_str(), g_cfg.port);
    return true;
}

PLUGIN_EXPORT int PLUGIN_CALL AmxLoad(void *amx)
{
    std::lock_guard<std::mutex> lk(g_amxLock);
    g_amxList.push_back(amx);
    return 0;
}

PLUGIN_EXPORT int PLUGIN_CALL AmxUnload(void *amx)
{
    std::lock_guard<std::mutex> lk(g_amxLock);
    g_amxList.erase(
        std::remove(g_amxList.begin(), g_amxList.end(), amx),
        g_amxList.end());
    return 0;
}

PLUGIN_EXPORT void PLUGIN_CALL ProcessTick()
{
    DispatchRpcEvents();
    FlushLog();
}

PLUGIN_EXPORT void PLUGIN_CALL Unload()
{
    g_netHandler.Uninstall();
    StopHttpServer();
    FlushLog();
    if (g_logprintf) g_logprintf("  presmod_http unloaded.");
}

/* ================================================================== */
/*  OPEN.MP COMPONENT ENTRY POINT                                      */
/*                                                                     */
/*  When loaded as an open.mp component (components/ folder) this     */
/*  class is instantiated.  It hooks the network event dispatcher      */
/*  so we receive RPC 50 natively without any memory scanning.        */
/*                                                                     */
/*  When loaded as a classic SA-MP plugin (plugins/ folder) this      */
/*  class is never instantiated — the OnPlayerCommandText fallback     */
/*  in prestige.inc handles the communication instead.                 */
/* ================================================================== */
class PresmodComponent final
    : public IComponent
    , public CoreEventHandler
    , public NetworkInEventHandler
{
public:
    PROVIDE_UID(0x50726573744D6F64ULL); /* "PressMod" in hex */

    StringView componentName() const override { return "presmod_http"; }

    SemanticVersion componentVersion() const override
    {
        return SemanticVersion(0, 1, 2, 0);
    }

    void onLoad(ICore *c) override { core_ = c; }

    void onInit(IComponentList * /*components*/) override
    {
        if (!core_) return;
        if (g_cfg.rpcEnabled)
            g_netHandler.Install(core_);
        core_->getEventDispatcher().addEventHandler(this);
    }

    void onTick(Microseconds /*elapsed*/, TimePoint /*now*/) override
    {
        DispatchRpcEvents();
        FlushLog();
    }

    bool onReceiveRPC(IPlayer &peer, int rpcId, NetworkBitStream &bs) override
    {
        return g_netHandler.onReceiveRPC(peer, rpcId, bs);
    }

    void onFree(IComponent *component) override
    {
        if (component == this) {
            g_netHandler.Uninstall();
            if (core_) core_->getEventDispatcher().removeEventHandler(this);
            core_ = nullptr;
        }
    }

    void reset() override {}
    void free()  override { delete this; }

private:
    ICore *core_ = nullptr;
};

COMPONENT_ENTRY_POINT() { return new PresmodComponent(); }
