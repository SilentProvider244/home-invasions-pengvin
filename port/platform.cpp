// Home Invasions on PengVIn: Windows and ViceHook as far as it uses them. What needs PengVIn itself is in src/lib.rs.
#include <windows.h>
#include <atomic>
#include <chrono>
#include <map>
#include <sys/stat.h>
#include <thread>
#include <unistd.h>
#include "main.h"
#include "words.h"

#pragma GCC visibility push(hidden)   // they are the mod's own, not for others
extern "C" {
bool hi_native(uint64_t id, const uint64_t* cells, uint32_t count, uint64_t* results);
bool hi_wait(uint32_t ms);
void hi_toast(const char* text);
// Vector3 and Entity are packed, so they can be at any address: src/lib.rs reads and writes them as such.
bool hi_spawn(int kind, uint64_t model, const Vector3* at, float heading, Entity* out);
bool hi_give(const Entity* ped, uint32_t key);
void hi_prompt(int id, const char* text);
int hi_play(const char* name, const Vector3* at, float range, float volume);
bool hi_stop(int id);
bool hi_volume(int id, float volume);
bool hi_key(int vk);
bool hi_focused();
int hi_setting(const char* name, int first);
void* hi_interiors(const char* name);
const char* hi_folder(int which);   // 0: this mod's data, 1: that of VI Interiors
bool hi_german();
}
#pragma GCC visibility pop
BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID);

namespace {
struct Ended {};                                      // thrown out of the script when the game stops
void (*g_script)() = nullptr;
std::atomic<bool> g_ended{false};
HMODULE const kSelf = reinterpret_cast<HMODULE>(1), kHook = reinterpret_cast<HMODULE>(2), kInteriors = reinterpret_cast<HMODULE>(3), kGame = reinterpret_cast<HMODULE>(4);
uint64_t g_id = 0, g_cells[32], g_results[16]; uint32_t g_count = 0;
constexpr uint64_t VISE_GIVE = 0x5649534547495631ull, VISE_PROMPT = 0x5649534549505431ull;

std::string narrow(const wchar_t* w) {
    std::string out;
    for (; *w; ++w) {
        const uint32_t c = uint32_t(*w);
        if (c < 0x80) out += char(c);
        else if (c < 0x800) out += char(0xC0 | c >> 6), out += char(0x80 | (c & 63));
        else if (c < 0x10000) out += char(0xE0 | c >> 12), out += char(0x80 | (c >> 6 & 63)), out += char(0x80 | (c & 63));
        else out += char(0xF0 | c >> 18), out += char(0x80 | (c >> 12 & 63)), out += char(0x80 | (c >> 6 & 63)), out += char(0x80 | (c & 63));
    }
    return out;
}
std::string words(const char* text) { return hi_german() ? inGerman(text) : std::string(text); }
int notice(int, const char* text, float) { hi_toast(words(text).c_str()); return 1; }
int playAt(const wchar_t* file, Vector3 at, float range, float volume, BOOL) {
    std::string name = narrow(file); name = name.substr(name.find_last_of("\\/") + 1);
    return hi_play(name.c_str(), &at, range, volume);
}
BOOL stopSound(int id) { return hi_stop(id); }
BOOL soundVolume(int id, float volume) { return hi_volume(id, volume); }
}  // namespace

// ---- Files. The mod's own folder is "I:", the one with addon-packs.asi "V:"; both are data folders of PengVIn's.
std::string hi_path(const wchar_t* path) {
    std::string p = narrow(path); for (char& c : p) if (c == '\\') c = '/';
    if (p.rfind("I:/", 0) == 0) return std::string(hi_folder(0)) + p.substr(2);
    if (p.rfind("V:/addon-packs/", 0) == 0) return std::string(hi_folder(1)) + p.substr(14);
    return "/nowhere/" + p;                           // where Windows builds have it, and PengVIn does not
}
FILE* _wfopen(const wchar_t* path, const wchar_t* mode) { return fopen(hi_path(path).c_str(), narrow(mode).c_str()); }
BOOL MoveFileExW(const wchar_t* from, const wchar_t* to, DWORD) { return rename(hi_path(from).c_str(), hi_path(to).c_str()) == 0; }
BOOL GetFileAttributesExW(const wchar_t* path, GET_FILEEX_INFO_LEVELS, void* out) {
    struct stat s{}; if (stat(hi_path(path).c_str(), &s)) return 0;
    auto& a = *static_cast<WIN32_FILE_ATTRIBUTE_DATA*>(out); a.nFileSizeHigh = DWORD(uint64_t(s.st_size) >> 32); a.nFileSizeLow = DWORD(s.st_size); return 1;
}
DWORD GetModuleFileNameW(HMODULE module, wchar_t* out, DWORD size) {
    const std::wstring name = module == kSelf ? L"I:\\HomeInvasions.asi" : module == kInteriors ? L"V:\\addon-packs.asi" : L"X:\\game.exe";
    if (name.size() >= size) return 0;
    wcscpy(out, name.c_str()); return DWORD(name.size());
}
UINT GetPrivateProfileIntW(const wchar_t*, const wchar_t* key, int first, const wchar_t*) { return UINT(hi_setting(narrow(key).c_str(), first)); }

