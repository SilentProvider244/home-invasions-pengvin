// Home Invasions: break into the homes of VI Interiors. Needs VI Interiors 0.7.1-win.11 (Api 3), VISE and a ViceHook.
//
// What the game has itself stays the game's: breaking a door open, the snap gun and its lock game, sneaking, picking things up, the bag they go
// in, what they are worth, and the fences. This mod decides what lies in a home, what the people there notice and do, and who calls the police.
#include <windows.h>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <map>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <vector>
#include "natives.h"  // ViceHook SDK
#include "vi_interiors.h"
#include "places.h"
#include "rooms.h"
#include "recipes.h"
#include "rules.h"
#include "start.h"
#include "ways.h"

namespace {
constexpr const char* kVersion = "0.6.0";

// ---- Calls that the SDK's list does not have, or names otherwise. Tried in game on 2026-12-26.
constexpr uint64_t CAN_PED_SEE = 0x421D6E6469061F64ull, CAN_PED_HEAR = 0x5C4FE9FEF1561534ull;  // (who, whom)
constexpr uint64_t SET_WANTED = 0x88C97E5E37D82C5Full;                                        // (player's ped, stars)
constexpr uint64_t DELETE_ENTITY = 0x42E65B68B32C7387ull;                                     // (address of the handle)
constexpr uint64_t CLEAR_AT_ONCE = 0x834CDF67555CB075ull;                                     // (ped, 1, 1): without it nobody leaves what VI Interiors has them do
constexpr uint64_t TASK_COMBAT_PED = 0xF8453B7B0E991B7Bull;
constexpr Hash kKeys = 0x821E9167u;                                                           // "generator repair": bent over something at waist height, both hands at it: a safe on a cabinet
constexpr Hash kPanel = 0xDBD1D6A9u;                                                          // "prop parkingmeterdigital male average": one hand on a small panel at chest height
constexpr Hash kPhone = 0xA98783F1u;                                                          // the scenario "stand cellphone male average"
constexpr Hash kAsleep = 0xCFA764BCu;                                                         // lying in bed: what VI Interiors has people do at night
constexpr uint64_t VISE_GIVE = 0x5649534547495631ull, IN_HAND = 0xAB6883F352096D4Dull;          // VISE's own way to give a weapon (ViceHook's is refused on 1.0.2.1), and to draw it
constexpr Hash kPistol = 0x63701876u;                                                         // the Duke 1922

std::wstring g_dir;
FILE* g_log = nullptr;
void logf(const char* f, ...) {
    if (!g_log) return;
    SYSTEMTIME t; GetLocalTime(&t);
    fprintf(g_log, "[%02d:%02d:%02d] ", t.wHour, t.wMinute, t.wSecond);
    va_list a; va_start(a, f); vfprintf(g_log, f, a); va_end(a);
    fputc('\n', g_log); fflush(g_log);
}
void say(const char* text) {  // in the corner of the screen
    static const auto notice = reinterpret_cast<int (*)(int, const char*, float)>(GetProcAddress(GetModuleHandleW(L"ViceHook.dll"), "hudNotice"));
    if (!notice || !notice(4, text, 7.f)) showNotification(text);  // 4: a tip
    logf("said: %s", text);
}

// Sound: ViceHook's, at a place in the world. Older ones do not have it: then there are only the words on the screen.
// Mods stand still while the menu of the game is open, and what plays would go on: a thread of its own ends it then, and the next look starts it again.
std::atomic<int> g_playing{0}; std::atomic<uint64_t> g_beat{0}; std::atomic<int> g_cut{0};              // the sound that plays, and the last look of the mod
DWORD WINAPI watchSound(LPVOID module) {
    const auto stop = reinterpret_cast<BOOL (*)(int)>(GetProcAddress(GetModuleHandleW(L"ViceHook.dll"), "audioStop"));
    while (int id = g_playing) {
        if (stop && GetTickCount64() - g_beat > 900 && g_playing.compare_exchange_strong(id, 0)) { g_cut = stop(id) ? 1 : 2; break; }
        Sleep(100);
    }
    FreeLibraryAndExitThread(static_cast<HMODULE>(module), 0);
}
struct Sound {
    int id = 0; float loudness = 0, range = 0; bool hushed = false; std::wstring name; Vector3 at;
    template <class F> static F fn(const char* n) { return reinterpret_cast<F>(GetProcAddress(GetModuleHandleW(L"ViceHook.dll"), n)); }
    void stop() { static const auto f = fn<BOOL (*)(int)>("audioStop"); if (id && f && g_playing.exchange(0)) f(id); id = 0; }
    void loop(const std::wstring& what, const Vector3& place, float far_, float volume) {
        static const auto f = fn<int (*)(const wchar_t*, Vector3, float, float, BOOL)>("audioPlayAt");
        stop();
        if (!f || volume <= 0) return;
        name = what; at = place; range = far_; loudness = volume; hushed = false; id = f((g_dir + L"\\HomeInvasions\\" + name).c_str(), at, range, volume, TRUE); logf("sound %ls: %d", name.c_str(), id);
        if (id <= 0) return;
        g_beat = GetTickCount64(); g_playing = id;
        HMODULE self = nullptr; GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, reinterpret_cast<LPCWSTR>(&watchSound), &self);   // stays loaded while the thread runs
        if (const HANDLE h = CreateThread(nullptr, 0, watchSound, self, 0, nullptr)) CloseHandle(h); else FreeLibrary(self);
    }
    void again() { if (id > 0 && !g_playing) { logf("the menu was open: the sound was off (%d)", int(g_cut)); id = 0; loop(std::wstring(name), at, range, loudness); } }   // the menu has closed
    void hush(bool quiet) {                                                // while the game is not in front
        static const auto f = fn<BOOL (*)(int, float)>("audioVolume");
        if (id && f && quiet != hushed) f(id, quiet ? 0.f : loudness), hushed = quiet;
    }
    ~Sound() { stop(); }
};

struct Settings { bool messages = true, alarms = true, police = true, residents = true, nobodyHome = true, dogs = true, safes = true; int emptyFor = 336; bool debug = false; int everybody = -1, calling = -1; float volume = .5f; int chest = -1; unsigned hands = 0; bool doorIcons = false; } g_set;  // minutes of play: a week in the game
void loadSettings() {
    const std::wstring f = g_dir + L"\\HomeInvasions.ini";
    auto on = [&](const wchar_t* k, int d) { return int(GetPrivateProfileIntW(L"HomeInvasions", k, d, f.c_str())); };
    g_set = {on(L"messages", 1) != 0, on(L"alarms", 1) != 0, on(L"police", 1) != 0, on(L"residents", 1) != 0, on(L"nobody_home", 1) != 0, on(L"dogs", 1) != 0, on(L"safes", 1) != 0, std::max(0, on(L"empty_for_minutes", 336)), on(L"debug", 0) != 0, on(L"everybody", -1), on(L"everybody_calls", -1), float(std::clamp(on(L"alarm_volume", 50), 0, 100)) / 100.f, on(L"chest", -1), unsigned(on(L"hands", 0)), on(L"door_icons", 0) != 0};
}

// ---- The game
uint64_t g_clock = GetTickCount64();
uint64_t g_resumed = 0;                                                   // when the menu closed last
uint64_t now() { return g_clock; }                                         // time in the game: the menu does not count
bool exists(const Entity& e) { return ENTITY::DOES_ENTITY_EXIST(e); }
Vector3 where(const Entity& e) { return ENTITY::GET_ENTITY_COORDS(e, TRUE); }
float apart(const Vector3& a, float x, float y, float z) { return std::sqrt((a.x - x) * (a.x - x) + (a.y - y) * (a.y - y) + (a.z - z) * (a.z - z)); }
float apart(const Vector3& a, const Vector3& b) { return apart(a, b.x, b.y, b.z); }
uint64_t modelKey(const char* name) {  // the low half of MurmurHash3 x64 128, as the game names its models
    if (name[0] == '0' && name[1] == 'x') return strtoull(name + 2, nullptr, 16);
    const uint64_t c1 = 0x87c37b91114253d5ull, c2 = 0x4cf5ad432745937full;
    auto rot = [](uint64_t x, int r) { return x << r | x >> (64 - r); };
    auto mix = [](uint64_t k) { k ^= k >> 33; k *= 0xff51afd7ed558ccdull; k ^= k >> 33; k *= 0xc4ceb9fe1a85ec53ull; return k ^ k >> 33; };
    const size_t n = strlen(name); uint64_t h1 = 0, h2 = 0; size_t i = 0;
    for (; i + 16 <= n; i += 16) {
        uint64_t k1, k2; memcpy(&k1, name + i, 8); memcpy(&k2, name + i + 8, 8);
        k1 *= c1; k1 = rot(k1, 31); k1 *= c2; h1 ^= k1; h1 = rot(h1, 27); h1 += h2; h1 = h1 * 5 + 0x52dce729;
        k2 *= c2; k2 = rot(k2, 33); k2 *= c1; h2 ^= k2; h2 = rot(h2, 31); h2 += h1; h2 = h2 * 5 + 0x38495ab5;
    }
    uint8_t tail[16]{}; memcpy(tail, name + i, n - i); uint64_t k1, k2; memcpy(&k1, tail, 8); memcpy(&k2, tail + 8, 8);
    if (n - i > 8) { k2 *= c2; k2 = rot(k2, 33); k2 *= c1; h2 ^= k2; }
    if (n - i > 0) { k1 *= c1; k1 = rot(k1, 31); k1 *= c2; h1 ^= k1; }
    h1 ^= n; h2 ^= n; h1 += h2; h2 += h1; h1 = mix(h1); h2 = mix(h2); return h1 + h2;
}
void remove(Entity& e) {
    if (exists(e)) { ENTITY::SET_ENTITY_AS_MISSION_ENTITY(e, TRUE, TRUE); alignas(16) Entity ref = e; vh::invoke<void>(DELETE_ENTITY, reinterpret_cast<uint64_t>(&ref)); }
    e = Entity{};
}

// ---- What was emptied, and when: by minutes of play with the mod.
struct Book {
    double minutes = 0;
    uint64_t seed = 0;                                                     // of this player: what lies where, until the week is over
    std::map<std::string, double> done;
    std::wstring file() const { return g_dir + L"\\HomeInvasions.sav"; }
    void load() {
        if (FILE* f = _wfopen(file().c_str(), L"r")) {
            char name[64]; double at;
            while (fscanf(f, "%63s %lf", name, &at) == 2) { if (!strcmp(name, "minutes")) minutes = at; else if (!strcmp(name, "seed")) seed = uint64_t(at); else done[name] = at; }
            fclose(f);
        }
        if (!seed) seed = GetTickCount64() % 1000000007ull + 1;
    }
    void save() const {
        const std::wstring t = file() + L".new";
        if (FILE* f = _wfopen(t.c_str(), L"w")) {
            fprintf(f, "minutes %.1f\nseed %llu\n", minutes, static_cast<unsigned long long>(seed));
            for (const auto& [n, at] : done) if (minutes - at < g_set.emptyFor) fprintf(f, "%s %.1f\n", n.c_str(), at);
            fclose(f); MoveFileExW(t.c_str(), file().c_str(), MOVEFILE_REPLACE_EXISTING);
        }
    }
    bool empty(const char* n) const { const auto i = done.find(n); return i != done.end() && minutes - i->second < g_set.emptyFor; }
} g_book;

// ---- The homes
struct Known { int vi; const Home* home; const Places* places; float at[3]; rules::Facts facts; std::vector<const Door*> doors; };
std::vector<Known> g_homes;
ViInteriors g_vi{};
using LockAsFn = int(WINAPI*)(int, int);
LockAsFn g_yours = nullptr;                       // Api 5: the people of a home are left to this mod while it is 1
LockAsFn g_lockAs = nullptr, g_away = nullptr;   // g_away: a later VI Interiors; the people of a home are not brought in while it is 1
bool as15(const char* home) {                    // is it still furnished as in VI Interiors 0.7.1-win.15 and win.16? The size of its file tells: every version has another
    wchar_t dll[MAX_PATH] = L"", exe[MAX_PATH] = L""; GetModuleFileNameW(GetModuleHandleW(L"addon-packs.asi"), dll, MAX_PATH); GetModuleFileNameW(nullptr, exe, MAX_PATH);
    auto folder = [](std::wstring s) { return s.substr(0, s.find_last_of(L"\\/")); };
    const std::wstring name(home, home + strlen(home));
    for (const std::wstring& f : {folder(dll), folder(exe) + L"\\mods", folder(exe) + L"\\plugins", g_dir}) {
        WIN32_FILE_ATTRIBUTE_DATA a{};
        if (!GetFileAttributesExW((f + L"\\addon-packs\\recipes\\" + name + L".recipe").c_str(), GetFileExInfoStandard, &a)) continue;
        const long long size = (long long(a.nFileSizeHigh) << 32) | a.nFileSizeLow;
        for (const Recipe& o : kRecipes15) if (o.size == size && !strcmp(o.name, home)) return true;
        return false;
    }
    return false;                                 // no such file: as the newest version
}
std::string peopleFile(const char* home) {  // who lives there and the net of places they walk over: the player's own copy
    wchar_t dll[MAX_PATH] = L"", exe[MAX_PATH] = L""; GetModuleFileNameW(GetModuleHandleW(L"addon-packs.asi"), dll, MAX_PATH); GetModuleFileNameW(nullptr, exe, MAX_PATH);
    auto folder = [](std::wstring s) { return s.substr(0, s.find_last_of(L"\\/")); };
    const std::wstring name(home, home + strlen(home));
    for (const std::wstring& f : {folder(dll), folder(exe) + L"\\mods", folder(exe) + L"\\plugins", g_dir})
        for (const std::wstring& file : {f + L"\\addon-packs\\people\\" + name + L".json", f + L"\\addon-packs\\recipes\\" + name + L".people.json"}) {
            std::ifstream in(file.c_str(), std::ios::binary);
            if (in) if (std::string text(std::istreambuf_iterator<char>(in), {}); !ways::read(text).empty()) return text;
        }
    return {};
}
bool findHomes() {
    if (!ViInteriorsFind(&g_vi) || g_vi.Count() <= 0) return false;
    g_lockAs = reinterpret_cast<LockAsFn>(GetProcAddress(GetModuleHandleW(L"addon-packs.asi"), "ViInteriorLockAs"));
    if (g_vi.Api() >= 4) g_away = reinterpret_cast<LockAsFn>(GetProcAddress(GetModuleHandleW(L"addon-packs.asi"), "ViInteriorPeopleAway"));
    if (g_vi.Api() >= 5) g_yours = reinterpret_cast<LockAsFn>(GetProcAddress(GetModuleHandleW(L"addon-packs.asi"), "ViInteriorPeopleYours"));
    // The doors that VI Interiors puts on the map give away which homes can be entered: off, unless the player wants them. Its own settings stay as they are.
    if (!g_set.doorIcons)
        if (const auto icons = reinterpret_cast<LockAsFn>(GetProcAddress(GetModuleHandleW(L"addon-packs.asi"), "ViInteriorMarkers"))) logf("the doors of VI Interiors on the map: off (%d)", icons(0, 0));
        else logf("the doors of VI Interiors stay on the map: this version of it cannot take them off");
    std::map<std::string, const Home*> by;
    for (const Home& h : kHomes) by[h.name] = &h;
    int picks = 0, later = 0;
    for (int i = 0; i < g_vi.Count(); ++i) {
        char name[64];
        if (g_vi.Name(i, name, sizeof name) < 0) continue;
        const auto h = by.find(name);
        if (h == by.end()) continue;
        Known k{i, h->second, nullptr, {}, rules::facts(*h->second), {}};
        if (!g_vi.Place(i, k.at)) continue;
        const std::string made = std::string(name) + (as15(name) ? "/15" : "/17");                   // as VI Interiors furnished it anew in 0.7.1-win.15: and once more in win.17; from win.15 on the file of its people has the ways out
        for (const Places& p : kPlacesOf) if (made == p.name && peopleFile(name).find("\"exits\"") != std::string::npos) k.places = &p;
        if (k.places) { ++later; for (const Door& o : kDoors) if (made == o.name) k.doors.push_back(&o); for (const Home& s : kSquats) if (!strcmp(s.name, name)) k.home = &s, k.facts = rules::facts(s); }
        else for (const std::string& as : {std::string(name), std::string(name) + "/2"}) {   // a home that VI Interiors has turned round has two entries: the one whose door is nearest to its place inside
            float have = 999.f, d = 999.f;
            for (const Door* o : k.doors) have = std::min(have, std::hypot(o->x - k.at[0], o->y - k.at[1]));
            for (const Door& o : kDoors) if (as == o.name) d = std::min(d, std::hypot(o.x - k.at[0], o.y - k.at[1]));
            if (k.places && d >= have) continue;
            k.places = nullptr; k.doors.clear();
            for (const Places& p : kPlacesOf) if (as == p.name) k.places = &p;
            for (const Door& o : kDoors) if (as == o.name) k.doors.push_back(&o);
            if (as != name && g_set.debug) logf("%s: the other way round", name);
        }
        if (!k.places) continue;
        if (k.facts.pickOnly && g_lockAs && g_vi.Api() >= 3) picks += g_lockAs(i, 2);
        g_homes.push_back(k);
    }
    logf("VI Interiors api %d: %zu homes known, %d of them on a list, %d for the snap gun only%s", g_vi.Api(), g_homes.size(), later, picks, g_lockAs ? "" : " (this version has no such lock)");
    return !g_homes.empty();
}

