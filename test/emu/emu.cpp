// SPDX-License-Identifier: GPL-3.0-or-later
// Fensterloses Testprogramm auf Basis des melonDS-Kerns.
// Aufruf: emu <rom.nds> <sd.img> < ablauf.txt
//   w N            N Bilder warten
//   k TASTEN [N]   Tasten druecken (z.B. "k A" oder "k L+R 30")
//   t X Y [N]      auf den unteren Bildschirm tippen
//   d X1 Y1 X2 Y2 [N]  wischen
//   s datei.ppm    Bildschirmfoto (beide Bildschirme untereinander)
//   lid 0|1        Deckel schliessen/oeffnen
//   r N            N Bilder in Echtzeit ausfuehren (fuer Netzwerktests)
//   m ADR N        N Worte Speicher ab ADR ausgeben (hexadezimal)
//   info           Prozessorzustand ausgeben
#include <chrono>
#include <condition_variable>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iostream>
#include <map>
#include <mutex>
#include <sstream>
#include <thread>
#include <vector>
#include "Args.h"
#include "NDS.h"
#include "NDSCart.h"
#include "Platform.h"
#include "Net.h"
#define private public // fuer die Portweiterleitung in Net_Slirp
#include "Net_Slirp.h"
#undef private
#include <arpa/inet.h>
#include <csignal>
using namespace melonDS;

static melonDS::Net netz; // offenes WLAN "melonAP" mit NAT, Port EMU_PORT fuehrt zu Port 80 des DS

static melonDS::NDS *maschine;

