// This port's additions to the author's script. Included in the middle of it, in its namespace, before script().
// A thing is made a little above what it lies on, and stays there: down to it, by the lowest point of its model.
void settle(Object& o, float on) {
    alignas(16) Vector3 low, high; vh::invoke<void>(0x2FAB58182347222Aull, vh::invoke<uint64_t>(0x6DEF2C9A2589560Cull, o), reinterpret_cast<uint64_t>(&low), reinterpret_cast<uint64_t>(&high));
    if (!(low.z > -.3f && low.z <= .02f && high.z > low.z && high.z < .5f)) return;   // not told: it stays where it is
    Vector3 at = where(o); at.z = on - low.z + .004f; ENTITY::SET_ENTITY_COORDS_NO_OFFSET(o, at, FALSE, FALSE, FALSE, 0.f);
}

// ---- Jobs: port/errand.h has the rules.
constexpr int kWanted = 1002;                     // whose button: that of the thing somebody wants
errand::Errand g_errand; double g_errandNext = errand::kFirst; bool g_errandRead = false;
Object g_wantedProp; const Known* g_wantedIn = nullptr; Vector3 g_wantedAt; int g_wantedTries = 0; uint64_t g_wantedTryAt = 0;
uint32_t g_mark = 0; bool g_hot = false, g_written = false; uint64_t g_remindAt = 0;   // g_written: the phone has what the open job is about
struct Pay { Object prop; int item; bool had = false; }; std::vector<Pay> g_pay; uint64_t g_payAt = 0; Vector3 g_paySpot;