// ---- One home at a time: the one the player is at.
struct Resident {
    bool dozes = false; float stirs = 0; bool calls = false, dead = false, settled = false, shaken = false, seen = false; float nerve = 0, gunpoint = 0; uint64_t patience = 0, shoutAt = 0;
    Ped ped; rules::Character is; float knows = 0; bool acted = false, onPhone = false, told = false, uneasy = false, onTheSpot = false;
    float dialled = 0; bool out = false; int health = 0; uint64_t landsAt = 0, swingAt = 0, swingTill = 0; int playerHealth = 0; uint64_t idleFrom = 0, drawAt = 0, againAt = 0, downAt = 0, downLog = 0; uint64_t since = 0, startCall = 0, speaks = 0, phoneAt = 0; int dropped = 0;
    float held = 0; uint64_t logged = 0, findsOut = 0, drawUntil = 0, heldUntil = 0;
    uint64_t fightsFrom = 0, chaseAt = 0, chasing = 0, nearerAt = 0, roundUntil = 0; float nearest = 0; ways::At goal;   // with bare hands: when to come after the player again, since when, and when to go round what is in the way
    std::vector<ways::At> way; size_t step = 0; uint64_t legAt = 0, closerAt = 0; float closest = 0; bool leaving = false, again = false;   // the way they go, and if it is out of the home
};
struct Thing { Object prop; int item; bool taken = false; };
struct Job { Vector3 stand; float face = 0; Hash how = 0; uint64_t walk = 0, began = 0; bool still = false; bool on() const { return walk || began; } };   // something the player does with their hands, standing in one place
struct Scan { const Door* door = nullptr; size_t at = 0; float best = 99.f; Vector3 on, facing; int hits = 0, looks = 0; uint64_t spent = 0; };   // the search for a wall, a little at a time
struct Ours { int home = -1; void take(int vi) { if (g_yours && home < 0) home = vi, g_yours(vi, 1); } ~Ours() { if (home >= 0) g_yours(home, 0); } };   // given back whichever way the visit ends
struct Pet { const rules::Dog* dog = nullptr; Resident r; bool made = false, awake = false, dead = false, scared = false; float knows = 0; int barks = 0; float nearest = 99.f; uint64_t nearerAt = 0, roundTill = 0, leapAt = 0; uint64_t tryAt = 0, since = 0, barkAt = 0, biteAt = 0, biteTill = 0, pathAt = 0; };   // the dog of the home; r: it walks as the people do
struct Strong { rules::Chest is = rules::Chest::None; Object prop, under; Vector3 at, stand, eye; bool sure = false; uint64_t placedAt = 0; float face = 0, top = 0; bool low = false; size_t scan = 0; int looks = 0; uint64_t spent = 0; bool wall = false; std::vector<int> rooms; int hinge = -1; uint64_t swings = 0; bool filled = false, placed = false, key = false, open = false, code = false; int tries = 0; bool shown = false; uint64_t tryAt = 0, noiseAt = 0, at_ = 0; };   // the safe or strongbox of the home
struct Pad { bool on = false; int cam = 0, at = 1, n = 0, in[4] = {}; bool held = false; uint64_t since = 0, wait = 0, idle = 0; bool right = false; uint64_t done = 0; Vector3 from; };   // the player at the keypad of a safe
struct Visit {
    Ours ours; Pad pad; Scan scan;
    const Known* k = nullptr; ways::Net net;
    bool wasLocked = false, open = false, inside = false, out = false, trespass = false, stocked = false, scouted = false; uint64_t laidAt = 0, stockFrom = 0;
    std::vector<Thing> things; std::vector<Resident> people; rules::Alarm alarm; Object box; Entity doorThing; Vector3 boxSpot, boxFaces; bool boxSure = false, pressed = false; int boxTries = 0, button = 0, buttonFor = -1; Job job; int jobFor = -1; uint64_t boxAt = 0; float strange = 0; uint64_t strangeAt = 0; bool asked = false; bool cut = false, beeped = false, loud = false; uint64_t loudAt = 0, brokeAt = 0; Sound sound;
    Pet pet; Strong chest; int taken = 0, worth = 0; uint64_t atDoor = 0, began = now();
};
std::unique_ptr<Visit> g_v;
struct Coming { uint64_t at = 0; int stars = 0; Vector3 to; } g_police;             // on their way, also when the player has gone on to the next home
Ped me() { return PLAYER::PLAYER_PED_ID(); }
std::string codeOf(const Known& k);
float toDoor(const Known& k, const Vector3& p) { float d = 999.f; for (const Door* o : k.doors) d = std::min(d, apart(p, o->x, o->y, o->z + 1.f)); return d; }
Vector3 where(const Known* k) { Vector3 p; p.x = k->at[0]; p.y = k->at[1]; p.z = k->at[2] + 2.f; return p; }
uint64_t g_ranAt = 0;  // when the player last ran: a broken lock tells it up to a second late
bool night() { const int h = CLOCK::GET_CLOCK_HOURS(); return h >= 23 || h < 7; }

int today() {  // days that count on, over the end of a month
    using namespace std::chrono;
    const year_month_day d{year{CLOCK::GET_CLOCK_YEAR()}, month{unsigned(CLOCK::GET_CLOCK_MONTH() + 1)}, day{unsigned(CLOCK::GET_CLOCK_DAY_OF_MONTH())}};
    return d.ok() ? std::max(0, int(sys_days{d}.time_since_epoch().count())) : 0;
}
bool isOut(const Known& k, int day, int hour) { return g_set.residents && g_set.nobodyHome && rules::nobodyIn(rules::rhythmOf(*k.home), day, hour); }
void whoIsOut() {  // tells VI Interiors which people are out now; who is in already stays until the player is far
    static int last = -1;
    const int hour = CLOCK::GET_CLOCK_HOURS(), day = today(), at = day * 24 + hour;
    if (!g_away || at == last) return;
    last = at; int out = 0;
    for (const Known& k : g_homes) { const bool a = isOut(k, day, hour); g_away(k.vi, a); out += a; }
    if (g_set.debug) logf("%d:00, nobody in at %d of %zu homes", hour, out, g_homes.size());
}
bool lay(Visit& v, int item, float x, float y, float z, float turned) {
    Vector3 at = where(me()); at.x = x; at.y = y; at.z = z; Object o{};
    if (!spawnObject(modelKey(rules::kItem[item].model), at, &o) || !exists(o)) { logf("  %s was not made", rules::kItem[item].name); return false; }
    ENTITY::SET_ENTITY_HEADING(o, turned); v.things.push_back({o, item}); return true;
}
bool felt(Place& p) {                                                       // how high the furniture is there: many a thing is lower than its highest edge (bookshelves, washing machines), or open
    const bool soft = p.kind == 2; const float over = soft ? .25f : .12f, under = soft ? .3f : .28f;
    Vector3 from = where(me()), to; from.x = p.x; from.y = p.y; from.z = p.z + (soft ? .7f : .3f); to = from; to.z = p.z - .5f;
    const int test = SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE(from, to, 1 | 16 | 256, me(), 7);
    alignas(16) int struck = 0; alignas(16) Vector3 at, n; alignas(16) Entity what{};
    vh::invoke<Hash>(0xAEF704E212175383ull, test, reinterpret_cast<uint64_t>(&struck), reinterpret_cast<uint64_t>(&at), reinterpret_cast<uint64_t>(&n), reinterpret_cast<uint64_t>(&what), FALSE);
    const Vector3 hit = at, up = n;
    if (!struck || hit.z < p.z - under || hit.z > p.z + over || up.z < .8f) { if (g_set.debug) logf("  nothing to lie on at %.2f %.2f %.2f (%d, %.2f)", p.x, p.y, p.z, struck, struck ? hit.z : 0.f); return false; }
    p.z = hit.z; return true;
}
void lies(const Visit& v) {                                                 // for the tests: is there something right under every thing?
    int bad = 0, all = 0;
    for (const Thing& t : v.things) {
        if (t.taken || !exists(t.prop)) continue;
        Vector3 at = where(t.prop), from = at, to = at; from.z += .06f; to.z -= 2.5f; ++all;
        const int test = SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE(from, to, 1 | 16 | 256, t.prop, 7);
        alignas(16) int struck = 0; alignas(16) Vector3 on, n; alignas(16) Entity what{};
        vh::invoke<Hash>(0xAEF704E212175383ull, test, reinterpret_cast<uint64_t>(&struck), reinterpret_cast<uint64_t>(&on), reinterpret_cast<uint64_t>(&n), reinterpret_cast<uint64_t>(&what), FALSE);
        const float gap = struck ? at.z - on.z : 9.f; bad += gap > .12f;
        logf("  lies: %s at %.2f %.2f %.2f, %.2f m above what is under it", rules::kItem[t.item].name, at.x, at.y, at.z, gap);
    }
    for (int i = 0; i < v.k->places->count; ++i) {          // and every place of the home, for the lists
        const Place& p = kPlaces[v.k->places->first + i]; Vector3 from = where(me()), to; from.x = p.x; from.y = p.y; from.z = p.z + .3f; to = from; to.z = p.z - 1.5f;
        const int test = SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE(from, to, 1 | 16 | 256, me(), 7);
        alignas(16) int struck = 0; alignas(16) Vector3 on, n; alignas(16) Entity what{};
        vh::invoke<Hash>(0xAEF704E212175383ull, test, reinterpret_cast<uint64_t>(&struck), reinterpret_cast<uint64_t>(&on), reinterpret_cast<uint64_t>(&n), reinterpret_cast<uint64_t>(&what), FALSE);
        const Vector3 up = n; logf("  place: %.3f %.3f %.3f %d %.3f %.2f", p.x, p.y, p.z, p.kind, struck ? p.z - on.z : 9.f, up.z);
    }
    logf("lies: %s, %d of %d hang in the air", v.k->home->name, bad, all);
}
void stock(Visit& v) {
    if (!v.stockFrom) v.stockFrom = now();
    if (now() - v.stockFrom < 5000 && v.k->places->count) {                 // the furniture can come a moment after the door opens: nothing to feel yet
        bool any = false; for (int i = 0; i < v.k->places->count && !any; ++i) { Place p = kPlaces[v.k->places->first + i]; any = felt(p); }
        if (!any) return;
    }
    v.stocked = true; v.laidAt = now();
    if (g_book.empty(v.k->home->name)) return logf("%s: emptied before", v.k->home->name);
    // The same until the week is over, so that walking away and coming back does not roll again.
    const uint64_t week = uint64_t(g_book.minutes / std::max(60, g_set.emptyFor));
    rules::Dice d{(g_book.seed + week * 1000003ull) * 0x9E3779B97F4A7C15ull ^ rules::hashOf(v.k->home->name)};
    std::vector<int> free;
    for (int i = 0; i < v.k->places->count; ++i) free.push_back(v.k->places->first + i);
    for (int item : rules::stock(v.k->home->kind, d)) {
        if (free.empty()) break;
        const int want = item == rules::Jewels && d.chance(.6f) ? 1 : d.between(0, 2);   // tables, drawers, beds and sofas in turn: most homes have far more drawers than anything else
        size_t pick = size_t(d.between(0, int(free.size()) - 1));
        for (int t = 0; t < 10 && kPlaces[free[pick]].kind != want; ++t) pick = size_t(d.between(0, int(free.size()) - 1));
        Place p = kPlaces[free[pick]];
        free.erase(free.begin() + ptrdiff_t(pick));
        bool lies = felt(p);
        while (!lies && !free.empty()) {                                    // nothing under it: another place then
            pick = size_t(d.between(0, int(free.size()) - 1)); p = kPlaces[free[pick]]; free.erase(free.begin() + ptrdiff_t(pick)); lies = felt(p);
        }
        if (!lies) break;
        if (lay(v, item, p.x, p.y, p.z + .05f, d.roll() * 6.28f)) logf("  %s at %.2f %.2f %.2f", rules::kItem[item].name, p.x, p.y, p.z);
    }
    logf("%s (%d): %zu things on %d places", v.k->home->name, int(v.k->home->kind), v.things.size(), v.k->places->count);
}