namespace melonDS::Platform {
void SignalStop(StopReason r, void *) { printf("STOP %d\n", (int)r); }
std::string GetLocalFilePath(const std::string &f) { return f; }
static const char *modus(FileMode m, bool da) {
    if ((m & Append)) return "ab+";
    if ((m & ReadWrite) == ReadWrite) return (m & Preserve) && da ? "rb+" : (m & NoCreate) ? nullptr : "wb+";
    return (m & Write) ? ((m & Preserve) && da ? "rb+" : "wb") : "rb";
}
FileHandle *OpenFile(const std::string &p, FileMode m) {
    const char *s = modus(m, FileExists(p));
    return s ? (FileHandle *)fopen(p.c_str(), s) : nullptr;
}
FileHandle *OpenLocalFile(const std::string &p, FileMode m) { return OpenFile(p, m); }
bool FileExists(const std::string &n) { FILE *f = fopen(n.c_str(), "rb"); if (f) fclose(f); return f; }
bool LocalFileExists(const std::string &n) { return FileExists(n); }
bool CheckFileWritable(const std::string &) { return true; }
bool CheckLocalFileWritable(const std::string &) { return true; }
#define F ((FILE *)f)
bool CloseFile(FileHandle *f) { return fclose(F) == 0; }
bool IsEndOfFile(FileHandle *f) { return feof(F); }
bool FileReadLine(char *s, int c, FileHandle *f) { return fgets(s, c, F); }
u64 FilePosition(FileHandle *f) { return ftello(F); }
bool FileSeek(FileHandle *f, s64 o, FileSeekOrigin w) { return fseeko(F, o, w == FileSeekOrigin::Start ? SEEK_SET : w == FileSeekOrigin::Current ? SEEK_CUR : SEEK_END) == 0; }
void FileRewind(FileHandle *f) { rewind(F); }
u64 FileRead(void *d, u64 s, u64 c, FileHandle *f) { return fread(d, s, c, F); }
bool FileFlush(FileHandle *f) { return fflush(F) == 0; }
u64 FileWrite(const void *d, u64 s, u64 c, FileHandle *f) { return fwrite(d, s, c, F); }
u64 FileWriteFormatted(FileHandle *f, const char *t, ...) { va_list a; va_start(a, t); int n = vfprintf(F, t, a); va_end(a); return n; }
u64 FileLength(FileHandle *f) { auto p = ftello(F); fseeko(F, 0, SEEK_END); auto n = ftello(F); fseeko(F, p, SEEK_SET); return n; }
void Log(LogLevel l, const char *t, ...) { if (l < Warn && !getenv("EMU_LOG")) return; va_list a; va_start(a, t); vprintf(t, a); va_end(a);
    static bool einmal;
    if (einmal || !maschine || !strstr(t, "abort")) return;
    einmal = true; // beim ersten Absturz Register und moegliche Ruecksprungadressen zeigen
    auto &r = maschine->ARM9.R;
    for (int i = 0; i < 16; i++) printf("r%d=%08x ", i, r[i]);
    printf("\nStapel:");
    for (int i = 0; i < 400; i++) {
        u32 w = 0; maschine->ARM9.DataRead32((r[13] & ~3) + i * 4, &w);
        if ((w >= 0x02000000 && w < 0x020c0000) || (w >= 0x01ff8000 && w < 0x02000000)) printf(" %08x", w);
    }
    puts(""); fflush(stdout);
}
Thread *Thread_Create(std::function<void()> f) { return (Thread *)new std::thread(f); }
void Thread_Free(Thread *t) { delete (std::thread *)t; }
void Thread_Wait(Thread *t) { ((std::thread *)t)->join(); }
struct Sem { std::mutex m; std::condition_variable c; int n = 0; };
#define SE ((Sem *)s)
Semaphore *Semaphore_Create() { return (Semaphore *)new Sem; }
void Semaphore_Free(Semaphore *s) { delete SE; }
void Semaphore_Reset(Semaphore *s) { std::lock_guard g(SE->m); SE->n = 0; }
void Semaphore_Wait(Semaphore *s) { std::unique_lock g(SE->m); SE->c.wait(g, [&] { return SE->n > 0; }); SE->n--; }
bool Semaphore_TryWait(Semaphore *s, int ms) { std::unique_lock g(SE->m); if (!SE->c.wait_for(g, std::chrono::milliseconds(ms), [&] { return SE->n > 0; })) return false; SE->n--; return true; }
void Semaphore_Post(Semaphore *s, int c) { { std::lock_guard g(SE->m); SE->n += c; } SE->c.notify_all(); }
Mutex *Mutex_Create() { return (Mutex *)new std::mutex; }
void Mutex_Free(Mutex *m) { delete (std::mutex *)m; }
void Mutex_Lock(Mutex *m) { ((std::mutex *)m)->lock(); }
void Mutex_Unlock(Mutex *m) { ((std::mutex *)m)->unlock(); }
bool Mutex_TryLock(Mutex *m) { return ((std::mutex *)m)->try_lock(); }
void Sleep(u64 us) { std::this_thread::sleep_for(std::chrono::microseconds(us)); }
u64 GetUSCount() { return std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
u64 GetMSCount() { return GetUSCount() / 1000; }
void WriteNDSSave(const u8 *, u32, u32, u32, void *) {}
void WriteGBASave(const u8 *, u32, u32, u32, void *) {}
void WriteFirmware(const Firmware &, u32, u32, void *) {}
void WriteDateTime(int, int, int, int, int, int, void *) {}
void MP_Begin(void *) {}
void MP_End(void *) {}
int MP_SendPacket(u8 *, int, u64, void *) { return 0; }
int MP_RecvPacket(u8 *, u64 *, void *) { return 0; }
int MP_SendCmd(u8 *, int, u64, void *) { return 0; }
int MP_SendReply(u8 *, int, u64, u16, void *) { return 0; }
int MP_SendAck(u8 *, int, u64, void *) { return 0; }
int MP_RecvHostPacket(u8 *, u64 *, void *) { return 0; }
u16 MP_RecvReplies(u8 *, u64, u16, void *) { return 0; }
int Net_SendPacket(u8 *d, int n, void *) { return netz.SendPacket(d, n, 0); }
int Net_RecvPacket(u8 *d, void *) { return netz.RecvPacket(d, 0); }
void Camera_Start(int, void *) {}
void Camera_Stop(int, void *) {}
void Camera_CaptureFrame(int, u32 *, int, int, bool, void *) {}
void Mic_Start(void *) {}
void Mic_Stop(void *) {}
int Mic_ReadInput(s16 *, int, void *) { return 0; }
AACDecoder *AAC_Init() { return nullptr; }
void AAC_DeInit(AACDecoder *) {}
bool AAC_Configure(AACDecoder *, int, int) { return false; }
bool AAC_DecodeFrame(AACDecoder *, const void *, int, void *, int) { return false; }
bool Addon_KeyDown(KeyType, void *) { return false; }
void Addon_RumbleStart(u32, void *) {}
void Addon_RumbleStop(void *) {}
float Addon_MotionQuery(MotionQueryType, void *) { return 0; }
DynamicLibrary *DynamicLibrary_Load(const char *) { return nullptr; }
void DynamicLibrary_Unload(DynamicLibrary *) {}
void *DynamicLibrary_LoadFunction(DynamicLibrary *, const char *) { return nullptr; }
}

int main(int c, char **v) {
    if (c < 3) return 1;
    setvbuf(stdout, nullptr, _IOLBF, 0);
    std::ifstream r(v[1], std::ios::binary);
    std::vector<char> rom((std::istreambuf_iterator<char>(r)), {});
    signal(SIGPIPE, SIG_IGN); // abgerissene Verbindungen sind hier normal
    netz.RegisterInstance(0);
    if (const char *port = getenv("EMU_PORT")) {
        auto t = std::make_unique<Net_Slirp>([](const u8 *d, int n) { netz.RXEnqueue(d, n); });
        in_addr hier{htonl(INADDR_LOOPBACK)}, ds{htonl(0x0A400010)};
        if (slirp_add_hostfwd(t->Ctx, 0, hier, atoi(port), ds, 80) != 0) { puts("Port belegt"); return 1; }
        netz.SetDriver(std::move(t));
    }
    NDSArgs a;
    a.JIT = std::nullopt;
    auto nds = std::make_unique<NDS>(std::move(a), nullptr);
    NDS::Current = nds.get();
    NDSCart::NDSCartArgs ca;
    ca.SDCard = FATStorageArgs{v[2], 0, false, std::nullopt};
    auto karte = NDSCart::ParseROM((const u8 *)rom.data(), rom.size(), nullptr, std::move(ca));
    if (!karte) { puts("ROM nicht lesbar"); return 1; }
    nds->SetNDSCart(std::move(karte));
    nds->Reset();
    nds->RTC.SetDateTime(2026, 12, 28, 20, 15, 0);
    nds->SetupDirectBoot("test.nds");
    nds->Start();
    maschine = nds.get();
    std::map<std::string, int> T = {{"A",0},{"B",1},{"SELECT",2},{"START",3},{"RIGHT",4},{"LEFT",5},{"UP",6},{"DOWN",7},{"R",8},{"L",9},{"X",10},{"Y",11}};
    std::vector<s16> ton(8192);
    auto lauf = [&](int n) { while (n-- > 0) { nds->RunFrame(); nds->SPU.ReadOutput(ton.data(), 2048); } };
    std::string z;
    while (std::getline(std::cin, z)) {
        std::istringstream s(z);
        std::string b;
        if (!(s >> b) || b[0] == '#') continue;
        if (b == "w") { int n; s >> n; lauf(n); }
        else if (b == "m") { u32 a, n, w; s >> std::hex >> a >> n >> std::dec; for (; n > 0; n--, a += 4) { nds->ARM9.DataRead32(a, &w); printf("%08x ", w); } puts(""); }
        else if (b == "r") {
            int n; s >> n;
            auto t = std::chrono::steady_clock::now();
            for (; n > 0; n--) { lauf(1); t += std::chrono::microseconds(16715); std::this_thread::sleep_until(t); }
        } else if (b == "k") {
            std::string t; int n = 4; s >> t; s >> n;
            u32 m = 0xFFF; std::istringstream ts(t); std::string e;
            while (std::getline(ts, e, '+')) m &= ~(1u << T.at(e));
            nds->SetKeyMask(m); lauf(n); nds->SetKeyMask(0xFFF); lauf(4);
        } else if (b == "t") { int x, y, n = 4; s >> x >> y; s >> n; nds->TouchScreen(x, y); lauf(n); nds->ReleaseScreen(); lauf(4); }
        else if (b == "d") {
            int x, y, X, Y, n = 12; s >> x >> y >> X >> Y; s >> n;
            for (int i = 0; i <= n; i++) { nds->TouchScreen(x + (X - x) * i / n, y + (Y - y) * i / n); lauf(1); }
            nds->ReleaseScreen(); lauf(4);
        } else if (b == "lid") { int n; s >> n; nds->SetLidClosed(n); lauf(2); }
        else if (b == "info") printf("PC9=%08x SP9=%08x LR9=%08x PC7=%08x bild=%u\n", nds->ARM9.R[15], nds->ARM9.R[13], nds->ARM9.R[14], nds->ARM7.R[15], nds->NumFrames);
        else if (b == "s") {
            std::string d; s >> d; lauf(1);
            u32 *o = nullptr, *u = nullptr;
            if (!nds->GPU.GetFramebuffers((void **)&o, (void **)&u)) { puts("kein Bild"); continue; }
            FILE *f = fopen(d.c_str(), "wb"); fprintf(f, "P6\n256 384\n255\n");
            for (u32 *p : {o, u}) for (int i = 0; i < 256 * 192; i++) { u8 q[3] = {u8(p[i] >> 16), u8(p[i] >> 8), u8(p[i])}; fwrite(q, 1, 3, f); }
            fclose(f);
        } else printf("unbekannt: %s\n", z.c_str());
    }
}
