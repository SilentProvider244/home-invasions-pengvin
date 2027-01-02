// ---- Marlow himself, where the thing is handed over. Included in the middle of port/extras.h. port/marlow.h has what he says.
// He is there while a job is to be brought to his door, takes it, pays and goes. Where he cannot stand, or is not wanted, the door does it as before.
struct Looks { const char* model; uint32_t outfit; };   // outfit: as the game numbers what somebody has on, and with it the face
constexpr Looks kMarlow = {"a_m_y_aa_skatewear_casual_mixed_mid_00", 0x145665C6u};   // the man of the picture in the phone
enum class Meet { None, Waits, Greets, Takes, Pays, Leaves };
struct Man {
    Ped ped{}; Meet is = Meet::None; std::string door; uint64_t since = 0, turnAt = 0, seenAt = 0; int shown = 0; bool turned = false, paidOut = false; Vector3 at; marlow::Mouth mouth; int thing = 0;
} g_man;
int g_lastLine = 0, g_manTries = 0; uint64_t g_manNext = 0; std::string g_manFor;
bool wantsMan() { return GetPrivateProfileIntW(L"", L"marlow", 1, L"") != 0; }
bool here() { return g_man.is != Meet::None && g_man.is != Meet::Leaves && g_man.door == g_errand.to; }
void speakLine(int line, bool urgent) {
    if (!line) return;
    Vector3 at = where(g_man.ped); at.z += .6f;
    const uint64_t t = GetTickCount64();
    if (g_man.mouth.line && t < g_man.mouth.until && !urgent) { g_man.mouth.say(line, false, t, 0, hi_german()); return; }   // it waits for its turn
    const uint32_t lasts = hi_speak(line, &at); g_man.mouth.say(line, true, t, lasts, hi_german());
    const std::string text = std::string("Marlow: ") + marlow::words(line, hi_german());
    if (!hi_subtitle(text.c_str(), int(g_man.mouth.until - t))) say(text.c_str()); else logf("marlow says %d, %u ms: %s", line, lasts, text.c_str());
}
void speak(marlow::When when, bool urgent = false) { rules::Dice d{GetTickCount64()}; const int line = marlow::pick(when, g_man.thing, g_lastLine, d); g_lastLine = line; speakLine(line, urgent); }
bool silent() { return !g_man.mouth.next && GetTickCount64() >= g_man.mouth.until; }
void manGone(const char* why) { if (g_man.is == Meet::None) return; logf("marlow is gone: %s", why); hi_hush(); if (exists(g_man.ped)) remove(g_man.ped); g_man = {}; }
void manLeaves(bool runs) {
    if (g_man.is == Meet::None || g_man.is == Meet::Leaves) return;
    g_man.is = Meet::Leaves; g_man.since = now(); logf("marlow %s", runs ? "runs" : "goes");
    vh::invoke<void>(CLEAR_AT_ONCE, g_man.ped, TRUE, TRUE); PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(g_man.ped, FALSE);
    if (runs) TASK::TASK_FLEE_PED(g_man.ped, me(), 0, -1); else TASK::TASK_WANDER_STANDARD(g_man.ped, 10.f, 10);
}
bool freeBetween(const Vector3& a, const Vector3& b) {
    const int test = SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE(a, b, 1 | 16 | 256, me(), 7);
    alignas(16) int struck = 0; alignas(16) Vector3 at, n; alignas(16) Entity what{};
    vh::invoke<Hash>(0xAEF704E212175383ull, test, reinterpret_cast<uint64_t>(&struck), reinterpret_cast<uint64_t>(&at), reinterpret_cast<uint64_t>(&n), reinterpret_cast<uint64_t>(&what), FALSE);
    return !struck;
}
// Before the door, on the side away from the middle of the home: on the ground, at the height of the door, with nothing between it and the door.
bool standsAt(const Known& to, Vector3& spot, float& heading) {
    const Vector3 door = doorOf(to); float mx = 0, my = 0; const int n = to.places->count; if (n < 1) return false;
    for (int i = 0; i < n; ++i) mx += kPlaces[to.places->first + i].x / float(n), my += kPlaces[to.places->first + i].y / float(n);
    for (const marlow::Side& s : marlow::sides(door.x, door.y, mx, my)) {
        float z = 0; if (!under(s.x, s.y, door.z + 1.2f, door.z - .9f, z, nullptr) || std::fabs(z - door.z) > .6f) continue;
        Vector3 a = door, b = door; a.x += (s.x - door.x) * .25f; a.y += (s.y - door.y) * .25f; a.z += 1.1f; b.x = s.x; b.y = s.y; b.z = z + 1.1f;
        if (!freeBetween(a, b)) continue;
        Vector3 on = b; on.x += (s.x - door.x) * .6f; on.y += (s.y - door.y) * .6f; if (!freeBetween(b, on)) continue;   // and room for the player before him
        spot = b; spot.z = z + 1.f; heading = std::atan2(-(s.x - door.x), s.y - door.y); return true;
    }
    return false;
}
// Face and clothes go together, and the model has some dozens of them. He is made as the man of the picture, unseen and from far away, and looked at. If the game
// gave somebody else, it is asked again; he is kept, still unseen, until the player comes near.
constexpr int kDraws = 6; Ped g_cast{}; int g_draws = 0; bool g_his = false;
void dropCast() { if (exists(g_cast)) remove(g_cast); g_cast = Ped{}; g_his = false; g_draws = 0; }
void castMan(const Vector3& door) {
    if (exists(g_cast)) { if (g_his || g_draws >= kDraws) return; remove(g_cast); } else g_his = false;
    g_cast = Ped{}; if (g_draws >= kDraws) g_draws = 0;                                       // the one that was kept is gone: once more
    Vector3 at = door; at.z += 1.f; Ped ped{};
    if (!hi_cast(modelKey(kMarlow.model), kMarlow.outfit, &at, &ped) || !exists(ped)) { g_manNext = GetTickCount64() + 1500; return; }
    ENTITY::FREEZE_ENTITY_POSITION(ped, TRUE); PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(ped, TRUE); g_cast = ped; ++g_draws;
    const uint32_t came = uint32_t(vh::invoke<Hash>(0xC876053467457493ull, ped)); g_his = came == kMarlow.outfit;
    if (g_his || g_draws == kDraws) logf("marlow comes as %08X, number %d to turn up", came, g_draws);
}
void bringMan() {
    const Known* to = g_errand.is == errand::Stage::Carried ? homeNamed(g_errand.to) : nullptr;
    if (!to || !wantsMan() || g_bank || hi_mission() || PLAYER::GET_PLAYER_WANTED_LEVEL(me()) > 0) return dropCast();
    if (GetTickCount64() < g_manNext) return;
    if (g_manFor != g_errand.to) g_manFor = g_errand.to, g_manTries = 0, dropCast();
    const Vector3 door = doorOf(*to), p = where(me()); const float d = std::hypot(door.x - p.x, door.y - p.y);
    if (d > 90.f) g_manTries = 0;                 // he comes back, if the player went away and comes again
    if (d > 220.f) return dropCast();
    if (d < 9.f || g_manTries >= 10 || g_vi.PlayerInterior() == to->vi) return dropCast();
    if (d < 200.f) castMan(door);
    if (d > 60.f || !exists(g_cast) || (!g_his && g_draws < kDraws && d > 20.f)) return;
    g_manNext = GetTickCount64() + 700; ++g_manTries; Vector3 spot; float heading = 0;
    if (!standsAt(*to, spot, heading)) { if (g_manTries == 10) logf("marlow has no place at this door: the money will lie there"); return; }
    const Ped ped = g_cast; const bool his = g_his; g_cast = Ped{}; g_his = false; g_draws = 0;
    g_man = {}; g_man.ped = ped; g_man.is = Meet::Waits; g_man.door = g_errand.to; g_man.thing = g_errand.thing; g_man.since = now(); g_man.seenAt = now() + 500; g_man.at = spot;
    ENTITY::FREEZE_ENTITY_POSITION(ped, FALSE); ENTITY::SET_ENTITY_COORDS_NO_OFFSET(ped, spot, FALSE, FALSE, FALSE, 0.f); ENTITY::SET_ENTITY_HEADING(ped, heading); ENTITY::SET_ENTITY_VISIBLE(ped, TRUE);
    TASK::TASK_START_SCENARIO_IN_PLACE_HASH(ped, kPhone, -1, TRUE, 0, 0.f, FALSE);
    logf("marlow waits at %.2f %.2f %.2f, %s, the player is %.0f m away", spot.x, spot.y, spot.z, his ? "himself" : "as somebody else", d);
}
void keepMan() {                                  // every look of the mod, job or not
    if (g_man.is == Meet::None) return bringMan();
    if (!exists(g_man.ped)) { g_manNext = GetTickCount64() + 5000; hi_hush(); g_man = {}; return logf("marlow is gone: the game took him away"); }
    const Vector3 p = where(me()), at = where(g_man.ped); const float d = apart(p, at); const bool dead = ENTITY::IS_ENTITY_DEAD(g_man.ped);
    if (const int line = dead ? 0 : g_man.mouth.turn(GetTickCount64())) speakLine(line, true);
    if (d > 75.f) return manGone("too far away");
    if (g_man.is == Meet::Leaves) { if (d > 40.f || (now() - g_man.since > 240000 && d > 15.f)) manGone("out of sight"); return; }
    const bool mine = ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY(g_man.ped, me(), TRUE, FALSE);
    if (dead || mine) {
        if (dead) hi_hush(); else speak(marlow::When::Hurt, true);
        manLeaves(true); if (!mine || g_errand.is != errand::Stage::Carried) return;      // somebody else did it: the door takes it
        logf("job: the player hurt him"); say(both("You attacked Marlow. The job is off.", "Du hast Marlow angegriffen. Der Auftrag ist geplatzt.")); return endErrand(errand::kNext);
    }
    if (g_man.is == Meet::Pays && !silent() && !hi_mission()) return;                     // the job is done, he finishes what he says
    if (now() >= g_man.seenAt && g_man.shown < 5 && !ENTITY::IS_ENTITY_VISIBLE(g_man.ped)) {
        ++g_man.shown; g_man.seenAt = now() + 500; ENTITY::SET_ENTITY_VISIBLE(g_man.ped, TRUE); logf("marlow was not seen: shown again, %d", g_man.shown);
    }
    if (g_errand.is != errand::Stage::Carried || g_errand.to != g_man.door || hi_mission() || !wantsMan()) return manLeaves(false);
    if (PLAYER::GET_PLAYER_WANTED_LEVEL(me()) > 0) { if (d < 25.f && !g_bank) speak(marlow::When::Police, true), manLeaves(true); return; }
    if (d < 9.f && !PED::IS_PED_IN_ANY_VEHICLE(me(), TRUE, FALSE, FALSE)) {
        if (!g_man.turned) g_man.turned = true, PED::SET_PED_SHOULD_PLAY_NORMAL_SCENARIO_EXIT(g_man.ped), g_man.turnAt = now() + 900;
        if (now() >= g_man.turnAt) g_man.turnAt = now() + 3000, TASK::TASK_TURN_PED_TO_FACE_ENTITY(g_man.ped, me(), 3000, 0, 0, 0);
        if (g_man.is == Meet::Waits && d < 6.f) g_man.is = Meet::Greets, speak(marlow::When::Greets);
    }
}
void manPaid() { if (here()) speak(marlow::When::Leaves), g_man.is = Meet::Pays, g_man.since = now(); }   // before the job is ended
// Before the player gets anything: whether Marlow has said what comes first.
bool manReady() {
    if (g_man.is == Meet::Greets && silent()) { g_man.is = Meet::Takes; g_man.since = now(); speak(marlow::When::Takes); return false; }
    return g_man.is >= Meet::Takes && silent();
}