void takeOver(Resident& r) {  // VI Interiors leaves somebody alone for good once they flee
    vh::invoke<void>(CLEAR_AT_ONCE, r.ped, TRUE, TRUE);
    TASK::TASK_FLEE_PED(r.ped, me(), 0, -1);
    r.since = now();
}
bool speak(const Ped& p, uint32_t line) {  // a line of the game, in their own voice: the request as the game's own scripts fill it
    const uint64_t q[] = {0, 0, line, 0xA7D938A5FFFFFFFFull, 0x400000000ull, 2, 0, 0, 0x0001010100000002ull, 0};
    return vh::invoke<bool>(0xD72BDB9D71FB0122ull, p, reinterpret_cast<uint64_t>(q));
}
void quiet(Visit& v) { for (Resident& o : v.people) o.startCall = std::max<uint64_t>(o.startCall, now() + 10000); }   // a call was stopped: the others think twice before they try
void phone(Resident& r) {  // the game's own reactions wait: they would take the phone out of the hand again
    PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(r.ped, TRUE);
    vh::invoke<void>(CLEAR_AT_ONCE, r.ped, TRUE, TRUE);
    TASK::TASK_START_SCENARIO_IN_PLACE_HASH(r.ped, kPhone, -1, TRUE, 0, 0.f, FALSE);
    r.phoneAt = now();
}
void hangUp(Resident& r) { r.onPhone = false; r.dropped = 0; if (exists(r.ped)) PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(r.ped, FALSE); }
bool clearTo(const Ped& a, const Ped& b) {                                 // nothing between their heads. The game's own answer says "blocked" more often than not from a metre away
    if (ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY(a, b, FALSE, FALSE)) return true;
    Vector3 from = where(a), to = where(b); from.z += .6f; to.z += .55f;
    const int test = SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE(from, to, 1 | 16 | 256, a, 7);
    alignas(16) int struck = 0; alignas(16) Vector3 at, n; alignas(16) Entity what{};
    vh::invoke<Hash>(0xAEF704E212175383ull, test, reinterpret_cast<uint64_t>(&struck), reinterpret_cast<uint64_t>(&at), reinterpret_cast<uint64_t>(&n), reinterpret_cast<uint64_t>(&what), FALSE);
    return struck == 0;
}
bool aimedPast(const Ped& p) {  // the gun points right beside them, from close by: that is a threat as well
    if (!PLAYER::IS_PLAYER_FREE_AIMING(0) || !clearTo(p, me())) return false;
    const Vector3 a = where(me()), b = where(p); const float h = ENTITY::GET_ENTITY_HEADING(me()), x = b.x - a.x, y = b.y - a.y;
    const float ahead = -std::sin(h) * x + std::cos(h) * y, aside = std::cos(h) * x + std::sin(h) * y;
    return ahead > .3f && ahead < 6.f && std::fabs(aside) < .9f && std::fabs(b.z - a.z) < 1.2f;
}
void callStopped(Visit& v, Resident& r) {
    if (g_set.messages) say("You stopped the call.");
    quiet(v); hangUp(r); r.dialled = 0;
}
// Not every voice has every line, and the game refuses some: the first that it takes. All GENERIC_: SHOCKED_HIGH, FRIGHTENED_HIGH, SHOCKED_MED, FRIGHTENED_MED; CURSE_HIGH, CURSE_MED
constexpr uint32_t kFear[] = {0x3780E306u, 0xCC882343u, 0x7F1A575Au, 0x5826C8E7u}, kAnger[] = {0xD24FF087u, 0xE49E566Bu};
template <int N> bool sayOne(const Ped& p, const uint32_t (&lines)[N], int from = 0) {
    for (int i = 0; i < N; ++i) if (speak(p, lines[(from + i) % N])) return true;
    return false;
}
// A blow, inside a home. The game's own fights stop at the stance there, whoever it is and whatever they are told; outside the same people hit (NATIVE.md).
// So here the mod gives the blow: one of the game's own punches, and it hurts when the fist gets there, if the player still stands before it.
constexpr float kFist = 1.75f; constexpr int kBlowHurts = 7;
constexpr const char* kPunches = "gameplay@melee@unarmed@chr_avg@male@combat";
constexpr const char* kPunch[] = {"att_d2_jab_v1", "att_d2_straight_v1", "att_d2_hook_v1", "att_d2_uppercut_v1"};
constexpr uint32_t joaat(const char* t) { uint32_t h = 0; for (; *t; ++t) { h += uint8_t(*t); h += h << 10; h ^= h >> 6; } h += h << 3; h ^= h >> 11; return h + (h << 15); }
bool punches() { STREAMING::REQUEST_ANIM_DICT(int(joaat(kPunches))); return STREAMING::HAS_ANIM_DICT_LOADED(int(joaat(kPunches))); }
void swing(Resident& r, const char* clip) {                                 // the block as the game's scripts fill it
    alignas(16) uint8_t b[0x100] = {}; const auto put = [&](int at, const void* v, size_t n) { memcpy(b + 8 + at, v, n); };
    const uint32_t ids[] = {joaat(kPunches), joaat(clip)}; const float one = 1.f, blend = .125f, none = -1.f; const int32_t all = -1; const uint64_t flags[] = {0, 1, 0x8000};
    put(0, ids, 8); put(12, &one, 4); put(16, &one, 4); put(24, &blend, 4); put(28, &blend, 4); put(32, &all, 4); put(48, flags, 24); put(72, &none, 4);
    TASK::PLAY_ENTITY_SCRIPTED_ANIM(r.ped, reinterpret_cast<uint64_t>(b));
}
bool blows(Resident& r, float d, bool clear) {                              // true: they are busy with it
    const Ped m = me(); const Vector3 a = where(r.ped), b = where(m); const int mine = ENTITY::GET_ENTITY_HEALTH(r.ped);
    if (mine < r.health) { r.landsAt = r.swingTill = 0; r.swingAt = now() + 1300; if (g_set.debug) logf("  sense: hit, and off balance"); }   // hitting them first pays: their own blow is gone
    r.health = mine;
    if (r.landsAt && now() >= r.landsAt) {
        r.landsAt = 0;
        if (d < kFist + .2f && std::abs(a.z - b.z) < .9f && clear && !PED::IS_PED_RAGDOLL(r.ped)) { PED::APPLY_DAMAGE_TO_PED(m, kBlowHurts, 0, r.ped, FALSE, 0xA2719263u); AUDIO::PLAY_PAIN(m, 1, 0.f, FALSE, FALSE); logf("a blow lands, health %d", ENTITY::GET_ENTITY_HEALTH(m)); }
        else logf("a blow misses, %.1f m", d);
    }
    if (now() < r.swingTill) return true;
    if (d > kFist || !clear || std::abs(a.z - b.z) > .9f || now() < r.swingAt || !punches()) return false;
    vh::invoke<void>(CLEAR_AT_ONCE, r.ped, TRUE, TRUE); ENTITY::SET_ENTITY_HEADING(r.ped, std::atan2(-(b.x - a.x), b.y - a.y));
    swing(r, kPunch[now() / 7 % 4]); r.landsAt = now() + 330; r.swingTill = now() + 1000; r.swingAt = now() + 1500 + now() / 3 % 900; r.idleFrom = now();
    return true;
}
void bareHands(Resident& r) {   // some have a gun of their own on them: who comes with their fists leaves it where it is
    if (!WEAPON::IS_PED_ARMED(r.ped, 4)) return;
    const uint32_t fists = WEAPON::_GET_DEFAULT_UNARMED_WEAPON_HASH(r.ped); PED::SET_PED_COMBAT_ATTRIBUTES(r.ped, 6, FALSE);   // 6: always takes the best weapon
    vh::invoke<void>(IN_HAND, r.ped, fists ? fists : 0xA2719263u, TRUE, 0, FALSE, FALSE, 0); if (g_set.debug) logf("  sense: puts their own gun away");
}
void attack(Resident& r) {   // somebody who goes for the player. Left to itself the game makes ordinary people run from this very order (NATIVE.md)
    const Ped m = me();
    PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(r.ped, TRUE);
    if (r.is == rules::Character::Fights) bareHands(r);
    if (r.is == rules::Character::Fights) PED::SET_PED_COMBAT_ABILITY(r.ped, 2), PED::SET_PED_COMBAT_MOVEMENT(r.ped, 2);   // comes closer, and does not wait
    vh::invoke<void>(TASK_COMBAT_PED, r.ped, m, 0u, 2, 0, 0);                    // 2: fight, whatever they are like
    for (int f : {7, 23, 43}) PED::SET_PED_COMBAT_ATTRIBUTES(r.ped, f, TRUE);     // always fights, also bare hands against a gun, and does not run. After the order: it loads their own settings again
    for (int f : {8, 15, 76, 90, 145}) PED::SET_PED_COMBAT_ATTRIBUTES(r.ped, f, FALSE);
    if (r.is == rules::Character::Fights) PED::SET_PED_COMBAT_ATTRIBUTES(r.ped, 6, FALSE);
}
void turnTo(Resident& r, rules::Character c, const char* why) {             // somebody changes their mind: from here on they are like that
    static const char* const names[] = {"flees", "hides", "gives up", "fights", "is armed", "shouts"};
    logf("resident %s: %s", names[int(c)], why);
    if (c != rules::Character::Flees && c != rules::Character::Hides) r.calls = false;
    r.is = c; r.since = std::max<uint64_t>(1, now() - 1000); r.way.clear(); r.settled = r.leaving = false; r.gunpoint = 0; r.chasing = r.fightsFrom = 0; r.onTheSpot = false;
    PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(r.ped, FALSE);
}
void act(Resident& r) { if (r.dozes) { r.dozes = false; PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(r.ped, FALSE); }
    using C = rules::Character;
    r.acted = true; g_v->ours.take(g_v->k->vi);
    static const char* const names[] = {"flees", "hides", "gives up", "fights", "is armed", "shouts"};
    logf("resident %s%s, nerve %.2f", names[int(r.is)], r.calls ? " and will call" : "", r.nerve);
    takeOver(r);
    if (r.is == C::Fights || r.is == C::Armed || r.is == C::Blusters) sayOne(r.ped, kAnger); else if (r.is != C::Hides) sayOne(r.ped, kFear, int(r.nerve * 4));   // who hides keeps quiet
    if (!r.calls) return;
    rules::Dice dice{now() ^ uint64_t(r.nerve * 1e6f)};
    r.onTheSpot = apart(where(r.ped), where(me())) > 4.f && !clearTo(r.ped, me()) && dice.chance(rules::kOnTheSpot);
    r.startCall = std::max<uint64_t>(r.startCall, now() + (r.onTheSpot ? 2000 : r.is == C::Flees ? 6000 : 2500));
}
void arm(Resident& r) {                                                    // the gun is there some frames later: see draw()
    if (!giveWeapon(r.ped, kPistol)) vh::invoke<int>(VISE_GIVE, r.ped, uint64_t(kPistol), uint64_t(1), uint64_t(2));
    r.drawUntil = now() + 5000;
}
void draw(Resident& r) {
    if (!r.drawUntil) return;
    if (WEAPON::HAS_PED_GOT_WEAPON(r.ped, kPistol, 0, FALSE)) { r.drawUntil = 0; vh::invoke<void>(IN_HAND, r.ped, kPistol, TRUE, 0, FALSE, FALSE, 0); logf("resident has the gun"); }
    else if (now() > r.drawUntil) { r.drawUntil = 0; logf("the gun never came"); }
}
bool asleep(const Resident& r) { return r.knows < rules::kUneasy && PED::IS_PED_USING_SCENARIO_HASH(r.ped, kAsleep); }
void loud(Visit& v, rules::Noise n, const Resident* only = nullptr) {
    rules::Dice d{now()};
    for (Resident& r : v.people) if (!r.acted && exists(r.ped) && (!only || only == &r)) {
        const float m = apart(where(r.ped), where(me())), in = rules::findsOut(n, m, asleep(r), d.roll());
        r.knows = std::max(r.knows, std::min(.95f, rules::wake(n, m)));
        if (in <= 0) continue;
        const uint64_t at = now() + uint64_t(in * 1000);
        if (!r.findsOut || at < r.findsOut) r.findsOut = at;
        logf("resident at %.1f m heard it, and finds out in %.1f s", m, in);
    }
}
void straightTo(const Ped& p, const Vector3& to, float speed, int ms) {  // the homes have no paths of the game: a straight line, the way VI Interiors walks its people; two values to a cell
    auto two = [](auto a, auto b) { uint32_t x, y; memcpy(&x, &a, 4); memcpy(&y, &b, 4); return uint64_t(y) << 32 | x; };
    vh::invoke<void>(0xB0E190742894A84Bull, p, two(to.x, to.y), two(to.z, 0), two(speed, ms), two(0, 40000.f), two(.5f, 0), uint64_t(0), uint64_t(0), uint64_t(0), uint64_t(0), uint64_t(0));
}
ways::At spot(const Vector3& v) { return {v.x, v.y, v.z}; }
ways::Net netOf(const Home& h) { return ways::read(peopleFile(h.name)); }  // from the player's own VI Interiors
void go(Resident& r, std::vector<ways::At> way) {
    r.way = std::move(way); r.step = 0; r.legAt = 0; r.again = false;
    if (!r.way.empty()) { PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(r.ped, TRUE); TASK::CLEAR_PED_TASKS(r.ped, FALSE, FALSE); }   // else the game stops them to be startled
    if (r.way.size() > 1 && ways::flat(r.way[0], spot(where(r.ped))) < .8f) r.step = 1;   // the first place is where they are
}
void stay(Resident& r) { if (!r.way.empty()) { r.way.clear(); PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(r.ped, FALSE); } }
bool walks(Resident& r, float speed) {  // the next bit of their way; false when there is none (any more)
    if (r.way.empty()) return false;
    const ways::At at = spot(where(r.ped));
    if (ways::flat(at, r.way[r.step]) < .55f) { ++r.step; r.legAt = 0; }
    if (r.step >= r.way.size()) { stay(r); return false; }
    const ways::At& to = r.way[r.step]; const float d = ways::flat(at, to);
    if (!r.legAt) r.closest = d, r.closerAt = now();
    if (d < r.closest - .25f) r.closest = d, r.closerAt = now();
    if (now() - r.closerAt > 1800) {
        if (g_set.debug) logf("  sense: stuck on the way, step %zu, %.1f m to go", r.step, d);
        if (r.again) { stay(r); return false; }
        r.again = true; r.legAt = 0; r.closest = d; r.closerAt = now(); vh::invoke<void>(CLEAR_AT_ONCE, r.ped, TRUE, TRUE);
    }
    if (!r.legAt || now() - r.legAt > 1200) { r.legAt = now(); straightTo(r.ped, {to.x, to.y, to.z}, speed, 6000); }
    return true;
}
void getAway(Visit& v, Resident& r, bool outside) {  // out of the home, or else as far away in it as possible
    const ways::At at = spot(where(r.ped)), you = spot(where(me()));
    std::vector<ways::At> w;
    r.leaving = false;
    if (outside && !v.net.empty()) {
        std::vector<ways::At> doors;
        for (const Door* o : v.k->doors) doors.push_back({o->x, o->y, o->z + 1.f});
        w = ways::out(v.net, at, &you, doors); r.leaving = !w.empty();
    }
    if (w.empty() && !v.net.empty()) w = ways::hide(v.net, at, you);
    if (g_set.debug) logf("  sense: %s, %zu steps", r.leaving ? "runs out" : w.empty() ? "has no way" : "runs to hide", w.size());
    if (w.empty()) TASK::TASK_FLEE_PED(r.ped, me(), 0, -1); else go(r, std::move(w));
}
bool stopped(const Resident& r) { return PED::IS_PED_RAGDOLL(r.ped); }  // knocked down: no call for now
void police(Visit& v, int stars, const char* why, float later = 0, bool untold = false) {
    if (!g_set.police) return;
    if (PLAYER::GET_MAX_WANTED_LEVEL() <= 0) return logf("%s, but another mod keeps the police away", why);
    if (g_police.at && apart(g_police.to, where(v.k)) > 60.f) g_police = {};   // a call from another home: that is where they go now
    const bool first = !g_police.at;
    g_police.stars = std::max(g_police.at ? g_police.stars : 0, stars);
    if (!g_police.at) g_police.at = now() + uint64_t((rules::kPoliceAfterCall + later) * 1000), g_police.to = where(v.k);
    logf("police told: %s, %d stars", why, stars);
    if (g_set.messages && !later && first && !untold) say("The police know. Get out of there.");
}
void resident(Visit& v, Resident& r, float seconds) {
    using C = rules::Character;
    if (!exists(r.ped) || ENTITY::IS_ENTITY_DEAD(r.ped)) { if (r.onPhone) callStopped(v, r); return; }   // and somebody else may call
    // Knocked out is out, for the rest of the visit: any task given to them now would put them back on their feet.
    const bool falls = PED::IS_PED_RAGDOLL(r.ped), beaten = PED::WAS_PED_KNOCKED_OUT(r.ped);
    if (!falls) r.downAt = 0; else if (!r.downAt) r.downAt = now();
    if (beaten && r.onPhone && !falls) { hangUp(r); r.dialled = 0; if (g_set.messages) say("You stopped the call."); }
    if (!r.out && (beaten || (r.downAt && now() - r.downAt > 3500))) {
        r.out = true; logf("resident is out cold (knocked out %d, down for %.1f s)", beaten, r.downAt ? float(now() - r.downAt) / 1000.f : 0.f);
        r.calls = false; r.way.clear(); r.findsOut = 0; if (!r.acted) { r.acted = true; g_v->ours.take(g_v->k->vi); }
    }
    if (r.out) { if (g_set.debug && now() - r.downLog > 4000) { r.downLog = now(); logf("  sense: out cold, ragdoll %d, knocked out %d, gets up %d", falls, beaten, TASK::IS_PED_GETTING_UP(r.ped)); } return; }
    if (falls) {                                                            // on the floor for now: hands off, or they stand up at once
        if (r.onPhone) { logf("call stopped at %.1f s", r.dialled); hangUp(r); r.dialled = 0; quiet(v); if (g_set.messages) say("You stopped the call."); if (r.nerve < rules::kBrave) r.calls = false; }
        r.startCall = std::max<uint64_t>(r.startCall, now() + 12000); return;
    }
    const Ped m = me();
    const float d = apart(where(r.ped), where(m));
    // Somebody asleep does not see a gun. The game would have them jump up at once: its events are kept from them, until a gun close by has been on them for a moment.
    const bool dozes = !r.acted && asleep(r);
    if (dozes != r.dozes) { r.dozes = dozes; if (!r.acted) PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(r.ped, dozes); }
    if (dozes && v.trespass) v.ours.take(v.k->vi);                          // VI Interiors puts whoever is aimed at beside the bed in one jump: from now on they are ours
    if (dozes && v.trespass && d < 3.f && PLAYER::IS_PLAYER_FREE_AIMING_AT_ENTITY(0, r.ped) && (r.stirs += seconds) > 2.5f) { r.knows = rules::kUneasy; logf("resident wakes with a gun on them"); PED::SET_PED_SHOULD_PLAY_NORMAL_SCENARIO_EXIT(r.ped); TASK::TASK_HANDS_UP(r.ped, 12000, m, -1, 0); return; }   // out of bed the way the game has it, then the hands up
    if (!dozes && v.trespass && (PLAYER::IS_PLAYER_FREE_AIMING_AT_ENTITY(0, r.ped) || (r.onPhone && aimedPast(r.ped))) && !PED::IS_PED_IN_COMBAT(r.ped, m) && !(r.acted && r.is == C::Fights && r.nerve >= rules::kBrave)) {
        // At gunpoint the game takes over: hands up, and it offers to rob them. Hands off until the gun is away.
        if (now() > r.heldUntil) logf("resident held up%s", r.onPhone ? ", the call is stopped" : "");
        if (r.onPhone) { vh::invoke<void>(CLEAR_AT_ONCE, r.ped, TRUE, TRUE); callStopped(v, r); }
        r.dialled = 0; r.knows = 1; r.since = 0; stay(r); r.settled = true;
        if (r.acted && (r.is == C::Fights || r.is == C::Blusters)) turnTo(r, r.nerve < .7f ? C::GivesUp : C::Fights, r.nerve < .7f ? "at gunpoint" : "and the gun does not stop them");
        r.held += seconds;
        if (r.calls && r.held > 2.f && r.nerve < rules::kBrave) { r.calls = false; logf("resident will not call any more: threatened"); }   // the brave ones try once more
        if (v.chest.placed && v.chest.is == rules::Chest::Safe && !v.chest.key && !v.chest.open && d < 6.f && r.held > rules::kGivesKey) {
            v.chest.key = true; logf("the key of the safe, after %.1f s", r.held); if (g_set.messages) say(v.chest.code ? ("They tell you the code of the safe: " + codeOf(*v.k) + ".").c_str() : "They give you the key of the safe.");
        }
        r.heldUntil = now() + 2500; r.startCall = now() + 12000;
        return;
    }
    if (now() < r.heldUntil) return;
    if (!r.acted) {
        if (!v.trespass && !v.inside) return;
        rules::Senses s;
        s.asleep = asleep(r);
        s.close = d < 4.f;
        const bool sight = vh::invoke<bool>(CAN_PED_SEE, r.ped, m), clear = clearTo(r.ped, m);
        const Vector3 a = where(r.ped), b = where(m);
        const float facing = std::cos(std::atan2(-(b.x - a.x), b.y - a.y) - ENTITY::GET_ENTITY_HEADING(r.ped));   // 1: right before them
        s.sees = clear && (sight || (d < 6.f && facing > .35f));
        s.hears = vh::invoke<bool>(CAN_PED_HEAR, r.ped, m);
        if (!v.trespass) {                                                  // an open door by day: no burglar yet, but nobody lets a stranger walk about for long
            if (s.asleep || !s.sees || d > 10.f) return;
            if (v.strangeAt != now()) v.strangeAt = now(), v.strange += seconds;
            if (v.strange >= rules::kAsks && !v.asked) {
                v.asked = true; logf("resident sees a stranger at %.1f m", d); TASK::TASK_TURN_PED_TO_FACE_ENTITY(r.ped, m, 4000, 0, 0, 0); sayOne(r.ped, kFear, 2);
                if (g_set.messages) say("They don't know you, and want you out of their home.");
            }
            if (v.strange >= rules::strangerFor(v.k->home->kind) || (WEAPON::IS_PED_ARMED(m, 4) && PLAYER::IS_PLAYER_FREE_AIMING(0)) || PED::IS_PED_SHOOTING(m)) { v.trespass = true; r.knows = 1.f; logf("trespassing in %s: a stranger who stays", v.k->home->name); }
            return;
        }
        if (PED::IS_PED_SHOOTING(m)) r.knows = std::max(r.knows, rules::wake(rules::Noise::Shot, d));
        r.knows = rules::notice(r.knows, s, seconds);
        if (g_set.debug && now() - r.logged > 1500) { r.logged = now(); logf("  sense: %.1f m, sight %d, clear %d, facing %.2f, hears %d, asleep %d, knows %.2f", d, sight, clear, facing, s.hears, s.asleep, r.knows); }
        if (r.knows >= rules::kUneasy && !r.uneasy) { r.uneasy = true; logf("resident uneasy at %.1f m (sees %d hears %d asleep %d)", d, s.sees, s.hears, s.asleep); }
        if (r.knows >= 1.f || (r.findsOut && now() >= r.findsOut)) act(r);
        return;
    }
    if (r.since && now() - r.since > 900) {                                 // VI Interiors has let go: now what they are like
        r.since = 0;
        if (r.is == C::GivesUp || r.is == C::Fights || r.is == C::Armed || r.is == C::Blusters) vh::invoke<void>(CLEAR_AT_ONCE, r.ped, TRUE, TRUE);
        if (r.onTheSpot) vh::invoke<void>(CLEAR_AT_ONCE, r.ped, TRUE, TRUE);
        else if (r.is == C::Flees || r.is == C::Hides) getAway(v, r, r.is == C::Flees);
        if ((r.is == C::Flees || r.is == C::Hides) && !r.calls && !r.onTheSpot && r.way.empty()) { TASK::TASK_COWER(r.ped, 90000, m, 0); r.settled = true; }   // nowhere to go
        if (r.is == C::Blusters) r.patience = now() + 6000 + uint64_t(r.nerve * 7000), r.shoutAt = 0;
        if (r.is == C::GivesUp) TASK::TASK_COWER(r.ped, 90000, m, 0);   // hands up does nothing in this game
        if (r.is == C::Fights || r.is == C::Armed) {
            if (r.is == C::Armed) { arm(r); PED::SET_PED_ACCURACY(r.ped, 25); }
            attack(r);
            r.fightsFrom = now(); r.chaseAt = now() + 2500;
        }
    }
    if (r.is == C::Blusters && r.patience && !stopped(r)) {                 // up to a few steps away, and shouting; who stays gets what was promised
        const bool clear = clearTo(r.ped, m);
        if (clear && d < 9.f && now() >= r.shoutAt) { TASK::TASK_TURN_PED_TO_FACE_ENTITY(r.ped, m, 2500, 0, 0, 0); sayOne(r.ped, kAnger); r.shoutAt = now() + 3500; }
        if (!r.way.empty()) { if (clear && d < 3.5f) stay(r), TASK::CLEAR_PED_TASKS(r.ped, FALSE, FALSE); else walks(r, 1.6f); }
        else if ((!clear || d > 5.f) && d < 25.f && v.inside && !v.net.empty() && now() > r.chaseAt) { r.chaseAt = now() + 3000; go(r, ways::to(v.net, spot(where(r.ped)), spot(where(m)))); }
        if (v.inside && ((d < 1.9f && clear) || (now() > r.patience && d < 9.f))) turnTo(r, C::Fights, d < 1.9f ? "too close" : "out of patience");
        return;
    }
    if (r.is == C::Fights && r.nerve < rules::kBrave && r.fightsFrom && PLAYER::IS_PLAYER_FREE_AIMING_AT_ENTITY(0, r.ped)) {   // in the fight, and then a gun
        if ((r.gunpoint += seconds) > .7f) { sayOne(r.ped, kFear); stay(r); turnTo(r, C::GivesUp, "a gun in the fight"); return; }
    }
    if (r.is == C::Fights && r.fightsFrom && !stopped(r) && !ENTITY::IS_ENTITY_DEAD(r.ped)) {
        bareHands(r); const bool busy = r.swingTill > 0;
        if (v.inside && blows(r, d, clearTo(r.ped, m))) { r.way.clear(); r.chasing = 0; return; }
        if (busy) { r.swingTill = 0; vh::invoke<void>(CLEAR_AT_ONCE, r.ped, TRUE, TRUE); attack(r); r.chaseAt = now() + 300; }      // the stance again until the next one
    }
    if ((r.is == C::Fights || r.is == C::Armed) && r.fightsFrom && !stopped(r)) {   // a fight needs time: only when nothing at all has come of it for a while, once more and without the game's own fear
        const bool gun = r.is == C::Armed && WEAPON::HAS_PED_GOT_WEAPON(r.ped, kPistol, 0, FALSE), drawn = WEAPON::IS_PED_ARMED(r.ped, 4), near_ = clearTo(r.ped, m) && d < (r.is == C::Armed ? 20.f : 2.1f); const int health = ENTITY::GET_ENTITY_HEALTH(m);
        if (health < r.playerHealth || PED::IS_PED_SHOOTING(r.ped) || !near_ || !r.idleFrom || r.chasing) r.idleFrom = now();
        r.playerHealth = health;
        if (g_set.debug && now() > r.againAt) { r.againAt = now() + 1500; logf("  sense: %s, %.1f m, near %d, combat %d, melee %d, gun %d drawn %d, idle %.1f s, player health %d", r.is == C::Armed ? "armed" : "fights", d, near_, PED::IS_PED_IN_COMBAT(r.ped, m), PED::IS_PED_IN_MELEE_COMBAT(r.ped), gun, drawn, float(now() - r.idleFrom) / 1000.f, health); }
        if (gun && !drawn && now() > r.drawAt) { r.drawAt = now() + 2000; vh::invoke<void>(IN_HAND, r.ped, kPistol, TRUE, 0, FALSE, FALSE, 0); }
        if (now() - r.idleFrom > 6000) {
            r.idleFrom = now(); logf("resident does nothing: the fight again");
            vh::invoke<void>(CLEAR_AT_ONCE, r.ped, TRUE, TRUE);
            if (gun) vh::invoke<void>(IN_HAND, r.ped, kPistol, TRUE, 0, FALSE, FALSE, 0);
            attack(r); r.chaseAt = now() + 6000;
        }
    }
    if (r.is == C::Fights && r.fightsFrom && !stopped(r) && !ENTITY::IS_ENTITY_DEAD(r.ped) && !WEAPON::IS_PED_ARMED(r.ped, 4)) {   // left alone they take the stance two steps away and wait: up to the player, and then the game's own fight
        const Vector3 to = where(m);
        const bool clear = std::abs(to.z - where(r.ped).z) < 1.f && clearTo(r.ped, m);
        const bool close = (d < 1.25f && clear) || (d < .8f && std::abs(to.z - where(r.ped).z) < 1.f);                                   // not through a wall
        if (r.chasing && (close || (!clear && r.way.empty()) || now() - r.chasing > (r.way.empty() ? 9000u : 25000u))) {
            attack(r);
            stay(r); r.chasing = r.roundUntil = 0; r.chaseAt = now() + (close ? 6000 : 1500);
        } else if ((d > (r.chasing ? 1.1f : v.inside ? kFist : 2.6f) || !clear) && d < 25.f && now() > r.chaseAt) {
            const bool started = !r.chasing;
            if (clear && now() >= r.roundUntil) {                               // straight at them, and again as they move
                if (started || !r.way.empty() || d < r.nearest - .25f) r.nearest = d, r.nearerAt = now();
                if (started || !r.way.empty()) TASK::CLEAR_PED_TASKS(r.ped, FALSE, FALSE);
                stay(r); straightTo(r.ped, to, 2.f, 4000); r.chasing = started ? now() : r.chasing; r.chaseAt = now() + 500;
                if (now() - r.nearerAt > 1500 && !v.net.empty()) {              // they see the player, but something stands between: stairs, a table
                    r.roundUntil = now() + 12000; r.chaseAt = now();
                    if (g_set.debug) logf("  sense: something is in the way at %.1f m, goes round", d);
                }
            } else if (r.way.empty() && !v.net.empty()) {                       // through the home, over the net
                r.goal = spot(to); go(r, ways::to(v.net, spot(where(r.ped)), r.goal));
                if (!r.way.empty()) r.chasing = now(); else r.chaseAt = now() + 3000, r.roundUntil = 0;
            }
            if (started && r.chasing && g_set.debug) logf("  sense: comes after the player, %.1f m, %s", d, clear ? "sees them" : "through the home");
        }
        if (!r.way.empty() && ways::apart(r.goal, spot(to)) > 3.5f) { stay(r); r.chaseAt = now(); }     // the player is somewhere else by now
        else if (!r.way.empty() && !walks(r, 2.f)) r.chaseAt = now() + 300, r.roundUntil = 0;
    }
    draw(r);
    if (r.is == C::Flees || r.is == C::Hides) {
        const bool had = !r.way.empty();
        if (had && !stopped(r) && !walks(r, 2.f)) {                             // there, or stuck
            if (r.leaving && r.again) getAway(v, r, false);                      // no way through: then hide
            else if (r.leaving) TASK::TASK_FLEE_PED(r.ped, m, 0, -1);            // outside the game has paths of its own
            else if (r.told || !r.calls) { TASK::TASK_COWER(r.ped, 90000, m, 0); r.settled = true; }
        }
        if (!r.way.empty() && !r.onPhone && now() < r.startCall + 6000) return;  // first away, then the phone
    }
    if (r.settled && !r.seen && !r.onPhone && (r.is == C::Hides || r.is == C::Flees) && d < 2.6f && clearTo(r.ped, m)) {   // found, in their corner
        r.seen = true; const rules::Found f = rules::found(r.nerve);
        if (f == rules::Found::Stays) sayOne(r.ped, kFear, 1);
        else turnTo(r, f == rules::Found::Bolts ? C::Flees : C::Fights, "found in hiding");
        if (f != rules::Found::Stays) return;
    }
    if (!r.calls || r.told || now() < r.startCall) return;
    for (const Resident& o : v.people) if (&o != &r && (o.onPhone || o.told)) {   // one call is enough
        if (r.onTheSpot || !r.settled) { r.onTheSpot = false; r.calls = false; if (r.way.empty()) turnTo(r, C::Hides, "somebody else calls"); }
        return;
    }
    if (stopped(r)) {
        if (r.onPhone) { logf("call stopped at %.1f s", r.dialled); callStopped(v, r); }
        r.dialled = 0; r.startCall = now() + 12000; if (r.nerve < rules::kBrave) r.calls = false;
        return;
    }
    if (!r.onPhone) {
        r.onPhone = true; stay(r);
        phone(r);
        logf("resident calls, %.0f m away", d);
        if (g_set.messages && d < 40.f) {
            const float up = where(r.ped).z - where(m).z; const bool seen = clearTo(r.ped, m);
            say(up > 2.f ? "Somebody upstairs is calling the police. Stop them." : up < -2.f ? "Somebody downstairs is calling the police. Stop them." : seen ? "They are calling the police. Stop them." : "Somebody in another room is calling the police. Stop them.");
        }
        r.speaks = now() + 1200;
    }
    const bool holds = PED::IS_PED_USING_SCENARIO_HASH(r.ped, kPhone);
    if (!holds && now() - r.phoneAt > 1500) {                               // something took the phone from them: only a call one can see counts
        if (++r.dropped > 3) { logf("resident cannot keep the phone, later again"); hangUp(r); r.startCall = now() + 6000; return; }
        logf("resident takes the phone again"); phone(r);
    }
    if (now() >= r.speaks) {                                                // heard from where they are
        const bool said = sayOne(r.ped, kFear, int(r.dialled / 3.5f) % 2);
        r.speaks = now() + (said ? 3500 : 1500);
        if (g_set.debug) logf("  sense: on the phone %.1f s, holds it %d, %.1f m, seen %d, aimed at %d, says %d", r.dialled, holds, d, clearTo(r.ped, m), PLAYER::IS_PLAYER_FREE_AIMING_AT_ENTITY(0, r.ped), said);
    }
    if (holds) r.dialled += seconds;
    if (r.dialled >= rules::kDial) { r.told = true; hangUp(r); vh::invoke<void>(CLEAR_AT_ONCE, r.ped, TRUE, TRUE); if (r.leaving) TASK::TASK_FLEE_PED(r.ped, me(), 0, -1); else getAway(v, r, r.is == C::Flees); police(v, 1, "a resident called"); }
}

