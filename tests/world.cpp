// Plays a job from beginning to end with the whole script, in a world that has only what the script asks for.
// tests/world.sh builds and runs it.
#include <chrono>
#include <map>
#include <thread>
namespace std::chrono { struct world_clock { using duration = nanoseconds; using rep = duration::rep; using period = duration::period; using time_point = chrono::time_point<world_clock>; static constexpr bool is_steady = true; static inline long long ms = 1000000; static time_point now() { return time_point(milliseconds(ms)); } }; }
#define steady_clock world_clock
#include "../port/platform.cpp"
#undef steady_clock
#include "vi_interiors.h"
#include "places.h"
#include "homes.h"
#include "../port/errand.h"
#include "../port/marks.h"
#include <set>
extern "C" void hi_frame();
#define CHECK(x) do { if (!(x)) { std::printf("world.cpp:%d: %s (step %d)\n", __LINE__, #x, step); std::exit(1); } } while (0)

static bool glinted = false; static int step = 0; static long long stepAt = 0;
static float px, py, pz; static int inside = -1, wanted = 0; static bool dead = false, press = false, asks = false, german = false;
struct Ent { float x, y, z; uint64_t model; }; static std::map<uint64_t, Ent> ents; static uint64_t last = 100;
static std::string log_, button, folder; static std::vector<std::string> lines, said;
struct Mark { Vector3 at; std::string name; bool isFar; }; static std::map<uint32_t, Mark> marks; static uint32_t lastMark = 0;
static bool gamesLine = false, mission = false, drives = false;
static int draws = 0, shownTimes = 0; static bool struckByMe = false, manDead = false, walled = false; static int runs = 0, wanders = 0, cashAsked = 0, cashFor = 0, cashSays = 0; static std::vector<int> voices; static std::vector<std::string> subs;
static int lights = 0, settled = 0; static float from[4], to[4]; static std::set<std::string> unknown;
static long long& ms = std::chrono::world_clock::ms;
struct Written { std::string text; int replies; bool again; }; static std::vector<Written> letters; static bool phone = false, wants_way = false; static Vector3 line; static bool lined = false; static int drawn = 0; static std::string told_way;
static bool wrote(const char* what, int replies) { for (const Written& l : letters) if (l.text.find(what) != std::string::npos && l.replies == replies) return true; return false; }

static const Door* doorOf(const char* name) { const std::string made = std::string(name) + "/17"; for (const Door& d : kDoors) if (made == d.name && getenv("FILES")) return &d; for (const Door& d : kDoors) if (!strcmp(d.name, name)) return &d; for (const Door& d : kDoors) if (made == d.name) return &d; return nullptr; }
static int api() { return 2; } static int count() { return int(sizeof kHomes / sizeof *kHomes); }
static int name(int i, char* out, int size) { return snprintf(out, size_t(size), "%s", kHomes[i].name); }
static int placeOf(int i, float* out) { const Door* d = doorOf(kHomes[i].name); if (!d) return 0; out[0] = d->x + 2; out[1] = d->y; out[2] = d->z; return 1; }
static int playerIn() { return inside; } static int people(int, ViPed*, int) { return 0; } static int zero(int) { return 0; } static int wasLocked = -1; static std::set<int> locks; static int isLocked(int i) { return getenv("RESUME") && locks.count(i); } static int lockIt(int i) { wasLocked = i; locks.insert(i); return 1; } static int unlockIt(int i) { return int(locks.erase(i)); }