std::wstring errandFile() { return g_dir + L"\\HomeInvasions.job"; }
void keepErrand() { if (FILE* f = _wfopen(errandFile().c_str(), L"w")) fputs(g_errand.text().c_str(), f), fclose(f); }
const char* both(const char* english, const char* german) { return hi_german() ? german : english; }
std::string about(const char* before, const char* after) { const errand::Thing& t = errand::kThings[g_errand.thing]; return std::string(before) + (hi_german() ? t.german : t.english) + after; }
const Known* homeNamed(const std::string& name) { for (const Known& k : g_homes) if (name == k.home->name) return &k; return nullptr; }
Vector3 doorOf(const Known& k) { Vector3 p = where(&k); if (!k.doors.empty()) p.x = k.doors[0]->x, p.y = k.doors[0]->y, p.z = k.doors[0]->z; else p.z = k.at[2]; return p; }
void unmark() { if (g_mark) hi_unmark(g_mark); g_mark = 0; }
void dropWanted() { if (g_v && g_v->buttonFor == kWanted) takeButton(*g_v); if (exists(g_wantedProp)) remove(g_wantedProp); g_wantedProp = Object{}; g_wantedIn = nullptr; g_wantedTries = 0; }
// The way: a line on the map in the colour of the mark, and the mark at the edge of the radar too. The player's own waypoint is never touched.
bool g_led = false; uint64_t g_lineAt = 0;
bool g_leads = true;                              // not while a mission of the game leads somewhere itself, and not if it is switched off
void lead(bool on) { if (!on) hi_line(nullptr); if (g_led != on) unmark(); g_led = on; g_lineAt = 0; }
void keepLine() {                                 // every look of the mod, with a job open
    if (!g_led) return;
    if (!g_leads) { if (hi_lined()) hi_line(nullptr); return; }
    const Known* k = homeNamed(g_errand.is == errand::Stage::Carried ? g_errand.to : g_errand.home); if (!k) return lead(false);
    const Vector3 at = doorOf(*k), p = where(me()); const float far_ = std::hypot(at.x - p.x, at.y - p.y);
    static bool there = false;                    // it ends at the door, and comes back when the player goes away again. The mark stays all the time
    if (far_ < 4.f || g_vi.PlayerInterior() == k->vi) { if (!there) logf("job: at the door, the line ends"); there = true; if (hi_lined()) hi_line(nullptr); return; }
    if (there && far_ < 15.f) return;
    there = false;
    if (PED::IS_PED_IN_ANY_VEHICLE(me(), TRUE, FALSE, FALSE) && hi_games_line()) { if (hi_lined()) hi_line(nullptr), logf("job: in a car the game leads to the mark itself"); g_lineAt = 0; return; }   // one line, not two
    if (now() < g_lineAt || hi_lined()) return;
    g_lineAt = now() + 3000; static Vector3 last; static bool full = false; const bool drawn = hi_line(&at);   // also if the game dropped it, as it does when a save is loaded
    if (drawn && (last.x != at.x || last.y != at.y)) logf("job: the line is on the map"), last = at;
    if (!drawn && !full) logf("job: no room for a line now");
    full = !drawn;
}
// Which home it is, if the player did not ask for the way: a column of light from 60 m on. Where he is led to, the game has its arrow.
void keepBeam() {
    static bool on = false; static Vector3 is; static uint64_t at_ = 0;
    const Known* k = g_errand.is == errand::Stage::None || g_led ? nullptr : homeNamed(g_errand.home);
    bool want = false; Vector3 at{}; const Vector3 p = where(me());
    if (k) at = doorOf(*k), want = g_vi.PlayerInterior() != k->vi;
    const float far_ = std::hypot(at.x - p.x, at.y - p.y); want = want && g_leads && far_ < (on ? 70.f : 60.f) && far_ > (on ? 6.f : 8.f);   // who stands in it sees nothing but pink
    if (on && (!want || is.x != at.x || is.y != at.y)) hi_beam(nullptr), on = false;
    if (!want || on || GetTickCount64() < at_) return;
    at_ = GetTickCount64() + 2000; on = hi_beam(&at); is = at; static bool told = false; if (!told) told = true, logf(on ? "job: a light is at the door" : "job: the game made no light");
}
std::vector<int> g_wage; int g_bank = 0; bool g_cash = false, g_noCash = false; bool g_full = false; uint64_t g_bankAt = 0;   // what this job brings, and a payment into the bank account that was asked for
void endErrand(double next) { g_wage.clear(); g_bank = 0; g_cash = g_noCash = false; g_full = false; dropWanted(); lead(false); unmark(); g_errand = {}; g_errandNext = g_book.minutes + next; keepErrand(); }
// On the phone, where it can be read again; on the screen only if this game has no phone for it.
void write(errand::Letter which, const std::string& short_, int replies, bool again = false, int dollars = 0) {
    const std::string text = errand::letter(which, g_errand.thing, hi_german(), dollars, g_leads); const bool phone = hi_letter(text.c_str(), replies, again);
    logf("marlow%s: %s", again ? " (again)" : phone ? "" : " (no phone)", text.c_str()); if (!phone && !again) say(short_.c_str());
}
void showWay(bool phone) {                        // the way that the player asked for
    const bool carried = g_errand.is == errand::Stage::Carried; const Known* k = g_errand.is == errand::Stage::None ? nullptr : homeNamed(carried ? g_errand.to : g_errand.home);
    if (!k) { const char* none = both("You have no job right now.", "Du hast gerade keinen Auftrag."); if (phone) hi_told(none, nullptr, nullptr); return say(none); }
    const Vector3 at = doorOf(*k), p = where(me()); const float far_ = std::hypot(at.x - p.x, at.y - p.y);
    lead(false); lead(true); logf("job: the way to %.2f %.2f %.2f, %.0f m", at.x, at.y, at.z, far_);
    const errand::Way w = errand::way(carried, far_, hi_german(), g_leads); say(w.screen.c_str()); if (phone) hi_told(w.text.c_str(), w.near_.c_str(), &at);
}
void lockWanted(); bool wantsMan();               // port/person.h: whether Marlow comes to the door himself
void remindErrand() {                             // a save was loaded, or the game started, with a job still open
    if (g_errand.is == errand::Stage::None || !GetPrivateProfileIntW(L"", L"jobs", 0, L"")) return;
    g_remindAt = now() + 6000; lead(false); if (g_errand.is == errand::Stage::Carried) lead(true);   // the way to the door is shown by itself
}
void remind() {
    if (!g_remindAt || now() < g_remindAt) return;
    g_remindAt = 0; if (g_errand.is == errand::Stage::None) return;
    lockWanted();
    const bool carried = g_errand.is == errand::Stage::Carried, phone = hi_letter(nullptr, 0, true);
    if (!g_written) write(!carried ? errand::Letter::New : wantsMan() ? errand::Letter::Meet : errand::Letter::Taken, "", carried ? 1 : 2, true);
    g_written = true; say(phone ? both("Open job: see your phone, Marlow.", "Offener Auftrag: siehe Handy, Marlow.") : both("Open job: see your map.", "Offener Auftrag: siehe Karte."));
}
void loseErrand() {                               // the player died with it
    if (g_errand.is != errand::Stage::Carried) return;
    logf("job: lost"); write(errand::Letter::Lost, both("You lost what you were carrying. The job is off.", "Du hast verloren, was du dabeihattest. Der Auftrag ist geplatzt."), 0); endErrand(errand::kAgain);
}
struct Test { bool on = false; std::string home, to; bool taken = false; uint64_t shownAt = 0; } g_test;   // a run that tries the mod out: test.txt names the two homes, and the job comes at once
// A job is a break-in: its home is locked, also one that is open otherwise. These VI Interiors never locks, as the game does not let anybody break their doors.
bool canBreak(const Known& k) {
    static const char* never[] = {"int_home_ky_32_build_04", "int_home_ss_27_house_03a", "int_home_ss_27_house_03b", "int_home_tw3_06_trailer_056", "int_home_tw3_08_trailer_42", "int_home_tw4_31_04b", "int_home_tw7_08_fishhouse", "int_home_tw7_24_02"};
    for (const char* n : never) if (!strcmp(n, k.home->name)) return false;
    return true;
}
std::string g_ourLock;                            // the home that was locked for a job, and was open before
void giveBack() {                                 // once the job is another one or none: open again, but never with the player near, who would count as the one who broke it
    if (g_ourLock.empty() || (g_errand.is == errand::Stage::Wanted && g_errand.home == g_ourLock) || (g_v && g_ourLock == g_v->k->home->name)) return;
    const Known* k = homeNamed(g_ourLock); g_ourLock.clear();
    if (k && g_vi.Unlock && g_vi.Locked && g_vi.Locked(k->vi) == 1) logf("job: %s is %s", k->home->name, g_vi.Unlock(k->vi) ? "open again" : "still locked");
}
void lockWanted() {                               // when the job comes, and again when a save was loaded or the game started; never while the player is at the door, who may have broken it just now
    giveBack();
    if (g_errand.is != errand::Stage::Wanted || !g_vi.Lock || !g_vi.Locked) return;
    const Known* k = homeNamed(g_errand.home); if (!k || !canBreak(*k) || g_vi.Locked(k->vi) == 1) return;
    const Vector3 at = doorOf(*k), p = where(me()); if (std::hypot(at.x - p.x, at.y - p.y) < 80.f) return;
    const bool done = g_vi.Lock(k->vi) != 0; if (done) g_ourLock = k->home->name;
    logf("job: %s was open, %s", k->home->name, done ? "it is locked now" : "and cannot be locked");
}
void findErrand() {
    const Vector3 p = where(me()); rules::Dice d{GetTickCount64() * 0x9E3779B97F4A7C15ull ^ g_book.seed};
    // Nobody knows yet whether a road leads to the villas on that island: there is loot, but no job.
    auto island = [](const Known& k) { return !strncmp(k.home->name, "int_home_fi_", 12); };
    auto good = [&](const Known& k) { return !k.doors.empty() && !island(k) && canBreak(k) && k.home->kind != Kind::Squat && !k.facts.pickOnly && !g_book.empty(k.home->name); };
    std::vector<const Known*> homes, doors;
    if (g_test.on) {
        const Known *home = homeNamed(g_test.home), *to = homeNamed(g_test.to); g_test.on = false;
        if (!home || !to) return logf("test: no such home");
        g_test.shownAt = 1; homes = {home}; doors = {to};
    } else
    for (const Known& k : g_homes) { const Vector3 at = doorOf(k); if (good(k) && g_errand.home != k.home->name && k.places->count > 3 && errand::fitsHome(std::hypot(at.x - p.x, at.y - p.y))) homes.push_back(&k); }
    if (homes.empty()) { g_errandNext = g_book.minutes + 2; return; }
    const Known* home = homes[size_t(d.between(0, int(homes.size()) - 1))]; const Vector3 h = doorOf(*home);
    if (doors.empty()) for (const Known& k : g_homes) { const Vector3 at = doorOf(k); if (&k != home && !k.doors.empty() && !island(k) && k.home->kind != Kind::Squat && errand::fitsDoor(std::hypot(at.x - h.x, at.y - h.y))) doors.push_back(&k); }
    if (doors.empty()) { g_errandNext = g_book.minutes + 2; return; }
    lead(false); unmark(); dropWanted();
    g_errand.is = errand::Stage::Wanted; g_errand.thing = d.between(0, errand::kCount - 1); g_errand.home = home->home->name; g_errand.to = doors[size_t(d.between(0, int(doors.size()) - 1))]->home->name; g_errand.since = g_book.minutes;
    keepErrand(); logf("job: %s from %s to %s", errand::kThings[g_errand.thing].model, g_errand.home.c_str(), g_errand.to.c_str());
    if (g_test.taken) { g_test.taken = false; g_errand.is = errand::Stage::Carried; keepErrand(); lead(true); return logf("test: it is taken already"); }
    lockWanted(); g_written = true; write(errand::Letter::New, about(both("A job: somebody wants ", "Ein Auftrag: Jemand will "), both(" out of a home near you. It is marked on your map.", " aus einem Haus in deiner Nähe. Es ist auf der Karte markiert.")), 2);
}
void putWanted(Visit& v) {                        // somewhere in the home, besides what lies there anyway
    if (now() < g_wantedTryAt) return;
    g_wantedTryAt = now() + 1000;
    rules::Dice d{GetTickCount64() + uint64_t(g_wantedTries) * 7919u}; std::vector<int> free;
    for (int i = 0; i < v.k->places->count; ++i) if (kPlaces[v.k->places->first + i].kind != 2) free.push_back(v.k->places->first + i);
    for (int looks = 0; looks < 8 && !free.empty(); ++looks) {
        const size_t pick = size_t(d.between(0, int(free.size()) - 1)); Place p = kPlaces[free[pick]]; free.erase(free.begin() + ptrdiff_t(pick));
        bool taken = false; for (const Thing& t : v.things) if (!t.taken && exists(t.prop)) taken = taken || apart(where(t.prop), p.x, p.y, p.z) < .45f;
        if (v.chest.placed) taken = taken || apart(v.chest.at, p.x, p.y, p.z) < 1.2f || apart(v.chest.stand, p.x, p.y, p.z) < 1.5f;
        if (taken || !felt(p)) continue;
        Vector3 at = where(me()); at.x = p.x; at.y = p.y; at.z = p.z + .02f; Object o{};
        if (!spawnObject(modelKey(errand::kThings[g_errand.thing].model), at, &o) || !exists(o)) { logf("job: the thing was not made"); continue; }
        ENTITY::SET_ENTITY_HEADING(o, d.roll() * 6.28f); settle(o, p.z); g_wantedProp = o; g_wantedIn = v.k; g_wantedAt = at; logf("job: it lies at %.2f %.2f %.2f", at.x, at.y, at.z); return;
    }
    if (++g_wantedTries < 6) return;
    logf("job: no room for it"); say(both("What they want is not here. The job is off.", "Was gesucht wird, ist nicht hier. Der Auftrag ist geplatzt.")); endErrand(errand::kAgain);
}
void wanted() {                                   // on the way to the home, and in it
    if (g_wantedIn && (!g_v || g_v->k != g_wantedIn)) dropWanted();   // the player has left: it is there again the next time
    if (!g_v || g_errand.home != g_v->k->home->name) { if (g_book.minutes - g_errand.since > errand::kLasts) logf("job: too late"), write(errand::Letter::Late, both("The job is off: it took too long.", "Der Auftrag ist verfallen."), 0), endErrand(errand::kAgain); return; }
    Visit& v = *g_v;
    if (!v.inside || !v.stocked || now() - v.laidAt < 1500) return;
    if (!g_wantedIn) return putWanted(v);
    if (!exists(g_wantedProp)) { dropWanted(); return; }
    const float d = apart(where(me()), g_wantedAt); const bool free = !v.button || v.buttonFor == kWanted;
    if (d < 1.5f && free && !v.job.on() && !v.pad.on) { const errand::Thing& t = errand::kThings[g_errand.thing]; offer(v, kWanted, g_wantedAt, both(t.takeEnglish, t.takeGerman)); }
    else if (d > 1.9f && v.buttonFor == kWanted) takeButton(v);
    if (g_test.shownAt) {                         // a test has no hands: the button is pressed by itself after a while
        if (v.buttonFor != kWanted) g_test.shownAt = 1; else if (g_test.shownAt == 1) g_test.shownAt = now();
        else if (now() - g_test.shownAt > 20000 && !v.pressed) v.pressed = true, logf("test: pressed by itself");
    }
    if (!v.pressed || v.buttonFor != kWanted) return;
    dropWanted(); unmark(); g_errand.is = errand::Stage::Carried; lead(true); g_hot = false; keepErrand(); v.trespass = true; logf("job: taken");
    g_written = true; write(wantsMan() ? errand::Letter::Meet : errand::Letter::Taken, about(both("You have ", "Du hast "), (both(". Bring it to the door marked on your map, there is your money.", std::string(". Bring ").append(errand::kThings[g_errand.thing].him).append(" zu der Tür, die auf der Karte markiert ist, dort gibt es dein Geld.").c_str()))), 1);
}
void layPay(const Known& to) {
    const Vector3 door = doorOf(to), p = where(me()); rules::Dice d{GetTickCount64()};
    const std::vector<int>& money = g_wage;
    for (size_t i = 0; i < money.size(); ++i) {
        const errand::Spot s = errand::before(door.x, door.y, 2 * door.x - p.x, 2 * door.y - p.y, int(i), int(money.size())); Vector3 at = p; at.x = s.x; at.y = s.y; at.z = p.z - 1.f; float z = 0;
        if (under(s.x, s.y, p.z + .3f, p.z - 2.f, z, nullptr)) at.z = z;
        at.z += .05f; Object o{};
        if (spawnObject(modelKey(rules::kItem[money[i]].model), at, &o) && exists(o)) ENTITY::SET_ENTITY_HEADING(o, d.roll() * 6.28f), settle(o, at.z - .05f), g_pay.push_back({o, money[i]});
    }
    g_payAt = now(); g_paySpot = door; logf("job: done, %zu of %zu bundles at %.2f %.2f %.2f, $%d", g_pay.size(), money.size(), door.x, door.y, door.z, rules::worthOf(money));
}
void fullWallet() {                               // he keeps the thing, and nothing is lost
    g_full = true; say(both("Your wallet is full. Pay some of it in at an ATM and come back with the goods, then you get your money.", "Dein Geldbeutel ist voll. Zahl am Automaten etwas ein und komm damit wieder, dann bekommst du dein Geld."));
}
#include "person.h"
void carried() {
    const Known* to = homeNamed(g_errand.to); if (!to) return endErrand(errand::kAgain);
    if (g_bank) {                                 // wherever the player is by now: it is paid once, and then the job is done
        const int came = hi_banked(g_bank), sum = rules::worthOf(g_wage);
        if (came == 1 && g_cash) {
            logf("job: done, $%d into the wallet", sum); char text[160]; std::snprintf(text, sizeof text, both("Marlow paid you $%d.", "Marlow hat dir %d $ gegeben."), sum); say(text);
            manPaid(); return endErrand(errand::kNext);
        }
        if (came == 1) {
            logf("job: done, $%d into the bank account, the wallet is full", sum); char text[160]; std::snprintf(text, sizeof text, both("Wallet full: $%d went to your bank account.", "Geldbeutel voll: %d $ sind auf deinem Konto."), sum); say(text);
            write(errand::Letter::Banked, "", 0, false, sum); manPaid(); return endErrand(errand::kNext);
        }
        if (!came && now() - g_bankAt < 12000) return;
        if (g_cash) { logf(came ? "job: the wallet takes nothing" : "job: no answer about the wallet"); g_bank = 0; g_cash = false; g_noCash = true; return; }   // then it lies on the ground, as without him
        logf(came ? "job: the bank account takes nothing" : "job: no answer about the bank account"); g_bank = 0; fullWallet();
    }
    const Ped m = me(); const Vector3 p = where(m), door = doorOf(*to);
    const bool man = here(); const Vector3 by = man ? where(g_man.ped) : door;      // to him, if he is there
    if (std::hypot(by.x - p.x, by.y - p.y) > (man ? 2.8f : 2.4f) || std::fabs(p.z - (man ? 0.f : 1.f) - by.z) > 1.4f || g_vi.PlayerInterior() == to->vi || PED::IS_PED_IN_ANY_VEHICLE(m, TRUE, FALSE, FALSE)) { g_hot = g_full = false; return; }
    if (PLAYER::GET_PLAYER_WANTED_LEVEL(m) > 0) { if (!g_hot) g_hot = true, say(both("Nobody opens while the police are after you. Lose them first.", "Niemand macht auf, solange die Polizei hinter dir her ist. Häng sie erst ab.")); return; }
    if (man && !manReady()) return;
    if (g_full) return;                           // he was told; it goes on when he comes back
    if (g_wage.empty()) { rules::Dice d{GetTickCount64()}; const Known* from = homeNamed(g_errand.home); g_wage = errand::pay(from ? from->home->kind : Kind::Plain, d); }
    const int64_t room = hi_room(), sum = rules::worthOf(g_wage);
    if (room >= 0 && room < sum * 5 / 4) {        // the game says itself what is in a bundle, so there has to be some more room
        logf("job: $%lld to pay, the wallet has room for $%lld", (long long)sum, (long long)room);
        const int number = int(GetTickCount64() & 0x3FFFFFFF) | 1;
        if (hi_bank(number, int(sum))) { g_bank = number; g_bankAt = now(); if (man) speak(marlow::When::Banks); } else fullWallet();
        return;
    }
    if (man && !g_noCash) {
        const int number = int(GetTickCount64() & 0x3FFFFFFF) | 1;
        if (hi_cash(number, int(sum))) { g_bank = number; g_bankAt = now(); g_cash = true; speak(marlow::When::Pays); return; }
    }
    for (Pay& o : g_pay) if (exists(o.prop)) remove(o.prop);
    g_pay.clear(); layPay(*to);
    if (g_pay.empty()) return;                    // the game made none: it is tried again at the next look
    if (man) speak(marlow::When::Pays);
    write(errand::Letter::Done, about(both("You hand over ", "Du übergibst "), both(". Your money lies by the door.", ". Dein Geld liegt an der Tür.")), 0); manPaid(); endErrand(errand::kNext);
    if (!hi_letter(nullptr, 0, true)) return;     // on the phone it is easily missed that the money is on the ground
    char text[160]; int lies = 0; for (const Pay& o : g_pay) lies += rules::kItem[o.item].worth;
    std::snprintf(text, sizeof text, both("Your money lies on the ground in front of you: %zu bundles, $%d.", "Dein Geld liegt vor dir auf dem Boden: %zu Bündel, %d $."), g_pay.size(), lies); say(text);
}
// What is to be done now, in the line that the game has for its missions; on the corner of the screen if there is no VISE for it.
void keepGoal() {                                 // every look of the mod, job or not
    static errand::Goal shown = errand::Goal::None, coming = errand::Goal::None; static uint64_t since = 0; static bool near_ = false; static int thing = 0;
    const Known* k = g_errand.is == errand::Stage::None ? nullptr : homeNamed(g_errand.is == errand::Stage::Carried ? g_errand.to : g_errand.home);
    const Vector3 p = where(me()); bool money = false; for (const Pay& o : g_pay) money = money || (!o.had && apart(p, g_paySpot) < 40.f);
    if (k) { const Vector3 at = doorOf(*k); near_ = std::hypot(at.x - p.x, at.y - p.y) < (near_ ? 45.f : 30.f); thing = g_errand.thing; } else near_ = false;
    errand::Goal is = errand::next(g_errand.is, g_led, k && g_vi.PlayerInterior() == k->vi, near_, PLAYER::GET_PLAYER_WANTED_LEVEL(me()) > 0, PED::IS_PED_IN_ANY_VEHICLE(me(), TRUE, FALSE, FALSE), money);
    if (g_full || g_bank || !GetPrivateProfileIntW(L"", L"jobs", 0, L"")) is = errand::Goal::None;       // he is told something else now
    if (is == errand::Goal::Hand && here()) is = errand::Goal::Give;
    if (is != coming) coming = is, since = GetTickCount64();
    static bool sent = true; static uint64_t again = 0;    // just after the start the phone is not there yet
    if (!sent && is == shown && GetTickCount64() >= again) again = GetTickCount64() + 3000, sent = hi_goal(errand::goal(shown, thing, hi_german()).c_str());
    if (is == shown || GetTickCount64() - since < 700) return;
    shown = is; const std::string text = errand::goal(is, thing, hi_german()); if (!text.empty()) logf("goal: %s", text.c_str());
    sent = hi_goal(text.c_str()); again = GetTickCount64() + 3000; if (!sent && !text.empty()) say(text.c_str());
}
// The villas are on the map with a mark of their own, over the door that VI Interiors has there; but not while one is emptied, or has the mark of a job.
void keepVillas() {
    static std::vector<uint32_t> marks; static uint64_t at = 0;
    if (GetTickCount64() < at) return;
    at = GetTickCount64() + 3000; marks.resize(g_homes.size()); const bool on = GetPrivateProfileIntW(L"", L"villa_marks", 1, L"") != 0;
    for (size_t i = 0; i < g_homes.size(); ++i) {
        const Known& k = g_homes[i]; if (!isVilla(*k.home)) continue;
        const bool job = g_mark && g_errand.is != errand::Stage::None && (g_errand.is == errand::Stage::Carried ? g_errand.to : g_errand.home) == k.home->name, want = on && !job && !g_book.empty(k.home->name);
        if (marks[i] && !want) hi_unmark(marks[i]), marks[i] = 0;
        if (!want || (marks[i] && hi_marked(marks[i]))) continue;
        Vector3 p = where(&k); p.z = k.at[2]; marks[i] = hi_mark(&p, both("Villa: rich house", "Villa: reiche Beute"), 2);
    }
}
void notNow(const char* text) {                   // on the phone too: an answer there takes the choices away, and with a job open they come again
    say(text); const Known* k = g_errand.is == errand::Stage::None ? nullptr : homeNamed(g_errand.is == errand::Stage::Carried ? g_errand.to : g_errand.home);
    if (k) { const Vector3 at = doorOf(*k); hi_told(text, text, &at); } else hi_told(text, nullptr, nullptr);
}
void errands() {                                  // every look of the mod
    if (!g_errandRead) {
        g_errandRead = true; char text[256] = ""; if (FILE* f = _wfopen(errandFile().c_str(), L"r")) { if (!fgets(text, sizeof text, f)) text[0] = 0; fclose(f); }
        g_errand = errand::Errand::read(text); if (g_errand.is != errand::Stage::None && (!homeNamed(g_errand.home) || !homeNamed(g_errand.to))) g_errand = {};
        g_errandNext = g_book.minutes + errand::kFirst;
        char home[64] = "", to[64] = "", how[16] = "";   // a third word, "taken": it is to be handed over at once
        if (sscanf(hi_test(), "%63s %63s %15s", home, to, how) >= 2) g_test = {true, home, to, !strcmp(how, "taken")}, g_errand = {}, g_errandNext = g_book.minutes + .1, logf("test: a job from %s to %s", home, to);
    }
    if (!g_pay.empty() && (now() - g_payAt > 600000 || apart(where(me()), g_paySpot) > 120.f)) { for (Pay& o : g_pay) if (exists(o.prop)) remove(o.prop); g_pay.clear(); }   // not left behind for ever
    for (Pay& o : g_pay) if (!o.had && !exists(o.prop) && apart(where(me()), g_paySpot) < 6.f) {
        o.had = true; int had = 0; for (const Pay& all : g_pay) had += all.had;
        logf("job: money picked up, %s, %d of %zu", rules::kItem[o.item].name, had, g_pay.size());
    }
    static uint32_t payMark = 0; static uint64_t payLook = 0;
    const bool leads = !hi_mission() && GetPrivateProfileIntW(L"", L"job_line", 1, L"");
    if (leads != g_leads) { g_leads = leads; logf("job: %s", leads ? "the way is shown again" : "the way is not shown now"); hi_line(nullptr); unmark(); if (payMark) hi_unmark(payMark), payMark = 0; }
    if (GetTickCount64() >= payLook || (payMark && g_pay.empty())) {            // the mark stays at the door until the money is picked up
        payLook = GetTickCount64() + 1000; bool lies = false; for (const Pay& o : g_pay) lies = lies || !o.had;
        if (payMark && (!lies || !hi_marked(payMark))) hi_unmark(payMark), payMark = 0;
        if (lies && !payMark) payMark = hi_mark(&g_paySpot, both("Your money", "Dein Geld"), g_leads);
    }
    keepBeam(); giveBack(); keepMan();
    const bool asked = hi_asked(); const int way = hi_way();
    static bool first = true; if (first) first = false, remindErrand();
    if (!GetPrivateProfileIntW(L"", L"jobs", 0, L"")) { if (g_errand.is != errand::Stage::None) endErrand(errand::kFirst); return; }
    if (asked && g_errand.is == errand::Stage::Carried) notNow(both("You still have something to bring. It is marked on your map.", "Du musst noch etwas abliefern. Die Tür ist auf der Karte markiert."));
    else if (asked && g_v && g_v->inside) notNow(both("Not in here. Step outside first.", "Nicht hier drin. Geh erst nach draußen."));
    else if (asked) {
        const errand::Errand old = g_errand; findErrand();
        if (g_errand.is == errand::Stage::None) notNow(both("No job near you right now.", "Gerade gibt es in deiner Nähe keinen Auftrag."));
        else if (g_errand.home == old.home) notNow(both("No other job near you right now. The one you have still stands.", "Gerade gibt es in deiner Nähe keinen anderen Auftrag. Dein jetziger gilt weiter."));
    }
    else if (g_errand.is == errand::Stage::None && !hi_mission() && g_book.minutes >= g_errandNext && !(g_v && g_v->inside) && PLAYER::GET_PLAYER_WANTED_LEVEL(me()) == 0) findErrand();
    if (way) showWay(way == 2);
    if (g_errand.is == errand::Stage::None) return;
    remind(); keepLine();
    static uint64_t lookAt = 0;                   // a save that loads takes the mark away
    if (GetTickCount64() >= lookAt) {
        lookAt = GetTickCount64() + 2000; const bool is = g_errand.is == errand::Stage::Carried;
        if (!g_mark || !hi_marked(g_mark)) if (const Known* k = homeNamed(is ? g_errand.to : g_errand.home)) { Vector3 at = doorOf(*k); if (!is) at.x = k->at[0], at.y = k->at[1]; g_mark = hi_mark(&at, is ? both("Job: hand it over", "Auftrag: abgeben") : both("Break-in job", "Einbruch-Auftrag"), g_led && g_leads); }   // the home: over the door that VI Interiors has on the map
    }
    if (g_errand.is == errand::Stage::Wanted) wanted(); else carried();
}