// ---- The dog of the home. It walks as the people do; the game gives it its bark and its bite.
bool wall(const Vector3& from, float a, float far_, Vector3& hit, Vector3& normal, Entity* thing);
constexpr float kBite = 1.35f; constexpr int kBiteHurts = 12;
bool bringDog(Visit& v) {                                                   // near its bed or bowl; in other homes where it can see who comes in
    Pet& p = v.pet;
    if (v.net.empty() || now() - v.began < 2500 || now() < p.tryAt) return false;
    p.tryAt = now() + 1500;
    rules::Dice d{rules::hashOf(v.k->home->name) ^ 0x2545F4914F6CDD1Dull}; const rules::DogSpot at = rules::dogSpot(*v.k->home, strstr(v.k->places->name, "/17") != nullptr);
    const ways::At *best = nullptr, *in = nullptr; float bd = 1e9f, nd = 9.f;
    const bool guards = p.dog->is == rules::Temper::Guards; const Door* front = v.k->doors.empty() ? nullptr : v.k->doors[0];
    if (guards && front) for (const ways::At& a : v.net.at) if (const float o = std::hypot(a.x - front->x, a.y - front->y); o < nd && std::abs(a.z - 1.f - front->z) < 1.f) nd = o, in = &a;   // just inside the front door
    for (int pass = in ? 0 : 1; pass < 2 && !best; ++pass) for (const ways::At& a : v.net.at) {
        float o;
        if (!pass) {                                                        // a guard is of no use behind a door it cannot open: on this floor, and in sight of the front door
            const float far_ = std::hypot(a.x - in->x, a.y - in->y); Vector3 from, h, n; from.x = in->x; from.y = in->y; from.z = in->z;
            if (std::abs(a.z - in->z) > .5f || far_ < 1.5f || far_ > 9.f || wall(from, std::atan2(a.y - in->y, a.x - in->x), far_, h, n, nullptr)) continue;
        }
        if (at.there && std::hypot(a.x - at.x, a.y - at.y) < 4.f) o = std::hypot(a.x - at.x, a.y - at.y) + 3.f * std::abs(a.z - 1.f - at.z);
        else { const float off = toDoor(*v.k, {a.x, a.y, a.z}); o = 100.f + std::abs(off - 4.5f) + d.roll(); }
        if (o < bd) bd = o, best = &a;
    }
    if (!best) return false;
    Place floor{best->x, best->y, best->z - 1.f, 2};
    if (!felt(floor)) return false;                                         // the inside is not there yet
    Vector3 to; to.x = floor.x; to.y = floor.y; to.z = floor.z + .35f;
    if (!spawnPed(modelKey(p.dog->model), to, d.roll() * 6.28f, &p.r.ped) || !exists(p.r.ped)) { logf("the dog was not made"); return false; }
    p.made = true; PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(p.r.ped, TRUE);
    static const char* const is[] = {"guards", "barks", "is shy", "is kind"};
    logf("dog: a %s that %s, at %.2f %.2f %.2f", p.dog->breed, is[int(p.dog->is)], to.x, to.y, to.z); return true;
}
void bark(Visit& v) {
    TASK::TASK_BARK(v.pet.r.ped, me(), FALSE); v.pet.barkAt = now() + 2200 + v.pet.barks % 3 * 700;
    if (v.trespass && v.pet.barks < 3) loud(v, rules::Noise::Bark);
    ++v.pet.barks;
}
void towards(Visit& v, float speed, bool clear) {                           // up to the player: straight when it sees them, or else through the home
    Pet& p = v.pet; const Vector3 a = where(p.r.ped), b = where(me()); const float d = apart(a, b);
    if (d < p.nearest - .25f || d > p.nearest + 1.5f) p.nearest = d, p.nearerAt = now();
    if (now() - p.nearerAt > 1200 && now() > p.roundTill && d > kBite + .25f) p.roundTill = now() + 5000, p.nearerAt = now() + 5000, p.pathAt = 0, p.nearest = 99.f;   // something is in the way: round it
    if (clear && std::abs(a.z - b.z) < .9f && now() >= p.roundTill) { p.r.way.clear(); if (now() >= p.pathAt) p.pathAt = now() + 500, straightTo(p.r.ped, where(me()), speed, 2000); return; }
    if (p.r.way.empty() && now() >= p.pathAt) { p.pathAt = now() + 1500; p.r.way = ways::to(v.net, spot(where(p.r.ped)), spot(where(me()))); p.r.step = 0; p.r.legAt = 0; p.r.again = false; }
    if (!p.r.way.empty()) { walks(p.r, speed); PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(p.r.ped, TRUE); }
}
void dog(Visit& v, float seconds) {
    using T = rules::Temper;
    Pet& p = v.pet; const Ped m = me();
    if (!p.dog || p.dead) return;
    if (!exists(p.r.ped)) { if (!p.made) bringDog(v); return; }
    if (ENTITY::IS_ENTITY_DEAD(p.r.ped)) { p.dead = true; logf("the dog is dead"); return; }
    const Vector3 a = where(p.r.ped), b = where(m); const float d = apart(a, b);
    const bool clear = clearTo(p.r.ped, m) || ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY(m, p.r.ped, FALSE, FALSE);   // close by it looks at legs only: either way counts
    if (!p.awake) {
        if (!v.inside && !v.trespass) return;
        float up = clear && d < 9.f ? (d < 3.5f ? 2.f : .7f) : 0.f;
        if (d < 14.f && vh::invoke<bool>(CAN_PED_HEAR, p.r.ped, m)) up += 1.f;
        if (v.brokeAt && now() - v.brokeAt < 2000 && d < 25.f) up += 3.f;
        p.knows = std::clamp(p.knows + (up > 0 ? up : -.1f) * seconds, 0.f, 1.f);
        if (p.knows < 1.f) return;
        p.awake = true; p.since = now(); logf("the dog noticed the player at %.1f m", d);
        if (p.dog->is == T::Shy) getAway(v, p.r, false);
        else if (p.dog->is != T::Kind) { bark(v); if (p.dog->is == T::Guards && g_set.messages) say(v.trespass ? "A guard dog!" : "The dog does not trust you. Better leave."); }
        return;
    }
    if (p.dog->is != T::Guards && !p.scared && PED::IS_PED_SHOOTING(m)) { p.scared = true; logf("the dog runs from the shots"); getAway(v, p.r, false); }
    if (p.dog->is == T::Shy || p.scared) { if (!p.r.way.empty()) { walks(p.r, 3.f); PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(p.r.ped, TRUE); } return; }
    if (p.dog->is == T::Barks) { if (now() >= p.barkAt && d < 25.f && p.barks < 25) bark(v); return; }
    if (p.dog->is == T::Kind) { if (v.inside && now() - p.since < 40000 && d > 2.f) towards(v, 1.5f, clear); return; }
    // A guard: a moment of barking first, longer for a visitor by day; then it comes, and it bites. Out of the home it lets go.
    if (now() - p.since < (v.trespass ? 1300u : 6000u)) return;
    if (!v.inside && toDoor(*v.k, b) > 5.f) { if (now() >= p.barkAt && d < 25.f) bark(v); p.r.way.clear(); return; }
    if (p.biteTill) { if (now() < p.biteTill) return; p.biteTill = 0; p.pathAt = 0; vh::invoke<void>(CLEAR_AT_ONCE, p.r.ped, TRUE, TRUE); PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(p.r.ped, TRUE); }
    if (d < kBite + .25f && std::abs(a.z - b.z) < 1.5f && clear) {
        if (now() < p.biteAt) return;
        p.r.way.clear(); p.biteAt = now() + 1900; p.biteTill = now() + 700;
        ENTITY::SET_ENTITY_HEADING(p.r.ped, std::atan2(-(b.x - a.x), b.y - a.y)); TASK::TASK_COMBAT_ANIMAL_CHARGE_PED(p.r.ped, m, 0, TRUE);
        PED::APPLY_DAMAGE_TO_PED(m, kBiteHurts, 0, p.r.ped, FALSE, rules::kAnimal); AUDIO::PLAY_PAIN(m, 1, 0.f, FALSE, FALSE); logf("the dog bites, health %d", ENTITY::GET_ENTITY_HEALTH(m)); return;
    }
    if (clear && d < 3.3f && std::abs(a.z - b.z) < .9f && now() > p.leapAt && now() - p.nearerAt > 700 && now() >= p.biteAt) {   // it sees them, and something low is in the way: a leap
        p.leapAt = now() + 3500; p.r.way.clear(); const float w = std::atan2(-(b.x - a.x), b.y - a.y), go_ = std::min(6.f, (d - .7f) / .55f);
        vh::invoke<void>(CLEAR_AT_ONCE, p.r.ped, TRUE, TRUE); PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(p.r.ped, TRUE); ENTITY::SET_ENTITY_HEADING(p.r.ped, w);
        for (int i = 0; i < 3; ++i) { Vector3 u; u.x = -std::sin(w) * go_; u.y = std::cos(w) * go_; u.z = 3.f; ENTITY::SET_ENTITY_VELOCITY(p.r.ped, u); scriptWait(0); }
        logf("the dog leaps from %.1f m", d); p.pathAt = now() + 600; return;
    }
    towards(v, 3.f, clear);
}
void broken(Visit& v) {  // the lock gave: broken open or picked?
    v.open = v.trespass = true;
    const bool ran = g_ranAt && now() - g_ranAt < 2500;                     // with the snap gun one stands still for longer than that
    logf("%s: %s", v.k->home->name, ran ? "door broken open" : "lock picked");
    if (ran) loud(v, rules::Noise::DoorBroken), v.brokeAt = now();
    if (g_set.alarms) v.alarm.opened();
}
void scout(Visit& v) {  // standing still at the door
    if (v.scouted || v.inside || v.open || !g_set.messages) return;
    if (toDoor(*v.k, where(me())) > 2.f || ENTITY::GET_ENTITY_SPEED(me()) > .3f) { v.atDoor = 0; return; }
    if (!v.atDoor) v.atDoor = now();
    if (now() - v.atDoor < 2500 || now() - v.began < 9000) return;          // the people need a moment to be there
    if (g_set.residents && v.people.empty() && now() - v.began < 25000 && !(g_away && isOut(*v.k, today(), CLOCK::GET_CLOCK_HOURS()))) return;   // somebody should be in: just after a save loads they can take a while
    v.scouted = true;
    const bool sleeping = std::all_of(v.people.begin(), v.people.end(), [](const Resident& r) { return asleep(r); });
    std::string t = !g_set.residents ? "" : v.people.empty() ? "No sound from inside." : sleeping ? "It is quiet. Somebody is home, asleep by the sound of it." : v.people.size() > 1 ? "More than one voice inside." : "Somebody is moving around inside.";
    if (v.k->facts.alarm && g_set.alarms) t += v.k->facts.silent ? " It has a silent alarm: the box is inside, by the door." : " It has an alarm: the box is inside, by the door.";
    if (exists(v.pet.r.ped) && !v.pet.dead) { t += v.pet.dog->is == rules::Temper::Guards ? " A dog growls behind the door." : " There is a dog."; if (v.pet.dog->is != rules::Temper::Shy) TASK::TASK_BARK(v.pet.r.ped, me(), FALSE); }
    if (v.k->facts.pickOnly) t += " This door won't give: it takes a snap gun.";
    if (g_book.empty(v.k->home->name)) t += " You have been here not long ago.";
    if (!t.empty()) say(t.c_str() + (t[0] == ' '));
}
// The alarm box: the game's own key panel, on a wall near the door. Nobody made places for it, so the mod looks for a piece of wall when the home is there.
bool wall(const Vector3& from, float a, float far_, Vector3& hit, Vector3& normal, Entity* thing) {
    Vector3 to = from; to.x += std::cos(a) * far_; to.y += std::sin(a) * far_;
    const int test = SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE(from, to, 1 | 16 | 256, me(), 7);
    alignas(16) int struck = 0; alignas(16) Vector3 at, n; alignas(16) Entity what{};
    vh::invoke<Hash>(0xAEF704E212175383ull, test, reinterpret_cast<uint64_t>(&struck), reinterpret_cast<uint64_t>(&at), reinterpret_cast<uint64_t>(&n), reinterpret_cast<uint64_t>(&what), FALSE);
    hit = at; normal = n; if (thing) *thing = what;
    return struck != 0;
}
bool wall(const Vector3& from, float a, float far_, Vector3& hit, Vector3& normal) { return wall(from, a, far_, hit, normal, nullptr); }
constexpr int kBox = 1000;                                                  // whose button: that of the alarm box
void takeButton(Visit& v) {
    if (v.button && vh::invoke<BOOL>(0xBF3072E0CFFAE89Eull, v.button)) vh::invoke<void>(0x00F6E2618E1D85F7ull, v.button);
    v.button = 0; v.buttonFor = -1; v.pressed = false;
}
void offer(Visit& v, int whose, const Vector3& at, const char* words) {     // the plain press of the game, with words of our own (VISE)
    if (v.button && v.buttonFor == whose) return;
    takeButton(v); Vector3 none; v.buttonFor = whose;
    v.button = vh::invoke<int>(0x80354D9FD1E3C19Full, 0x86466347u, at, Entity{}, none, FALSE, FALSE, 0, FALSE);
    if (v.button) { vh::invoke<void>(0x5649534549505431ull, v.button, reinterpret_cast<uint64_t>(words)); vh::invoke<void>(0x1E2183CFA8476A5Bull, v.button); }
    if (whose == kBox) logf("the box: button %d", v.button);
}
bool wantsAway() { return std::fabs(PAD::GET_CONTROL_NORMAL(0, 0x4D8FB4C1u)) > .4f || std::fabs(PAD::GET_CONTROL_NORMAL(0, 0xFDA83190u)) > .4f; }   // INPUT_MOVE_LR, INPUT_MOVE_UD
void handsOff(Visit& v) { if (v.job.on()) vh::invoke<void>(CLEAR_AT_ONCE, me(), TRUE, TRUE); v.job = Job{}; v.jobFor = -1; }
void handsOn(Visit& v, int whose, const Vector3& stand, float face, Hash how) {
    takeButton(v); v.job = Job{}; v.job.stand = stand; v.job.face = face; v.job.how = how; v.job.walk = now(); v.jobFor = whose;
    straightTo(me(), stand, 1.f, 1500);
}
float atWork(Visit& v) {                                                    // how long they are at it, in seconds; below 0: they let go
    Job& j = v.job; const Vector3 m = where(me()); const float off = std::hypot(m.x - j.stand.x, m.y - j.stand.y);
    // Away is away: the first push on the stick, or a gun, and they are free. Whoever still pushes from walking up to it has to let go of the stick first, or push on.
    const bool pushes = wantsAway(); if (!pushes) j.still = true;
    if ((pushes && (j.still || now() - (j.walk ? j.walk : j.began) > 900)) || PLAYER::IS_PLAYER_FREE_AIMING(0)) { logf("the hands: away"); handsOff(v); return -1; }
    if (j.walk) {                                                           // a step or two, and then the hands
        if (off > .22f && now() - j.walk < 1400) return 0;
        if (off > .9f) { logf("the hands: could not get there, %.1f m", off); handsOff(v); return -1; }
        j.walk = 0; j.began = now(); ENTITY::SET_ENTITY_HEADING(me(), j.face); TASK::TASK_START_SCENARIO_IN_PLACE_HASH(me(), j.how, -1, TRUE, 0, j.face, FALSE);
        logf("the hands: at it, %.2f m off", off);
        return 0;
    }
    const bool works = PED::IS_PED_USING_SCENARIO_HASH(me(), j.how); const uint64_t t = now() - j.began;
    if (off > 1.2f || PED::IS_PED_RAGDOLL(me()) || (t > 700 && !works)) { logf("the hands: let go after %.1f s, %.1f m off, at work %d", float(t) / 1000.f, off, works); handsOff(v); return -1; }
    return float(t) / 1000.f;
}
void hangBox(Visit& v) {
    if (v.box.valid() && !v.boxSure && v.inside) {                          // it was hung from outside, maybe before the inside was all there: is there a wall behind it?
        v.boxSure = true; Vector3 e = v.boxSpot, h, n; e.x += v.boxFaces.x * .3f; e.y += v.boxFaces.y * .3f;
        if (!wall(e, std::atan2(-v.boxFaces.y, -v.boxFaces.x), .6f, h, n) || std::abs(std::hypot(h.x - e.x, h.y - e.y) - .3f) > .06f) { logf("alarm box: not on the wall, again"); takeButton(v); remove(v.box); v.boxAt = 0; }
    }
    if (v.box.valid() || v.boxTries >= 30 || now() < v.boxAt || v.net.empty()) return;
    const uint64_t began = GetTickCount64();
    if (!v.scan.door) {
        const Vector3 m = where(me()); float bd = 14.f;
        for (const Door* o : v.k->doors) if (const float d = apart(m, o->x, o->y, o->z + 1.f); d < bd) bd = d, v.scan.door = o;
        if (!v.scan.door) return;
        ++v.boxTries;
    }
    const Door* door = v.scan.door; float& best = v.scan.best; Vector3 &on = v.scan.on, &facing = v.scan.facing; int& hits = v.scan.hits;
    if (v.scan.at == 0 && !v.open && !v.inside) {                                             // shut: what is there now is the door itself, and no place for a box once it has swung open
        const ways::At* near_ = nullptr; float nd = 6.f;
        for (const ways::At& p : v.net.at) if (const float o = std::hypot(p.x - door->x, p.y - door->y); o < nd && std::abs(p.z - door->z - 1.f) < 1.4f) nd = o, near_ = &p;
        if (near_) { Vector3 e, h, n; e.x = near_->x; e.y = near_->y; e.z = door->z + 1.f; wall(e, std::atan2(door->y - e.y, door->x - e.x), nd + .4f, h, n, &v.doorThing); }
    }
    for (++v.scan.looks; v.scan.at < v.net.at.size(); ++v.scan.at) {        // every look costs time of the game: at most some 12 ms of it at once
        if (GetTickCount64() - began > 12) { v.scan.spent += GetTickCount64() - began; return; }
        const ways::At& p = v.net.at[v.scan.at];
        const float off = std::hypot(p.x - door->x, p.y - door->y);
        if (off > 3.8f || std::abs(p.z - door->z - 1.f) > 1.4f) continue;
        Vector3 eye; eye.x = p.x; eye.y = p.y; eye.z = door->z + 1.25f;
        for (int k = 0; k < 24; ++k) {
            const float a = float(k) * .2618f; Vector3 h, n; Entity thing{};
            if (!wall(eye, a, 1.7f, h, n, &thing) || std::abs(n.z) > .1f || (v.doorThing.valid() && thing == v.doorThing)) continue;
            const float to = std::hypot(h.x - eye.x, h.y - eye.y), from = std::hypot(h.x - door->x, h.y - door->y); ++hits;
            if (from < .55f || to < .45f || from + to * .3f >= best) continue;   // not on the door itself, and with room to stand before it
            bool flat = true;                                               // a wall, not the edge of one, or a lamp
            for (const float s : {-.16f, .16f}) for (const float up : {-.3f, .25f}) {
                Vector3 e; e.x = h.x + n.x * .3f - n.y * s; e.y = h.y + n.y * .3f + n.x * s; e.z = eye.z + up; Vector3 h2, n2;
                flat = flat && wall(e, std::atan2(-n.y, -n.x), .5f, h2, n2) && std::abs(std::hypot(h2.x - e.x, h2.y - e.y) - .3f) < .03f;
            }
            if (flat) best = from + to * .3f, on = h, facing = n;
        }
    }
    v.boxAt = now() + 700; const Scan done = v.scan; v.scan = Scan{};       // the next look starts anew
    if (!done.hits) { v.boxAt = now() + 1500; if (v.boxTries < 29) return; }
    if (done.best > 90.f) { if (v.boxTries == 30) logf("no wall for the alarm box, %d hits", done.hits); return; }
    const Vector3 on2 = done.on, facing2 = done.facing; Vector3 at = on2; at.x += facing2.x * .004f; at.y += facing2.y * .004f; at.z = door->z;
    if (!spawnObject(modelKey("prop_am_alarm_keypad_01a"), at, &v.box) || !exists(v.box)) { v.box = Object{}; return; }
    ENTITY::FREEZE_ENTITY_POSITION(v.box, TRUE); ENTITY::SET_ENTITY_COORDS_NO_OFFSET(v.box, at, FALSE, FALSE, FALSE, 0.f);
    ENTITY::SET_ENTITY_HEADING(v.box, std::atan2(facing2.x, -facing2.y));
    v.boxSpot = on2; v.boxFaces = facing2; v.boxSure = v.inside; logf("alarm box at %.2f %.2f %.2f facing %.2f %.2f, %.1f m from the door, look %d, %d ms in %d bits, door known %d", at.x, at.y, at.z, facing2.x, facing2.y, std::hypot(on2.x - door->x, on2.y - door->y), v.boxTries, int(done.spent + GetTickCount64() - began), done.looks, v.doorThing.valid());
}
constexpr float kReach = .55f;                                             // how far from the wall one stands at the keys
void cutAlarm(Visit& v) {  // a button of the game at the box; then it takes a while, and the residents do not wait
    if (!v.box.valid()) return;
    const bool mine = v.jobFor == kBox;
    if (!v.alarm.on || v.cut) { if (mine) handsOff(v); if (v.buttonFor == kBox) takeButton(v); return; }
    if (mine) {
        const float t = atWork(v);
        if (t < 0) { if (g_set.messages) say("You let go of the alarm box."); return; }
        if (t < v.alarm.cut()) return;
        v.cut = true; v.alarm.on = false; v.sound.stop(); handsOff(v); logf("the alarm is off at %.1f s", v.alarm.t);
        if (g_set.messages) say(v.alarm.called ? "The alarm is off, but the police already know." : "The alarm is off. Nobody was warned.");
        return;
    }
    if (v.job.on()) return;
    const float d = std::hypot(where(me()).x - v.boxSpot.x, where(me()).y - v.boxSpot.y);
    if (d < 2.f) offer(v, kBox, v.boxSpot, "SWITCH OFF ALARM");
    if (d > 2.6f && v.buttonFor == kBox) takeButton(v);
    if (v.pressed && v.buttonFor == kBox) {
        Vector3 stand = v.boxSpot; stand.x += v.boxFaces.x * kReach; stand.y += v.boxFaces.y * kReach; stand.z = where(me()).z;
        logf("the box: started"); handsOn(v, kBox, stand, std::atan2(v.boxFaces.x, -v.boxFaces.y), g_set.debug && g_set.hands ? Hash(g_set.hands) : kPanel);
        if (g_set.messages) say("You work on the alarm box. Walk away to let go.");
    }
}
// ---- The safe or strongbox: on a table or a cupboard, its front to where one can stand. The game's own safes stay shut when they stand loose, so what is in one comes to lie on top; a strongbox the game opens itself.
constexpr int kChest = 1001; constexpr Hash kKneel = 0x173F7AA1u;   // the scenario "kneel browse box male average": on the knees, busy with something on the floor
bool under(float x, float y, float from, float to, float& z, Entity* thing) {
    Vector3 a = where(me()), b; a.x = x; a.y = y; a.z = from; b = a; b.z = to;
    const int test = SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE(a, b, 1 | 16 | 256, me(), 7);
    alignas(16) int struck = 0; alignas(16) Vector3 at, n; alignas(16) Entity what{};
    vh::invoke<Hash>(0xAEF704E212175383ull, test, reinterpret_cast<uint64_t>(&struck), reinterpret_cast<uint64_t>(&at), reinterpret_cast<uint64_t>(&n), reinterpret_cast<uint64_t>(&what), FALSE);
    const Vector3 hit = at, up = n; if (!struck || up.z < .95f) return false;
    z = hit.z; if (thing) *thing = what; return true;
}
bool fits(Visit& v, const Place& p, float w, float deep, float high) {      // flat under all of it, nothing around it, and somebody can stand before it
    Strong& c = v.chest; float z = 0; Entity on{};
    if (p.kind == 2 || (p.kind == 0 && c.is == rules::Chest::Safe) || !under(p.x, p.y, p.z + .3f, p.z - .4f, z, &on)) return false;
    const ways::At* by = nullptr; float bd = 1.1f;
    for (const ways::At& a : v.net.at) if (const float o = std::hypot(a.x - p.x, a.y - p.y); o < bd && o > .35f && a.z - z > -.45f && a.z - z < .75f) bd = o, by = &a;   // the net runs a metre above the floor
    if (!by) return false;
    float face = std::atan2(-(p.x - by->x), p.y - by->y);
    if (exists(on)) { const float own = ENTITY::GET_ENTITY_HEADING(on), q = 1.5707963f; face = own + std::round((face - own) / q) * q; }   // straight on the furniture
    const float s = std::sin(face), k = std::cos(face);
    for (const float a : {-1.f, 1.f}) for (const float b : {-1.f, 1.f}) {
        const float dx = a * w * .5f, dy = b * deep * .5f; float z2 = 0;
        if (!under(p.x + dx * k - dy * s, p.y + dx * s + dy * k, z + .3f, z - .2f, z2, nullptr) || std::abs(z2 - z) > .015f) return false;
    }
    Vector3 from = where(me()), h, n; from.x = p.x; from.y = p.y; from.z = z + high * .6f;
    for (int i = 0; i < 8; ++i) if (wall(from, float(i) * .7854f, std::max(w, deep) * .5f + .03f, h, n)) return false;
    for (const Thing& t : v.things) if (!t.taken && exists(t.prop) && apart(where(t.prop), p.x, p.y, z) < .4f) return false;
    c.at = from; c.at.z = z; c.face = face; c.top = z + high; c.stand = where(me()); c.stand.x = by->x; c.stand.y = by->y; c.stand.z = by->z; c.eye = c.stand; c.low = false; c.wall = false; return true;
}
constexpr float kStandWide = .625f, kStandDeep = .52f, kStandHigh = .6f;      // prop_am_drawers_unit_01a, the bedside drawers these homes have anyway: what a safe stands on
int roomOf(const Visit& v, const ways::At& a) {                            // 1 a room with a bed, wardrobe or desk, -1 a bathroom or kitchen, 0 another: what one sees from there, over the furniture
    const Signs* of = nullptr; const std::string as = strchr(v.k->places->name, '/') ? v.k->places->name : std::string(v.k->places->name) + "/15";
    for (const Signs& o : kSignsOf) if (as == o.name) { of = &o; break; }
    if (!of) return 0;
    float good = 99.f, bad = 99.f; Vector3 from = where(me()), h, n; from.x = a.x; from.y = a.y; from.z = a.z + .75f;
    for (int i = 0; i < of->count; ++i) {
        const Sign& o = kSigns[of->first + i]; const float d = std::hypot(o.x - a.x, o.y - a.y); float& best = o.good ? good : bad;
        if (std::abs(o.z - (a.z - 1.f)) > 1.4f || d > (o.good ? 4.5f : 3.5f) || d >= best) continue;
        if (d < .9f || !wall(from, std::atan2(o.y - a.y, o.x - a.x), d - .8f, h, n)) best = d;
    }
    return bad < 99.f && bad < good + 1.f ? -1 : good < 99.f ? 1 : 0;
}
bool byWall(Visit& v, const ways::At& a, int side, float w, float deep, float high, float offDoor) {   // the cabinet, its back to a wall, out of the way
    Strong& c = v.chest; const float floor = a.z - 1.f, dir = float(side) * .7854f; Vector3 from = where(me()), h, n; from.x = a.x; from.y = a.y; from.z = floor + .15f;
    if (!wall(from, dir, 1.5f, h, n) || std::abs(n.z) > .05f || std::hypot(h.x - a.x, h.y - a.y) < .85f) return false;
    const float x = h.x + n.x * (deep * .5f + .03f), y = h.y + n.y * (deep * .5f + .03f), sx = -n.y, sy = n.x;
    if (toDoor(*v.k, {x, y, a.z}) < offDoor) return false;
    bool free = false; const float px = x + n.x * .8f, py = y + n.y * .8f;
    for (const ways::At& o : v.net.at) if (std::abs(o.z - a.z) < .5f) {
        if (&o != &a && std::hypot(o.x - x, o.y - y) < .5f) return false;       // people walk there
        free = free || std::hypot(o.x - px, o.y - py) < .5f;                    // and where one has to stand is known to be floor: some kitchens let everything through
    }
    if (!free) return false;
    for (const float s : {-1.f, 1.f}) for (const float up : {.12f, .5f, 1.f, 1.4f}) {                                          // a flat wall behind all of it, no door or window
        Vector3 e = from, h2, n2; e.x = x + n.x * .3f + sx * s * (w * .5f + .06f); e.y = y + n.y * .3f + sy * s * (w * .5f + .06f); e.z = floor + up;
        if (!wall(e, std::atan2(-n.y, -n.x), .9f, h2, n2) || std::abs((h2.x - h.x) * n.x + (h2.y - h.y) * n.y) > (up > 1.2f ? .07f : .02f)) return false;   // up there a picture may hang
    }
    for (const float s : {-1.f, 0.f, 1.f}) for (const float b : {-1.f, 1.f}) { float z = 0; if (!under(x + sx * s * w * .5f + n.x * b * deep * .5f, y + sy * s * w * .5f + n.y * b * deep * .5f, floor + 1.7f, floor - .15f, z, nullptr) || std::abs(z - floor) > .04f) return false; }   // from high up: kitchen cupboards let a ray through, but not the top on them
    Vector3 mid = from, h3, n3; mid.x = x; mid.y = y; if (wall(mid, std::atan2(sy, sx), w * .5f + .08f, h3, n3) || wall(mid, std::atan2(-sy, -sx), w * .5f + .08f, h3, n3) || wall(mid, std::atan2(n.y, n.x), .7f, h3, n3)) return false;   // room beside it and before it
    float z = floor; under(x, y, floor + .3f, floor - .15f, z, nullptr);
    c.at = from; c.at.x = x; c.at.y = y; c.at.z = z; c.face = std::atan2(n.x, -n.y); c.top = z + high; c.wall = true; c.stand = from; c.stand.x = x + n.x * .8f; c.stand.y = y + n.y * .8f; c.stand.z = a.z; c.eye = c.stand; c.eye.x = a.x; c.eye.y = a.y; c.low = false; return true;
}
bool putChest(Visit& v) {
    Strong& c = v.chest; const bool safe = c.is == rules::Chest::Safe; const float deep = .33f;
    if (c.wall && !exists(c.under)) {                                       // the cabinet first; the box comes on it, its front along that of the cabinet
        Vector3 to = c.at; to.x -= std::sin(c.face) * kStandDeep * .5f; to.y += std::cos(c.face) * kStandDeep * .5f;   // measured from its back
        if (!spawnObject(modelKey("prop_am_drawers_unit_01a"), to, &c.under) || !exists(c.under)) { c.under = Object{}; return false; }
        ENTITY::FREEZE_ENTITY_POSITION(c.under, TRUE); ENTITY::SET_ENTITY_COORDS_NO_OFFSET(c.under, to, FALSE, FALSE, FALSE, 0.f); ENTITY::SET_ENTITY_HEADING(c.under, c.face);
        c.at.z += kStandHigh; c.top = c.at.z + (safe ? .275f : .136f);
    }
    Vector3 at = c.at;
    if (safe) at.x -= std::sin(c.face) * deep * .5f, at.y += std::cos(c.face) * deep * .5f;   // a safe is measured from its back
    if (!spawnObject(modelKey(!safe ? "prop_am_rob_lockbox_03a" : c.code ? "prop_am_rob_safe_small_keypad_01a" : "prop_am_rob_safe_small_keylock_01a"), at, &c.prop) || !exists(c.prop)) { c.prop = Object{}; return false; }
    ENTITY::FREEZE_ENTITY_POSITION(c.prop, TRUE); ENTITY::SET_ENTITY_COORDS_NO_OFFSET(c.prop, at, FALSE, FALSE, FALSE, 0.f); ENTITY::SET_ENTITY_HEADING(c.prop, c.face);
    c.placed = true; c.placedAt = now(); logf("%s at %.2f %.2f %.2f, stand %.2f %.2f %.2f, %s, %d looks in %d ms", safe ? "safe" : "strongbox", c.at.x, c.at.y, c.at.z, c.stand.x, c.stand.y, c.stand.z, c.wall ? "on a cabinet of ours" : "on furniture", c.looks, int(c.spent)); return true;
}
void bringChest(Visit& v) {
    Strong& c = v.chest; const bool safe = c.is == rules::Chest::Safe;
    if (g_book.empty(v.k->home->name) || (!safe && g_book.empty((std::string(v.k->home->name) + "#box").c_str()))) { c.is = rules::Chest::None; logf("the %s was emptied before", safe ? "safe" : "strongbox"); return; }
    rules::Dice d{rules::hashOf(v.k->home->name) ^ 0x94D049BB133111EBull}; c.code = d.chance(.4f); if (g_set.debug && g_set.chest > 2) c.key = true, c.code = g_set.chest == 3;   // 3: with the code, 4: with the key
    const float w = safe ? .39f : .36f, deep = safe ? .33f : .23f, high = safe ? .275f : .136f; const int n = v.k->places->count, first = n ? d.between(0, n - 1) : 0;
    const uint64_t began = GetTickCount64(); const size_t nets = v.net.at.size(), from = nets ? size_t(d.between(0, int(nets) - 1)) : 0, all = size_t(n) + nets * 24;
    if (exists(c.under)) { if (!putChest(v) && ++c.tries > 4) c.is = rules::Chest::None; return; }   // the cabinet stands, the box was not there yet
    for (; c.scan < all; ++c.scan) {                                        // furniture first, then a cabinet of its own: by a bed, wardrobe or desk, or else in any room but a bathroom or kitchen; at most some 10 ms at once
        if (GetTickCount64() - began > 10) { c.spent += GetTickCount64() - began; return; }
        ++c.looks; const size_t i = c.scan; bool ok;
        if (i < size_t(n)) ok = fits(v, kPlaces[v.k->places->first + int((size_t(first) + i) % size_t(n))], w, deep, high);
        else {
            const size_t j = i - size_t(n), round = j / (nets * 8), at = (from + j % (nets * 8) / 8) % nets; if (c.rooms.size() != nets) c.rooms.assign(nets, 9);
            if (c.rooms[at] == 9) c.rooms[at] = roomOf(v, v.net.at[at]);
            ok = c.rooms[at] >= (round == 0 ? 1 : 0) && byWall(v, v.net.at[at], int(j % 8), kStandWide, kStandDeep, kStandHigh + high, round < 2 ? 2.5f : 1.4f);
        }
        if (ok) { c.spent += GetTickCount64() - began; if (!putChest(v)) c.tryAt = now() + 1500, c.is = ++c.tries > 4 ? rules::Chest::None : c.is; return; }
    }
    c.is = rules::Chest::None; logf("no room for the %s", safe ? "safe" : "strongbox"); return;
}
// ---- The keypad and the door: the game's own display, keys and hinge, moved the way its own script does it (NATIVE.md). The camera is ours.
int digitOf(const Known& k, int i) { rules::Dice d{rules::hashOf(k.home->name) ^ 0xC0DEC0DEull}; int n = 0; for (int j = 0; j <= i; ++j) n = d.between(0, 9); return n; }
std::string codeOf(const Known& k) { std::string t; for (int i = 0; i < 4; ++i) t += char('0' + digitOf(k, i)); return t; }
void turn(const Object& o, int joint, float to) { vh::invoke<void>(0xE0D1FF3D2AB4AA5Cull, o, joint, to); }
bool hinged(const Object& o, int joint) { return vh::invoke<BOOL>(0x36281907A619C964ull, o, joint, 0, 0); }
void light(const Object& o, int key, bool on) {
    char name[8]; snprintf(name, sizeof name, "key_%d", key); const int b = vh::invoke<int>(0x3893EDB145357016ull, o, rules::joaat(name));
    if (b > 0 && hinged(o, b)) turn(o, b, on ? 1.f : 0.f);
}
void show(const Object& o, const Pad& p) {                                  // a digit, -2 a dash, -1 nothing
    int d[4]; for (int i = 0; i < 4; ++i) d[i] = i < p.n ? p.in[i] : -2;
    if (vh::invoke<BOOL>(0x93B20676CEE6B075ull, o, 0)) vh::invoke<void>(0xE6A2A7B65BB06E72ull, o, 0, 0, d[0], d[1], d[2], d[3], -1, -1, -1, -1);
}
void padOff(Visit& v) {
    if (!v.pad.on) return;
    if (exists(v.chest.prop)) for (int k = 0; k < 10; ++k) light(v.chest.prop, k, false);
    if (apart(where(me()), v.chest.stand) < 2.5f) { Vector3 to = v.pad.from; ENTITY::SET_ENTITY_COORDS_NO_OFFSET(me(), to, FALSE, FALSE, FALSE, 0.f); ENTITY::SET_ENTITY_HEADING(me(), std::atan2(-(v.chest.at.x - to.x), v.chest.at.y - to.y)); }   // the keys that type also push the player about
    if (v.pad.cam) { CAM::RENDER_SCRIPT_CAMS(FALSE, TRUE, 400, TRUE, FALSE, 0); CAM::SET_CAM_ACTIVE(v.pad.cam, FALSE); CAM::DESTROY_CAM(v.pad.cam, FALSE); }
    ENTITY::FREEZE_ENTITY_POSITION(me(), FALSE); ENTITY::SET_ENTITY_VISIBLE(me(), TRUE); v.pad = Pad{};
}
void padOn(Visit& v) {
    Strong& c = v.chest; takeButton(v); v.pad = Pad{}; Pad& p = v.pad; p.on = true; p.since = p.idle = GetTickCount64(); p.from = c.stand; p.from.z = where(me()).z;
    vh::invoke<BOOL>(0x0BEF5D03B6EBC651ull, c.prop);
    Vector3 key = c.at; const int b = vh::invoke<int>(0x3893EDB145357016ull, c.prop, rules::joaat("key_5")); key.z = (c.at.z + c.top) * .5f;
    if (b > 0) key = ENTITY::GET_WORLD_POSITION_OF_ENTITY_BONE(c.prop, b);
    Vector3 eye = key; eye.x += std::sin(c.face) * .3f; eye.y -= std::cos(c.face) * .3f; eye.z += .07f;
    p.cam = CAM::CREATE_CAMERA(0x19286A9u, FALSE); CAM::SET_CAM_COORD(p.cam, eye, TRUE); CAM::POINT_CAM_AT_COORD(p.cam, key); CAM::SET_CAM_FOV(p.cam, 45.f);
    CAM::SET_CAM_ACTIVE(p.cam, TRUE); CAM::RENDER_SCRIPT_CAMS(TRUE, TRUE, 500, TRUE, FALSE, 0);
    ENTITY::FREEZE_ENTITY_POSITION(me(), TRUE); ENTITY::SET_ENTITY_VISIBLE(me(), FALSE); show(c.prop, p); light(c.prop, p.at, true); logf("the keypad: key_5 is bone %d, code %s, at %.2f %.2f %.2f", b, g_set.debug ? codeOf(*v.k).c_str() : "-", key.x, key.y, key.z);
}
bool wantsOut() {                                                           // INPUT_AIM: right mouse or left trigger; the menu keys do not reach a script here, so Backspace is read from the keyboard
    static bool held = false; DWORD who = 0; GetWindowThreadProcessId(GetForegroundWindow(), &who);
    const bool back = who == GetCurrentProcessId() && (GetAsyncKeyState(VK_BACK) & 0x8000), now_ = back && !held; held = back;
    return now_ || PAD::IS_CONTROL_JUST_PRESSED(0, 0xF84FA74Fu);
}
bool pad(Visit& v) {                                                        // true once the code is right
    Pad& p = v.pad; Strong& c = v.chest; const uint64_t t = GetTickCount64();
    if (PED::IS_PED_RAGDOLL(me()) || apart(where(me()), c.stand) > 2.f || wantsOut() || t - p.idle > 45000) { logf("the keypad: left"); padOff(v); return false; }
    if (p.wait) {                                                           // the last digit stays a moment, then it is right or wrong
        if (t < p.wait) return false;
        p.wait = 0; if (p.right) return true;
        p.n = 0; show(c.prop, p); return false;
    }
    if (t - p.since < 600) return false;
    const float lr = PAD::GET_CONTROL_NORMAL(0, 0x4D8FB4C1u), ud = PAD::GET_CONTROL_NORMAL(0, 0xFDA83190u); const bool moves = std::fabs(lr) > .5f || std::fabs(ud) > .5f;
    if (moves && !p.held) {
        const int to = rules::keyNext(p.at, std::fabs(lr) > std::fabs(ud) ? (lr > 0 ? 1 : -1) : 0, std::fabs(lr) > std::fabs(ud) ? 0 : (ud > 0 ? 1 : -1));
        if (to != p.at) { light(c.prop, p.at, false); p.at = to; light(c.prop, p.at, true); }
        p.idle = t;
    }
    p.held = moves;
    if (PAD::IS_CONTROL_JUST_PRESSED(0, 0xD9D0E1C0u) || PAD::IS_CONTROL_JUST_PRESSED(0, 0xC7B5340Au)) {   // INPUT_JUMP, INPUT_FRONTEND_ACCEPT
        p.idle = t; p.in[p.n++] = p.at; show(c.prop, p);
        if (p.n == 4) { p.right = true; for (int i = 0; i < 4; ++i) p.right = p.right && p.in[i] == digitOf(*v.k, i); p.wait = t + (p.right ? 500 : 900); logf("the keypad: %d%d%d%d is %s", p.in[0], p.in[1], p.in[2], p.in[3], p.right ? "right" : "wrong"); if (!p.right && g_set.messages) say("That is not the code."); }
    }
    return false;
}
void fill(Visit& v) {
    Strong& c = v.chest; if (c.filled) return;
    c.filled = true;
    if (c.hinge >= 0) ENTITY::SET_ENTITY_COLLISION(c.prop, FALSE, FALSE, FALSE);   // its edge and its door kept the game from offering what lies behind them
    rules::Dice dice{(g_book.seed + uint64_t(g_book.minutes / std::max(60, g_set.emptyFor)) * 1000003ull) ^ rules::hashOf(v.k->home->name) * 3}; const std::vector<int> in = rules::inSafe(v.k->home->kind, dice);
    for (size_t i = 0; i < in.size(); ++i) {                                // in it, or on it if there is no door that opens
        const float side = (float(i) - float(in.size() - 1) * .5f) * (c.hinge < 0 ? .13f : .1f), z = c.hinge < 0 ? c.top + .03f : c.at.z + .04f; const float out = c.hinge < 0 ? 0.f : .09f; const bool made = lay(v, in[i], c.at.x + std::cos(c.face) * side + std::sin(c.face) * out, c.at.y + std::sin(c.face) * side - std::cos(c.face) * out, z, c.face);   // well to the front
        if (made && c.hinge >= 0) ENTITY::FREEZE_ENTITY_POSITION(v.things.back().prop, TRUE);
        logf("  from the safe: %s", rules::kItem[in[i]].name);
    }
}
void swing(Visit& v) {                                                      // the door, in a second; what is in it comes once it stands ajar, or it would stick out through the shut door
    Strong& c = v.chest; if (!c.swings) return;
    const float r = std::min(1.f, float(GetTickCount64() - c.swings) / 1000.f); if (exists(c.prop)) turn(c.prop, c.hinge, r * r * (3 - 2 * r));
    if (r > .35f) fill(v);
    if (r >= 1) c.swings = 0;
}
void openSafe(Visit& v) {
    Strong& c = v.chest; c.open = true; vh::invoke<BOOL>(0x0BEF5D03B6EBC651ull, c.prop);
    for (int b = 0; b < 25 && c.hinge < 0; ++b) if (hinged(c.prop, b)) c.hinge = b;   // the first hinge is the door, the others are the keys
    if (c.hinge >= 0) { vh::invoke<void>(0xF9576EEE796A546Aull, c.prop, c.hinge, 0, 0); c.swings = GetTickCount64(); }
    if (c.hinge < 0) fill(v);
    logf("the safe is open, hinge %d", c.hinge); if (g_set.messages) say("The safe is open.");
}
void chest(Visit& v) {
    Strong& c = v.chest; swing(v);
    if (v.pad.done) { if (GetTickCount64() > v.pad.done) padOff(v); return; }
    if (c.is == rules::Chest::None || c.open || !v.stocked || !v.inside) return;
    if (!c.placed) { if (now() >= c.tryAt && now() - v.laidAt > 500) bringChest(v); return; }
    const float d = apart(where(me()), c.stand);
    if (!c.sure && now() - c.placedAt > 3000 && !v.job.on()) {              // some furniture comes a moment later: is it still in the open?
        Vector3 e = c.eye, h, n; e.z = (c.at.z + c.top) * .5f; Entity thing{}; const float far_ = std::hypot(c.at.x - e.x, c.at.y - e.y);
        c.sure = wall(e, std::atan2(c.at.y - e.y, c.at.x - e.x), far_ + .1f, h, n, &thing) && thing == c.prop;
        float top = 0; if (c.sure && c.low) c.sure = under(c.at.x, c.at.y, c.at.z + 1.7f, c.at.z - .1f, top, nullptr) && top < c.top + .06f;
        if (!c.sure) {
            logf("the %s is behind something, again", c.is == rules::Chest::Safe ? "safe" : "strongbox"); if (v.buttonFor == kChest) takeButton(v);
            remove(c.prop); c.placed = false; c.scan = 0; c.tryAt = now() + 500; if (++c.tries > 4) c.is = rules::Chest::None; return;
        }
        logf("it stands well");
    }
    if (c.is == rules::Chest::Box) {                                        // the game opens it and puts the cash in: only remember that the player was at it, or it would never be empty
        c.at_ = d < .9f ? c.at_ ? c.at_ : now() : 0;
        if (c.at_ && now() - c.at_ > 1500) { c.open = true; g_book.done[std::string(v.k->home->name) + "#box"] = g_book.minutes; g_book.save(); logf("at the strongbox"); }
        return;
    }
    if (v.pad.on) {
        if (!pad(v)) return;
        for (int k = 0; k < 10; ++k) light(c.prop, k, false);               // a step back to see the door turn, then the player stands before it again
        Vector3 in = c.at, eye = c.at; in.z = (c.at.z + c.top) * .5f; eye.x += std::sin(c.face) * 1.f - std::cos(c.face) * .3f; eye.y -= std::cos(c.face) * 1.f + std::sin(c.face) * .3f; eye.z = c.top + .35f;
        CAM::SET_CAM_COORD(v.pad.cam, eye, TRUE); CAM::POINT_CAM_AT_COORD(v.pad.cam, in);
        v.pad.done = GetTickCount64() + 2400; openSafe(v); return;
    }
    if (v.jobFor == kChest) {
        const float t = atWork(v);
        if (t < 0) { if (g_set.messages) say("You let go of the safe."); return; }
        if (t > 0 && now() >= c.noiseAt && !c.key) { c.noiseAt = now() + 5000; loud(v, rules::Noise::Bark); }
        if (t < rules::opens(c.key)) return;
        handsOff(v); openSafe(v); return;
    }
    if (v.job.on()) return;
    Vector3 on = c.at; on.z = c.top;
    if (d < 1.3f && v.button && v.buttonFor == kChest && c.key != c.shown) takeButton(v);   // other words, now that they have the key
    if (d < 1.3f) offer(v, kChest, on, !c.key ? "FORCE SAFE" : c.code ? "ENTER CODE" : "OPEN SAFE"), c.shown = c.key;
    if (d > 1.8f && v.buttonFor == kChest) takeButton(v);
    if (v.pressed && v.buttonFor == kChest) {
        if (!v.trespass) { v.trespass = true; logf("trespassing in %s: at the safe", v.k->home->name); }   // in an open home by day: no visitor does this
        if (c.key && c.code) { padOn(v); if (g_set.messages) say(("The code is " + codeOf(*v.k) + ". Move to a digit, jump to press it, aim to leave.").c_str()); return; }
        logf("the safe: started, key %d", c.key); Vector3 stand = c.stand; stand.z = where(me()).z; handsOn(v, kChest, stand, std::atan2(-(c.at.x - stand.x), c.at.y - stand.y), c.low ? kKneel : kKeys);
        if (g_set.messages) say(c.key ? "You open the safe." : "You force the safe, and they can hear it. Whoever lives here has the key.");
    }
}
void leave() {
    if (!g_v) return;
    if (g_v->alarm.on && !g_v->alarm.called) police(*g_v, 2, "the alarm of the home before", std::max(.1f, rules::Alarm::kCalls - g_v->alarm.t));
    padOff(*g_v); handsOff(*g_v); takeButton(*g_v); if (g_v->box.valid()) remove(g_v->box); if (exists(g_v->chest.prop)) remove(g_v->chest.prop); if (exists(g_v->chest.under)) remove(g_v->chest.under);
    int left = 0;
    for (Thing& t : g_v->things) if (!t.taken) { ++left; remove(t.prop); }
    if (exists(g_v->pet.r.ped)) remove(g_v->pet.r.ped);
    if (g_v->taken) { g_book.done[g_v->k->home->name] = g_book.minutes; g_book.save(); }
    if (g_v->trespass) logf("left %s: %d taken, about $%d, %d left", g_v->k->home->name, g_v->taken, g_v->worth, left);
    g_v.reset();
}

