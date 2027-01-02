// What the tip at a door tells, by the script itself: of people and dogs only when the player wants it. tests/world.sh builds and runs it.
#include MADE
#include <cstdio>
#include <string>
#include <vector>
static std::vector<std::string> said; static bool told = false; static int barks = 0; static uint64_t sleeps = 0; static float at[4];
extern "C" {
bool hi_native(uint64_t id, const uint64_t* c, uint32_t, uint64_t* r) {
    switch (id) {
    case HASH_DOES_ENTITY_EXIST: r[0] = c[0] != 0; return true;
    case HASH_PLAYER_PED_ID: r[0] = r[1] = 1; return true;
    case HASH_GET_ENTITY_COORDS: memcpy(r, at, 16); return true;
    case HASH_IS_PED_USING_SCENARIO_HASH: r[0] = sleeps; return true;
    case HASH_TASK_BARK: ++barks; return true;
    }
    return true;
}
bool hi_wait(uint32_t) { return false; } void hi_toast(const char* t) { said.push_back(t); } void hi_log(const char*) {}
bool hi_spawn(int, uint64_t, const Vector3*, float, Entity*) { return false; } bool hi_give(const Entity*, uint32_t) { return false; } void hi_prompt(int, const char*) {}
int hi_play(const char*, const Vector3*, float, float) { return 0; } bool hi_stop(int) { return true; } bool hi_volume(int, float) { return true; }
bool hi_key(int) { return false; } bool hi_focused() { return true; } bool hi_german() { return false; } const char* hi_folder(int) { return "/nowhere"; }
int hi_setting(const char* n, int first) { return std::string(n) == "who_is_home" ? told : first; } void* hi_interiors(const char*) { return nullptr; }
uint32_t hi_mark(const Vector3*, const char*, int) { return 1; } bool hi_line(const Vector3*) { return false; } bool hi_beam(const Vector3*) { return false; } bool hi_goal(const char*) { return true; } uint32_t hi_speak(int, const Vector3*) { return 0; } void hi_hush() {} bool hi_subtitle(const char*, int) { return false; } bool hi_cash(int, int) { return false; } bool hi_cast(uint64_t, uint32_t, const Vector3*, float, Entity*) { return false; } bool hi_games_line() { return false; } bool hi_mission() { return false; } bool hi_lined() { return false; } int64_t hi_room() { return -1; } bool hi_bank(int, int) { return false; } int hi_banked(int) { return 0; } int hi_way() { return 0; } void hi_told(const char*, const char*, const Vector3*) {} bool hi_letter(const char*, int, bool) { return false; } bool hi_marked(uint32_t) { return true; } void hi_unmark(uint32_t) {} const char* hi_test() { return ""; } bool hi_asked() { return false; }
}
static int bad = 0;
static void door(const char* name, const Home& home, int people, bool asleep, const rules::Dog* dog, bool who, const char* expected) {
    static Door front{}; const Door* d = &kDoors[0]; front = *d; Known k{}; Places places{}; k.home = &home; k.places = &places; k.facts = rules::facts(home); k.doors = {&front};
    at[0] = front.x; at[1] = front.y; at[2] = front.z; told = who; sleeps = asleep; barks = 0; said.clear();
    Visit v; v.k = &k; g_clock = 100000; v.began = 40000;
    for (int i = 0; i < people; ++i) { Resident r; r.ped = reinterpret_cast<const Ped&>(*new uint64_t[2]{uint64_t(10 + i), 1}); v.people.push_back(r); }
    if (dog) { v.pet.dog = dog; v.pet.r.ped = reinterpret_cast<const Ped&>(*new uint64_t[2]{99, 1}); }
    scout(v); g_clock += 2600; scout(v); scout(v);
    const std::string got = said.empty() ? "" : said[0];
    if (said.size() > 1 || got != expected || (dog && barks != (dog->is != rules::Temper::Shy))) ++bad, std::printf("%s: \"%s\" instead of \"%s\", %d barks\n", name, got.c_str(), expected, barks);
}
int main() {
    loadSettings(); const Home *plain = nullptr, *alarm = nullptr, *pick = nullptr;
    for (const Home& h : kHomes) { const rules::Facts f = rules::facts(h); if (!f.alarm && !f.pickOnly && !plain) plain = &h; if (f.alarm && !f.silent && !alarm) alarm = &h; if (f.pickOnly && !f.alarm && !pick) pick = &h; }
    static const rules::Dog guard{"", "", rules::Temper::Guards}, shy{"", "", rules::Temper::Shy};
    door("one, told", *plain, 1, false, nullptr, true, "Somebody is moving around inside.");
    door("one", *plain, 1, false, nullptr, false, "");
    door("asleep", *plain, 2, true, nullptr, false, "");
    door("nobody, told", *plain, 0, false, nullptr, true, "No sound from inside.");
    door("nobody", *plain, 0, false, nullptr, false, "");
    door("dog, told", *plain, 2, false, &guard, true, "More than one voice inside. A dog growls behind the door.");
    door("dog", *plain, 2, false, &guard, false, "");
    door("shy dog", *plain, 1, false, &shy, false, "");
    if (alarm) { door("alarm, told", *alarm, 1, false, nullptr, true, rules::facts(*alarm).pickOnly ? "Somebody is moving around inside. It has an alarm: the box is inside, by the door. This door won't give: it takes a snap gun." : "Somebody is moving around inside. It has an alarm: the box is inside, by the door.");
        door("alarm", *alarm, 1, false, &guard, false, rules::facts(*alarm).pickOnly ? "It has an alarm: the box is inside, by the door. This door won't give: it takes a snap gun." : "It has an alarm: the box is inside, by the door."); }
    if (pick) door("snap gun", *pick, 1, false, nullptr, false, "This door won't give: it takes a snap gun.");
    std::printf("at the door: %s (alarm %d, snap gun %d)\n", bad ? "wrong" : "ok", !!alarm, !!pick); return bad != 0;
}