extern "C" {
bool hi_native(uint64_t id, const uint64_t* c, uint32_t, uint64_t* r) {
    auto f = [&](int i, int half) { float v; memcpy(&v, reinterpret_cast<const char*>(c + i) + half * 4, 4); return v; };
    switch (id) {
    case HASH_PLAYER_PED_ID: r[0] = 1; r[1] = 1; return true;
    case HASH_DOES_ENTITY_EXIST: r[0] = c[0] == 1 || ents.count(c[0]); return true;
    case HASH_IS_ENTITY_DEAD: r[0] = c[0] == 1 ? dead : manDead; return true;
    case 0xC876053467457493ull: r[0] = draws >= 3 && atoi(getenv("MAN")) != 8 ? 0x145665C6u : 0x5B4BF3B0u; return true;
    case 0x805BFB3500369134ull: r[0] = shownTimes >= 2; return true;              // as if it took two
    case 0x37B27ED0E86B4B03ull: if (c[2]) ++shownTimes; else CHECK(!"hidden once more"); return true;
    case 0xEEBC537984918413ull: r[0] = struckByMe; return true;
    case 0x9202831602BAE8A5ull: ++runs; return true;
    case 0xD8B095E444631F88ull: ++wanders; return true;
    case HASH_GET_ENTITY_COORDS: { float v[4] = {px, py, pz, 0}; if (c[0] != 1) { const Ent& e = ents[c[0]]; v[0] = e.x; v[1] = e.y; v[2] = e.z; } memcpy(r, v, 16); return true; }
    case HASH_START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE: memcpy(from, c, 16); memcpy(to, c + 2, 16); r[0] = 1; return true;
    case 0xAEF704E212175383ull: {
        const bool down = from[2] - to[2] > .1f; float at[4] = {from[0], from[1], 0, 0}, up[4] = {0, 0, 1, 0}; const int yes = down || walled;
        at[2] = std::fabs(from[2] - to[2] - .8f) < .01f ? to[2] + .5f : pz - 1.f;       // furniture where the lists have it, else the floor
        memcpy(reinterpret_cast<void*>(c[1]), &yes, 4); memcpy(reinterpret_cast<void*>(c[2]), at, 16); memcpy(reinterpret_cast<void*>(c[3]), up, 16); r[0] = 2; return true; }
    case 0x43D5F41AED047FF0ull: CHECK(!"the waypoint is the player's"); return true;
    case HASH_GET_ENTITY_MODEL: r[0] = ents[c[0]].model; return true;
    case 0x2FAB58182347222Aull: { bool known = false; for (const auto& [id, e] : ents) known = known || e.model == c[0]; CHECK(known); const float low[4] = {-.1f, -.1f, -.01f, 0}, high[4] = {.1f, .1f, .03f, 0}; memcpy(reinterpret_cast<void*>(c[1]), low, 16); memcpy(reinterpret_cast<void*>(c[2]), high, 16); return true; }
    case HASH_SET_ENTITY_COORDS_NO_OFFSET: memcpy(&ents[c[0]].x, c + 2, 12); ++settled; return true;
    case 0x42E65B68B32C7387ull: ents.erase(*reinterpret_cast<uint64_t*>(c[0])); return true;
    case 0x80354D9FD1E3C19Full: r[0] = 77; return true;
    case 0xBF3072E0CFFAE89Eull: r[0] = 1; return true;
    case 0x00F6E2618E1D85F7ull: button.clear(); return true;
    case 0xBBCAC00C33D6CC3Cull: r[0] = press; press = false; return true;
    case HASH_GET_PLAYER_WANTED_LEVEL: r[0] = uint64_t(wanted); return true;
    case HASH_GET_CLOCK_HOURS: r[0] = 12; return true;
    case HASH_GET_CLOCK_YEAR: r[0] = 2027; return true;
    case HASH_GET_CLOCK_DAY_OF_MONTH: r[0] = 1; return true;
    case HASH_IS_PED_IN_ANY_VEHICLE: r[0] = drives; return true;
    case HASH_DRAW_LIGHT_WITH_RANGE: ++lights; CHECK(std::hypot(f(0, 0) - px, f(0, 1) - py) < 7.1f && c[2] <= 255 && c[3] <= 255 && c[4] <= 255 && f(5, 0) > .1f && f(5, 0) < 2 && f(6, 0) > 0 && f(6, 0) < 150); return true;
    default: { char t[24]; snprintf(t, sizeof t, "%016llX", static_cast<unsigned long long>(id)); unknown.insert(t); } return true;
    }
}
void hi_toast(const char* t) { said.push_back(t); }
bool hi_spawn(int, uint64_t model, const Vector3* at, float, Entity* out) { const uint64_t e[2] = {++last, 1}; ents[last] = {at->x, at->y, at->z, model}; memcpy(static_cast<void*>(out), e, 16); return true; }
bool hi_cast(uint64_t model, uint32_t outfit, const Vector3* at, float, Entity* out) { ++draws; CHECK(outfit == 0x145665C6u); return hi_spawn(1, model, at, 0, out); }
bool hi_give(const Entity*, uint32_t) { return false; }
void hi_prompt(int, const char* t) { button = t; }
int hi_play(const char*, const Vector3*, float, float) { return 0; } bool hi_stop(int) { return true; } bool hi_volume(int, float) { return true; }
bool hi_key(int) { return false; } bool hi_focused() { return true; }
int hi_setting(const char* n, int first) { const std::string s = n; return s == "marlow" ? getenv("MAN") != nullptr : s == "jobs" || s == "glint" ? 1 : s == "safes" || s == "alarms" || (s == "dogs" && getenv("FILES")) ? 0 : first; }
void* hi_interiors(const char* n) {
    static const std::map<std::string, void*> all = {{"ViInteriorsApi", (void*)api}, {"ViInteriorCount", (void*)count}, {"ViInteriorName", (void*)name}, {"ViInteriorPlace", (void*)placeOf}, {"ViPlayerInterior", (void*)playerIn}, {"ViInteriorPeople", (void*)people}, {"ViInteriorLocked", (void*)isLocked}, {"ViInteriorLock", (void*)lockIt}, {"ViInteriorUnlock", (void*)unlockIt}};
    const auto i = all.find(n); return i == all.end() ? nullptr : i->second; }
const char* hi_folder(int which) { return !which ? folder.c_str() : getenv("FILES") ? getenv("FILES") : "/nowhere"; }
bool hi_german() { return german; }
void hi_log(const char* l) { lines.push_back(l); if (strstr(l, "glint: light on")) glinted = true; if (getenv("SHOW")) std::printf("  %s\n", l); }
bool hi_line(const Vector3* at) { if (!at) return lined = false; line = *at; ++drawn; return lined = true; } bool hi_lined() { return lined; } bool hi_games_line() { return gamesLine; } bool hi_mission() { return mission; }
static int64_t room_ = -1; static int bankSays = 0, asked_ = 0, askedFor = 0;
int64_t hi_room() { return room_; } bool hi_bank(int n, int a) { if (!phone) return false; asked_ = n; askedFor = a; return true; } int hi_banked(int n) { return n == asked_ ? bankSays : n == cashAsked ? cashSays : 0; }
bool hi_cash(int n, int a) { if (!phone) return false; CHECK(!cashAsked); cashAsked = n; cashFor = a; return true; } bool hi_subtitle(const char* t, int ms_) { CHECK(ms_ > 500 && ms_ < 9000); subs.push_back(t); return phone; }
uint32_t hi_speak(int n, const Vector3*) { voices.push_back(n); return 1500; } void hi_hush() {}
static bool atEdge = false;
static std::map<uint32_t, std::string> villas;
static std::map<uint32_t, Vector3> pays; static bool beam = false; static Vector3 beamAt;
static std::vector<std::string> goals; static long long goalsFrom = 0; bool hi_goal(const char* t) { if (ms < goalsFrom) return false; if (!goals.empty()) CHECK(goals.back() != t); goals.push_back(t); return true; }
static bool goalWas(const char* de, const char* en) { return !goals.empty() && goals.back().find(german ? de : en) == 0; }
bool hi_beam(const Vector3* at) { if (!at) return beam = false; CHECK(!beam); beamAt = *at; return beam = true; }
uint32_t hi_mark(const Vector3* at, const char* n, int led) { if (led == 2) { CHECK(std::string(n) == (german ? "Villa: reiche Beute" : "Villa: rich house")); villas[++lastMark] = n; return lastMark; } if (!strcmp(n, german ? "Dein Geld" : "Your money")) { CHECK(led == !mission); pays[++lastMark] = *at; return lastMark; } const std::string s = n; atEdge = led; marks[++lastMark] = {*at, n, s == "Job: hand it over" || s == "Auftrag: abgeben"}; if (!marks[lastMark].isFar) CHECK(s == (german ? "Einbruch-Auftrag" : "Break-in job")); return lastMark; }
int hi_way() { const bool w = wants_way; wants_way = false; return w ? 2 : 0; }
void hi_told(const char* t, const char* n, const Vector3* at) { CHECK(strlen(t) <= 240 && (!n) == (!at)); told_way = t; }
bool hi_letter(const char* t, int replies, bool again) { if (t) { CHECK(strlen(t) <= 240); if (phone) letters.push_back({t, replies, again}); } return phone; }
bool hi_marked(uint32_t m) { return marks.count(m) || pays.count(m) || villas.count(m); } void hi_unmark(uint32_t m) { marks.erase(m); pays.erase(m); villas.erase(m); } const char* hi_test() { return getenv("TEST_JOB") ? getenv("TEST_JOB") : ""; } bool hi_asked() { const bool a = asks; asks = false; return a; }
}
static bool logged(const char* what) { for (const std::string& l : lines) if (l.find(what) != std::string::npos) return true; return false; }
static bool heard(const char* what) { for (const std::string& l : said) if (l.find(what) != std::string::npos) return true; return false; }
static void next(int to_ = 0) { step = to_ ? to_ : step + 1; stepAt = ms; lines.clear(); said.clear(); letters.clear(); lights = 0; }
static void stand(float x, float y, float z) { px = x; py = y; pz = z + 1.f; }
static std::string home, target; static size_t before_ = 0;
// A job was open when the game was closed: it is there again, the player is told, and can have the way. Then a save is loaded.
static bool resume() {
    const long long t = ms - stepAt; static int asked = 0;
    const char* open = german ? (phone ? "siehe Handy, Marlow" : "siehe Karte") : (phone ? "see your phone, Marlow" : "see your map");
    switch (step) {
    case 0: { const Door* d = doorOf("int_home_ss_20_house_07"); stand(d->x - 600, d->y, d->z); next(); return false; }
    case 1:
        if (t < 9000) return false;
        CHECK(marks.size() == 1 && !marks.begin()->second.isFar && said.size() == 1 && heard(open) && letters.size() == size_t(phone));
        if (phone) CHECK(letters[0].again && letters[0].replies == 2 && letters[0].text.find("video camera") != std::string::npos);
        wants_way = true; next(); return false;
    case 2: { if (t < 2500) return false; const Vector3 a = marks.begin()->second.at; CHECK(drawn == 1 && lined && atEdge && said.size() == 1 && heard("Way marked, about ") && told_way.find("It's marked. The home is about ") == 0 && std::hypot(line.x - a.x, line.y - a.y) < 30); drives = gamesLine = true; next(20); return false; }
    case 20: if (t < 4500) return false; CHECK(!lined && atEdge && marks.size() == 1 && logged("in a car the game leads")); drives = false; next(21); return false;   // in a car the game's own line, on foot this one
    case 21: if (t < 4500) return false; CHECK(lined && atEdge); mission = true; next(22); return false;
    case 22: if (t < 4500) return false; CHECK(!lined && !atEdge && !beam && marks.size() == 1 && logged("is not shown now")); drives = true; wants_way = true; next(23); return false;   // a mission of the game leads somewhere itself
    case 23: if (t < 4500) return false; CHECK(!lined && !atEdge && told_way.find("Your map calls it \"Break-in job\".") != std::string::npos && heard("Your map calls it") && !heard("pink")); mission = drives = gamesLine = false; next(24); return false;
    case 24: if (t < 6500) return false; CHECK(lined && atEdge && marks.size() == 1 && logged("is shown again")); lined = false; ms += 5000; px += 300; next(3); return false;
    case 3: if (t < 9000) return false; CHECK(logged("a save was loaded") && said.size() == 1 && heard(open) && letters.empty() && marks.size() == 1 && !lined && !atEdge); asks = true; next(); return false;
    case 4: if (t < 2500) return false; CHECK(marks.size() == 1 && (phone ? said.empty() && wrote("Somebody wants ", 2) && !letters[0].again : heard("A job: somebody wants"))); asked = 1; next(5); return false;
    case 5: CHECK(locks.size() == 1); px += 90000; if (t < 500) return false; asks = true; next(6); return false;      // nothing near here: he is told, and the job stands
    case 6: if (t < 2500) return false; CHECK(marks.size() == 1 && letters.empty() && heard("No other job near you") && told_way.find("No other job near you") == 0 && locks.size() == 1); { const Vector3 a = marks.begin()->second.at; stand(a.x - 900, a.y, a.z); } next(7); return false;
    case 7: if (t < 2500) return false; home = kHomes[*locks.begin()].name; asks = true; next(8); return false;
    case 8: if (t < 4500) return false; CHECK(marks.size() == 1 && locks.size() == 1 && kHomes[*locks.begin()].name != home && logged("is open again") && !beam); { const Door* d = doorOf(kHomes[*locks.begin()].name); stand(d->x - 30, d->y, d->z); } next(9); return false;   // another home, and the one before is as it was
    case 9: { if (t < 3000) return false; CHECK(beam); const Door* d = doorOf(kHomes[*locks.begin()].name); stand(d->x - 3, d->y, d->z); next(10); return false; }   // the light is for finding it, not for standing in
    case 10: if (t < 3000) return false; CHECK(!beam); return asked;
    }
    return false;
}
// The thing is to be handed over, and the wallet is full. With BANK=1 the account takes it, with BANK=2 it does not.
static bool full() {
    const long long t = ms - stepAt; const int bank = atoi(getenv("BANK")); const Door* d = doorOf("int_home_ss_22_blue_pitched_house");
    switch (step) {
    case 0: goalsFrom = ms + 5000; room_ = 100; stand(d->x - 600, d->y, d->z); next(); return false;
    case 1: if (t < 9000) return false; CHECK(goalWas("Bring ", "Bring ") && goals.size() == 1); stand(d->x - 1.5f, d->y, d->z); next(); return false;   // told again, once the phone was there
    case 2:
        if (t < 1500) return false;
        CHECK(ents.empty() && !logged("job: done") && logged("the wallet has room for $100"));
        if (phone) { CHECK(asked_ && askedFor > 400 && said.empty()); stand(d->x - 300, d->y, d->z); bankSays = bank; } else CHECK(said.size() == 1 && heard("Your wallet is full"));   // he may walk away meanwhile
        next(); return false;
    case 3:
        if (t < 1500) return false;
        if (phone && bank == 1) { char sum[64]; std::snprintf(sum, sizeof sum, "I sent $%d to your account", askedFor); CHECK(logged("job: done") && wrote(sum, 0) && marks.empty() && ents.empty() && heard("went to your bank account")); return true; }
        CHECK(!logged("job: done") && ents.empty() && marks.size() == 1); if (phone) CHECK(said.size() == 1 && heard("Your wallet is full"));
        stand(d->x - 300, d->y, d->z); room_ = 20000; next(); return false;
    case 4: if (t < 1500) return false; stand(d->x - 1.5f, d->y, d->z); next(); return false;   // some of it paid in, and back again
    case 5: if (t < 1500) return false; CHECK(logged("job: done") && ents.size() >= 3 && marks.empty()); return true;
    }
    return false;
}
// Marlow himself at the door. MAN: 1 he takes it and pays, 2 the police are there, 3 he is hit, 4 he cannot stand there, 5 a mission begins, 6 the wallet takes nothing, 7 it is full.
static uint64_t man() { for (const auto& [id, e] : ents) if (e.z > 0 && logged("marlow waits at")) return id; return 0; }
static bool person() {
    const long long t = ms - stepAt; const int how = atoi(getenv("MAN")); const Door* d = doorOf("int_home_ss_22_blue_pitched_house"); static uint64_t id = 0; static float hx, hy; CHECK(!step || t < 60000);
    auto was = [&](int from, int to_) { for (int v : voices) if (v >= from && v <= to_) return true; return false; };
    switch (step) {
    case 0: walled = how == 4; stand(d->x - 300, d->y, d->z); next(); return false;
    case 1: if (t < 9000) return false; CHECK(ents.empty() && marks.size() == 1 && (!phone || wrote("I'll wait there", 1))); stand(d->x - 50, d->y, d->z); next(); return false;
    case 2:
        if (how == 4) { if (t < 9000) return false; CHECK(ents.empty() && logged("marlow has no place")); stand(d->x - 1.5f, d->y, d->z); next(30); return false; }
        if (t < (how == 8 ? 20000 : 6000)) return false;
        CHECK(logged(how == 8 ? "as somebody else" : "himself") && draws == (how == 8 ? 4 : 3)); CHECK(logged("marlow waits at") && ents.size() == 1 && voices.empty()); id = ents.begin()->first; hx = ents[id].x; hy = ents[id].y;
        { const float away = std::hypot(hx - d->x, hy - d->y); CHECK(away > 1.5f && away < 2.6f && std::fabs(ents[id].z - 1.f - (pz - 1.f)) < 1.3f); }
        CHECK(shownTimes == 2);
        if (how == 5) { mission = true; next(50); return false; }
        if (how == 2) wanted = 1; if (how == 3) struckByMe = true; if (how == 7) room_ = 100;
        pz = ents[id].z; px = hx + (how == 2 ? 15.f : 1.5f); py = hy; drives = how == 1; next(how == 2 ? 20 : how == 3 ? 40 : 3); return false;
    case 3: if (t < 3000) return false; if (how == 1) { CHECK(voices.empty() && !cashAsked); drives = false; } next(4); return false;       // not from the car
    case 4: {
        if (how == 1 && t < 1000) CHECK(!cashAsked && !asked_);              // first they talk
        if (!phone ? !logged("job: done,") : how == 7 ? !asked_ : !cashAsked) return false;
        CHECK(was(1, 7) && was(8, 12) && (how == 7 ? was(16, 16) : was(13, 15)) && !was(17, 18));
        if (how == 1) px += 30; cashSays = how == 6 ? 2 : 1; bankSays = 1; next(5); return false; }
    case 5:
        if (t < 9000) return false;                                          // paid once; he finishes and goes
        CHECK(was(19, 21) && wanders == 1 && !runs && marks.empty() && goalWas(how == 6 || !phone ? "Heb" : "", how == 6 || !phone ? "Pick up" : ""));
        if (phone && how == 1) CHECK(heard("Marlow paid you $") && ents.size() == 1 && letters.empty());
        if (phone && how == 7) CHECK(wrote("to your account", 0) && ents.size() == 1);
        if (phone && how == 6) CHECK(logged("the wallet takes nothing") && ents.size() >= 4 && wrote("Your money lies by the door", 0));
        if (!phone) CHECK(ents.size() >= 4); next(6); px += 60; return false;
    case 6: if (t < 1500) return false; CHECK(!ents.count(id)); return true;  // and is not left behind
    case 20: if (t < 2000) return false; CHECK(was(17, 18) && voices.size() == 1 && runs == 1 && marks.size() == 1 && !logged("job: done")); ents.erase(id); wanted = 0; stand(d->x - 1.5f, d->y, d->z); next(30); return false;
    case 30: if (t < 2500) return false; CHECK(logged("job: done,") && ents.size() >= 3 && !cashAsked && marks.empty()); return true;       // the door does it
    case 40: if (t < 2000) return false; CHECK(was(22, 22) && runs == 1 && heard("You attacked Marlow") && marks.empty() && !cashAsked && !logged("job: done")); return true;
    case 50: if (t < 2000) return false; CHECK(wanders == 1 && voices.empty() && marks.size() == 1); ents.clear(); next(51); return false;
    case 51: if (t < 9000) return false; CHECK(ents.empty()); mission = false; next(52); return false;
    case 52: if (t < 9000) return false; CHECK(ents.size() == 1 && logged("marlow waits at")); return true;                                   // and there he is again
    }
    return false;
}
// A save is loaded in a home: all that lay there is gone at once, and nobody took it.
static bool reload() {
    const long long t = ms - stepAt; const Door* d = doorOf("int_home_ss_20_house_07"); CHECK(!step || t < 60000);
    switch (step) {
    case 0: stand(d->x - 1.5f, d->y, d->z); next(); return false;
    case 1: if (t < 2000) return false; for (int i = 0; i < count(); ++i) if (!strcmp(kHomes[i].name, "int_home_ss_20_house_07")) inside = i; px += 3; next(); return false;
    case 2: if (t < 6000) return false; CHECK(ents.size() >= 2); ents.clear(); ms += 5000; next(); return false;
    case 3: if (t < 20000) return false; CHECK(logged("a save was loaded here") && !logged("taken:")); { static int was = 0; was = inside; inside = -1; px -= 3; if (ents.empty()) lines.clear(), home = std::to_string(was); } next(); return false;
    case 4: if (t < 2000) return false; inside = atoi(home.c_str()); px += 3; next(); return false;                  // out and in again: there it lies, as before
    case 5: if (t < 6000) return false; CHECK(ents.size() >= 2 && !logged("emptied before")); return true;
    }
    return false;
}
static bool play() {                                // true: all is done
    const long long t = ms - stepAt; CHECK(t < 20 * 60000); static int lineFrom = 0;
    switch (step) {
    case 0: { const Door* d = doorOf("int_home_ss_20_house_07"); stand(d->x - 600, d->y, d->z); next(); return false; }
    case 1: case 7:                                 // the first comes by itself, the later ones when asked
        if (step == 1 && !getenv("TEST_JOB")) { mission = t < 5 * 60000; CHECK(!mission || marks.empty()); }      // he does not write in the middle of a mission
        if (marks.empty()) return false;
        CHECK(pays.empty() && !beam);                   // the money of the one before is left behind
        CHECK(!lined); lineFrom = drawn;       // only who asks is shown the way to the home
        if (step == 1) CHECK(getenv("TEST_JOB") ? t < 40000 : t > 3.5 * 60000 && t < 6 * 60000);
        CHECK(marks.size() == 1 && !marks.begin()->second.isFar && (phone ? said.empty() && wrote(german ? "Jemand will " : "Somebody wants ", 2) : heard(german ? "Ein Auftrag: Jemand will" : "A job: somebody wants")));
        for (const std::string& l : lines) { char m[64], a[64], b[64]; if (sscanf(l.c_str(), "job: %63s from %63s to %63s", m, a, b) == 3) home = a, target = b; }
        CHECK(!home.empty() && home != target && wasLocked >= 0 && home == kHomes[wasLocked].name && logged("it is locked now")); { const Vector3 a = marks.begin()->second.at; CHECK(std::hypot(a.x - px, a.y - py) > 250); stand(a.x - 1.5f, a.y, a.z); } next(step == 1 ? 2 : 8); return false;
    case 2: case 8:                                 // outside, then in
        if (t < 2000) return false;
        for (int i = 0; i < count(); ++i) if (home == kHomes[i].name) inside = i;
        if (getenv("FILES")) CHECK(villas.size() == 13);       // all but the one of the job
        px += 2.5f; if (!logged("job: it lies at")) return px -= 2.5f, false;
        next(step == 2 ? 3 : 9); return false;
    case 3: case 9: {                               // to the thing, whichever of them it is
        uint64_t it = 0; for (const auto& [id, e] : ents) it = id; CHECK(it);
        px = ents[it].x - .8f; py = ents[it].y; pz = ents[it].z + .3f; if (button.find(german ? "NEHMEN" : "TAKE") == std::string::npos) return false;
        if (step == 3) CHECK(t < 3000); before_ = ents.size(); press = !getenv("TEST_JOB") || step == 9; next(step == 3 ? 4 : 10); return false; }
    case 4: case 10:
        if (!logged("job: taken")) { CHECK(t < (getenv("TEST_JOB") ? 22000 : 2000)); return false; }
        if (marks.empty() || !marks.begin()->second.isFar) return false;
        CHECK(lined && atEdge && drawn == lineFrom + 1 && line.x == marks.begin()->second.at.x);   // to the door by itself
        CHECK(marks.size() == 1 && ents.size() == before_ - 1 && button.empty() && (phone ? wrote(german ? "Gut. Folge der pinken Linie" : "Good. Follow the pink line", 1) : heard(german ? " zu der Tür, die auf der Karte" : "Bring it to the door"))); CHECK(glinted);
        if (step == 10) { dead = true; next(11); return false; }
        { const Vector3 a = marks.begin()->second.at; inside = -1; wanted = 2; stand(a.x - 1.5f, a.y, a.z); } next(); return false;
    case 5:                                         // not with the police behind
        if (t < 3000) return false;
        CHECK(!lined && logged("at the door, the line ends") && atEdge && marks.size() == 1 && !beam && !logged("job: done") && said.size() >= 1 && heard("police")); { int n = 0; for (const std::string& s : said) n += s.find("police") != std::string::npos; CHECK(n == 1); } wanted = 0; next(); return false;
    case 6:
        if (t < 1500) return false;
        CHECK(goalWas("Heb dein Geld auf.", "Pick up your money.")); CHECK(logged("job: done") && marks.empty() && pays.size() == 1 && !beam && (phone ? wrote("Got it. Your money", 0) && heard("Your money lies on the ground in front of you: ") : heard("Your money lies by the door")) && lights > 20 && ents.size() >= 3);
        for (const auto& [id, e] : ents) CHECK(std::hypot(e.x - px, e.y - py) < 1.6f && std::fabs(e.z - (pz - 1) - .014f) < .002f);
        ents.erase(ents.begin()); next(13); return false;
    case 13:                                        // one bundle is picked up
        if (t < 500) return false;
        CHECK(logged("job: money picked up") && logged(", 1 of ")); if (getenv("FILES")) { step = 12; return true; } /* a villa: one job is enough */ german = true; asks = true; stand(px + 700, py, pz - 1); next(7); return false;
    case 11:                                        // dead with it: gone, and nothing stays behind
        if (t < 500) return false;
        CHECK(logged("job: lost") && (phone ? wrote("verloren? Dann gibt es auch kein Geld", 0) : heard("Auftrag ist geplatzt")) && marks.empty() && !lined); dead = false; next(); return false;
    case 12: if (t < 3000) return false; CHECK(marks.empty()); for (const auto& [id, e] : ents) CHECK(std::hypot(e.x - px, e.y - py) < 90); return true;
    }
    return false;
}
extern "C" bool hi_wait(uint32_t wait) { ms += std::max<uint32_t>(wait, 16); hi_frame(); return !(getenv("LOAD") ? reload() : getenv("MAN") ? person() : getenv("BANK") ? full() : getenv("RESUME") ? resume() : play()); }
int main(int, char** v) { folder = v[1]; phone = getenv("PHONE"); CHECK(hi_start()); hi_script(); if (getenv("MAN")) { std::printf("marlow in person, %s%s: ok\n", getenv("MAN"), phone ? ", on the phone" : ""); return 0; } if (getenv("LOAD")) { std::puts("a save loaded inside a home: ok"); return 0; } if (getenv("BANK")) { std::printf("a full wallet, the account %s: ok\n", !phone ? "cannot be asked" : atoi(getenv("BANK")) == 1 ? "takes it" : "does not"); return 0; } if (getenv("RESUME")) { CHECK(step == 10); std::printf("a job that was still open: ok\n"); return 0; } CHECK(step == 12); std::printf("a job from the call to the money, and one that was lost%s: ok\n", phone ? ", on the phone" : ""); for (const std::string& u : unknown) std::printf("not in this world: %s\n", u.c_str()); }