void tick(float seconds) {
    const Vector3 at = where(me());
    if (ENTITY::GET_ENTITY_SPEED(me()) > 2.5f) g_ranAt = now();
    if (g_police.at && now() >= g_police.at) {
        const bool close = apart(at, g_police.to) < 150.f;
        logf("police sent: the player is %s", close ? "near" : "gone");
        if (close && PLAYER::GET_PLAYER_WANTED_LEVEL(me()) < g_police.stars) vh::invoke<void>(SET_WANTED, me(), g_police.stars);
        g_police = {};
    }
    int inside = g_vi.PlayerInterior();
    for (const Known& k : g_homes) if (k.vi == inside && apart(at, k.at[0], k.at[1], k.at[2]) > 60.f) { inside = -1; break; }   // not any more: it is told a moment late
    if (g_v && apart(at, g_v->k->at[0], g_v->k->at[1], g_v->k->at[2]) > 90.f) leave();
    if (g_v && inside != g_v->k->vi)                                        // next door: homes can stand wall to wall
        for (const Known& k : g_homes) if (&k != g_v->k && (inside == k.vi || (inside < 0 && toDoor(k, at) < 3.f && toDoor(*g_v->k, at) > 4.f))) { leave(); break; }
    if (!g_v) {
        const Known* best = nullptr; float bd = 35.f;
        for (const Known& k : g_homes) { const float d = inside == k.vi ? 0.f : std::min(apart(at, k.at[0], k.at[1], k.at[2]), toDoor(k, at)); if (d < bd) bd = d, best = &k; }
        if (!best) return;
        g_v = std::make_unique<Visit>(); g_v->k = best; g_v->net = netOf(*best->home); g_v->alarm.there = best->facts.alarm; g_v->alarm.silent = best->facts.silent; g_v->chest.is = !g_set.safes ? rules::Chest::None : g_set.chest >= 0 ? rules::Chest(std::min(g_set.chest, 2)) : rules::chestOf(*best->home); g_v->pet.dog = g_set.dogs ? rules::dogOf(*best->home) : nullptr;
        g_v->wasLocked = g_vi.Locked && g_vi.Locked(best->vi) == 1;
        logf("near %s (kind %d, %s%s%s)", best->home->name, int(best->home->kind), g_v->wasLocked ? "locked" : "open", best->facts.pickOnly ? ", snap gun only" : "", best->facts.alarm ? ", alarm" : "");
    }
    Visit& v = *g_v;
    v.out = v.out || inside != v.k->vi;                                     // seen outside first: right after a jump VI Interiors still says "inside"
    v.inside = v.out && inside == v.k->vi;
    if (g_set.residents) {
        ViPed there[16]; const int n = std::min(16, g_vi.People(v.k->vi, there, 16));
        for (int i = 0; i < n; ++i) {
            Ped p{}; static_assert(sizeof p == sizeof there[i]); memcpy(&p, &there[i], sizeof p);
            bool known = false; for (const Resident& r : v.people) known = known || memcmp(&r.ped, &p, sizeof p) == 0;
            if (!known) { Resident r; r.ped = p; const rules::Person w = rules::personOf(*v.k->home, int(v.people.size()));
                r.is = g_set.everybody >= 0 ? rules::Character(g_set.everybody % 6) : w.is; r.calls = (g_set.calling >= 0 ? g_set.calling != 0 : w.calls) && (r.is == rules::Character::Flees || r.is == rules::Character::Hides); r.nerve = w.nerve; v.people.push_back(r);
                if (v.loud) loud(v, rules::Noise::AlarmLoud, &v.people.back());                              // somebody the game brings in only now was there all along
                else if (v.brokeAt && now() - v.brokeAt < 60000) loud(v, rules::Noise::DoorBroken, &v.people.back());
            }
        }
    }
    if (v.wasLocked && !v.open && (v.inside || g_vi.Locked(v.k->vi) == 0)) broken(v);  // inside a locked home, whichever way: a burglar
    if (!v.stocked && (v.inside || v.open)) stock(v);
    if (g_set.debug && v.laidAt && now() - v.laidAt > 1500) { v.laidAt = 0; lies(v); }
    if (v.inside && !v.trespass && (night() || v.taken)) { v.trespass = true; logf("trespassing in %s", v.k->home->name); }
    const bool settled = !g_resumed || now() - g_resumed > 8000;             // a save that loads takes everything away: nobody stole that
    for (Thing& t : v.things) if (settled && !t.taken && !exists(t.prop)) {
        t.taken = true; ++v.taken; v.worth += rules::kItem[t.item].worth; logf("taken: %s", rules::kItem[t.item].name);
    }
    const bool shot = PED::IS_PED_SHOOTING(me()); bool died = false;
    for (Resident& r : v.people) if (!r.dead && exists(r.ped) && ENTITY::IS_ENTITY_DEAD(r.ped)) r.dead = died = true;
    if (v.trespass && (shot || died)) for (Resident& r : v.people) if (r.acted && !r.dead && !r.out && !r.shaken && !r.onPhone && exists(r.ped)) {   // now it is serious: some lose their nerve, some cannot stay where they are
        using C = rules::Character; r.shaken = true;
        if (r.is == C::Blusters) turnTo(r, r.nerve < .75f ? C::Flees : C::Fights, "it is serious now");
        else if ((r.is == C::Fights && r.nerve < .4f) || (r.is == C::Hides && !r.calls && r.nerve > .5f)) turnTo(r, C::Flees, "it is serious now");
    }
    for (size_t i = 0; i < v.people.size(); ++i) resident(v, v.people[i], seconds);
    dog(v, seconds);
    if (v.alarm.there && g_set.alarms) { hangBox(v); cutAlarm(v); }
    if (!v.pad.on) chest(v);                                                // at the keypad the loop does it, once a frame: a press must not count twice
    if (v.alarm.on) {
        if (!v.beeped) { v.beeped = true; if (!v.alarm.silent) v.sound.loop(L"beep.wav", at, 14.f, g_set.volume * .5f); if (g_set.messages) say(v.alarm.silent ? "A light blinks on the alarm box by the door: a silent alarm. Switch it off, or be quick." : "The alarm box by the door is beeping. Switch it off, or be quick."); }
        if (v.alarm.tick(seconds)) police(v, 2, v.alarm.silent ? "the silent alarm" : "the alarm", 0, v.alarm.silent);
        if (v.alarm.loud() && !v.loud) {
            v.loud = true; v.loudAt = now(); v.sound.loop(L"siren.wav", where(v.k), 70.f, g_set.volume); if (g_set.messages) say("The alarm goes off.");
            loud(v, rules::Noise::AlarmLoud);
        }
        if (v.loud && now() - v.loudAt > 120000) v.sound.stop();              // it has made its point
        DWORD front = 0; GetWindowThreadProcessId(GetForegroundWindow(), &front);
        v.sound.again();
        v.sound.hush(front != GetCurrentProcessId());
    }
    scout(v);
}