// ---- The glint: port/glint.h has the rules.
std::vector<glint::Light> g_lights; uint64_t g_lightsAt = 0;
void seeLoot() {                                  // every look of the mod: what there is to light up
    g_lights.clear(); g_lightsAt = GetTickCount64();
    const bool all = GetPrivateProfileIntW(L"", L"glint", 0, L"") != 0;   // what a job is about is always lit
    const Vector3 p = where(me()); unsigned n = 0;
    auto see = [&](const Object& prop, int item) {
        ++n; if (!exists(prop)) return;
        const Vector3 at = where(prop);
        if (glint::reaches(std::hypot(at.x - p.x, at.y - p.y), at.z - p.z)) g_lights.push_back({at.x, at.y, at.z, item, n});
    };
    if (g_v && g_v->inside) { if (all) for (const Thing& t : g_v->things) see(t.taken ? Object{} : t.prop, t.item); if (g_wantedIn == g_v->k) see(g_wantedProp, glint::kJob); }
    for (const Pay& o : g_pay) see(o.prop, glint::kJob);
    static uint64_t told = 0;                     // once for every home: for the log
    if (!g_lights.empty() && g_v && g_v->inside && told != g_v->began) told = g_v->began, logf("glint: light on %zu things in %s", g_lights.size(), g_v->k->home->name);
}
void drawFrame() {                                // every frame: a light lasts for one
    if (g_lights.empty()) return;
    const uint64_t t = GetTickCount64(); const int how = int(GetPrivateProfileIntW(L"", L"glint", 0, L""));
    if (t - g_lightsAt > glint::kFresh) return g_lights.clear();
    const Ped m = me(); if (!exists(m)) return;
    const Vector3 p = where(m);
    for (const glint::Light& l : g_lights) {
        const float power = glint::power(t, l.n, std::hypot(l.x - p.x, l.y - p.y), l.item == glint::kJob ? 2 : how); if (power <= 0) continue;
        const glint::Colour c = glint::colour(l.item); Vector3 at = p; at.x = l.x; at.y = l.y; at.z = l.z + .14f;
        GRAPHICS::DRAW_LIGHT_WITH_RANGE(at, c.r, c.g, c.b, glint::kReach, power);
    }
}