// ---- Modules
HMODULE GetModuleHandleW(const wchar_t* name) {
    if (!name) return kGame;
    if (!wcscmp(name, L"ViceHook.dll")) return kHook;
    if (!wcscmp(name, L"addon-packs.asi")) return hi_interiors("ViInteriorsApi") ? kInteriors : nullptr;
    return nullptr;
}
BOOL GetModuleHandleExW(DWORD, LPCWSTR, HMODULE* out) { *out = kSelf; return 1; }
FARPROC GetProcAddress(HMODULE module, const char* name) {
    if (module == kInteriors) return reinterpret_cast<FARPROC>(hi_interiors(name));
    if (module != kHook) return nullptr;
    if (!strcmp(name, "hudNotice")) return reinterpret_cast<FARPROC>(&notice);
    if (!strcmp(name, "audioPlayAt")) return reinterpret_cast<FARPROC>(&playAt);
    if (!strcmp(name, "audioStop")) return reinterpret_cast<FARPROC>(&stopSound);
    if (!strcmp(name, "audioVolume")) return reinterpret_cast<FARPROC>(&soundVolume);
    return nullptr;
}

// ---- Time, threads, keys
uint64_t GetTickCount64() { return uint64_t(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count()); }
void Sleep(DWORD ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }
HANDLE CreateThread(void*, size_t, LPTHREAD_START_ROUTINE run, LPVOID with, DWORD, DWORD*) {
    try { std::thread([run, with] { try { run(with); } catch (const ThreadEnded&) {} }).detach(); return kSelf; } catch (...) { return nullptr; }
}
HWND GetForegroundWindow() { return hi_focused() ? 1 : 0; }
DWORD GetCurrentProcessId() { return DWORD(getpid()); }
DWORD GetWindowThreadProcessId(HWND window, DWORD* process) { if (process) *process = window ? GetCurrentProcessId() : 0; return 1; }
SHORT GetAsyncKeyState(int vk) { return hi_key(vk) ? SHORT(0x8000) : SHORT(0); }

// ---- ViceHook
extern "C" {
void scriptRegister(HMODULE, void (*script)()) { g_script = script; }
void scriptUnregister(HMODULE) {}
void scriptWait(DWORD ms) { if (g_ended || !hi_wait(ms)) throw Ended{}; }
void nativeInit(uint64_t id) { g_id = id; g_count = 0; }
void nativePush64(uint64_t cell) { if (g_count < 32) g_cells[g_count++] = cell; }
uint64_t* nativeCall() {
    memset(g_results, 0, sizeof g_results);
    if (g_id == VISE_PROMPT) hi_prompt(int(g_cells[0]), words(reinterpret_cast<const char*>(g_cells[1])).c_str());
    else if (g_id == VISE_GIVE) g_results[0] = 0;     // the same as giveWeapon, which was tried right before
    else hi_native(g_id, g_cells, g_count, g_results);
    return g_results;
}
void showNotification(const char* text) { notice(4, text, 7.f); }
BOOL spawnObject(uint64_t model, Vector3 at, Object* out) { return hi_spawn(0, model, &at, 0, out); }
BOOL spawnPed(uint64_t model, Vector3 at, float heading, Ped* out) { return hi_spawn(1, model, &at, heading, out); }
BOOL giveWeapon(Ped ped, uint32_t key) { return hi_give(&ped, key); }

// ---- What src/lib.rs calls
bool hi_start() { return DllMain(kSelf, DLL_PROCESS_ATTACH, nullptr) && g_script; }
void hi_script() {
    try { g_script(); }
    catch (const Ended&) {}
    catch (const std::exception& e) { hi_log((std::string("the mod stopped: ") + e.what()).c_str()); }
    catch (...) { hi_log("the mod stopped"); }
}
void hi_end() { g_ended = true; }
}