void script() {
    for (int tries = 0; !findHomes(); ++tries) {
        if (tries == 20 && exists(me())) {
            const auto lacks = start::lacks();
            if (const char* text = start::tells(lacks)) say(text);
            else logf("VI Interiors has no buildings yet: it makes them at its first start, and they are open after a restart of the game");
        }
        scriptWait(3000);
    }
    if (g_vi.Api() < 3) say("Home Invasions: update VI Interiors to 0.7.1-win.11 or newer for the homes that only a snap gun opens.");
    uint64_t last = GetTickCount64(), saved = now(); int gone = 0; Vector3 place{};      // for how many looks there was no player: a save loads
    for (;;) {
        for (const uint64_t from = GetTickCount64(); g_v && g_v->button && GetTickCount64() - from < 100;) {   // the game tells of a press for one frame only
            scriptWait(0);
            if (vh::invoke<BOOL>(0xBBCAC00C33D6CC3Cull, g_v->button)) g_v->pressed = true;
        }
        for (const uint64_t from = GetTickCount64(); g_v && (g_v->pad.on || g_v->chest.swings) && GetTickCount64() - from < 100;) { scriptWait(0); if (exists(me())) chest(*g_v); }   // the keypad and the door go by the frame
        if (!g_v || (!g_v->button && !g_v->pad.on && !g_v->chest.swings)) scriptWait(100);
        const uint64_t before = last; const Vector3 stood = place;
        const uint64_t real = GetTickCount64(), passed = std::min<uint64_t>(1000, real - last); last = g_beat = real;
        const uint64_t t = g_clock += passed; const float seconds = float(passed) / 1000.f;
        const Ped m = me();
        if (!exists(m)) { if (++gone == 20) { if (g_v) { if (g_v->pad.on) padOff(*g_v); for (Thing& o : g_v->things) remove(o.prop); if (exists(g_v->pet.r.ped)) remove(g_v->pet.r.ped); g_v->button = 0; if (g_v->box.valid()) remove(g_v->box); if (exists(g_v->chest.prop)) remove(g_v->chest.prop); if (exists(g_v->chest.under)) remove(g_v->chest.under); } g_v.reset(); g_police = {}; } continue; }
        gone = 0;
        place = where(m);
        if (real - before > 1500) g_resumed = now();
        if (g_resumed && now() - g_resumed < 20000 && apart(place, stood) > 40.f) {   // somewhere else at once, just after the menu: a save was loaded, none of it happened
            if (g_v) { for (Thing& o : g_v->things) remove(o.prop); if (exists(g_v->pet.r.ped)) remove(g_v->pet.r.ped); g_v->button = 0; if (g_v->box.valid()) remove(g_v->box); if (exists(g_v->chest.prop)) remove(g_v->chest.prop); if (exists(g_v->chest.under)) remove(g_v->chest.under); }
            g_v.reset(); g_police = {}; g_ranAt = g_resumed = 0; logf("a save was loaded"); continue;
        }
        if (ENTITY::IS_ENTITY_DEAD(m)) { leave(); g_police = {}; continue; }
        if (g_set.debug) { static uint64_t next = 0; if (t > next) next = t + 2000, loadSettings(); }
        g_book.minutes += seconds / 60.;
        if (t - saved > 300000) { saved = t; g_book.save(); }
        whoIsOut();
        tick(seconds);
    }
}
}  // namespace

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(module);
        wchar_t path[MAX_PATH]; GetModuleFileNameW(module, path, MAX_PATH); g_dir = path; g_dir.resize(g_dir.find_last_of(L"\\/"));
        g_log = _wfsopen((g_dir + L"\\HomeInvasions.log").c_str(), L"w", _SH_DENYNO);
        logf("Home Invasions %s", kVersion);
        loadSettings(); g_book.load();
        scriptRegister(module, script);
    } else if (reason == DLL_PROCESS_DETACH) scriptUnregister(module);
    return TRUE;
}
