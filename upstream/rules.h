// The rules of Home Invasions, without the game: what is in a home, who lives there, what they notice, when police come.
// tests/sim.cpp plays them by the thousand. What things are worth was read from the game.
#pragma once
#include <string>
#include <cmath>
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <vector>
#include "homes.h"
#include "squats.h"
#include "dogs.h"

namespace rules {

// The same home always has the same people, alarm and most it can hold; what lies in it is new every time.
struct Dice {
    uint64_t s;
    uint32_t next() { s += 0x9E3779B97F4A7C15ull; uint64_t z = s; z = (z ^ z >> 30) * 0xBF58476D1CE4E5B9ull; z = (z ^ z >> 27) * 0x94D049BB133111EBull; return uint32_t((z ^ z >> 31) >> 32); }
    float roll() { return float(next()) / 4294967296.f; }          // 0 up to 1
    bool chance(float p) { return roll() < p; }
    int between(int low, int high) { return low + int(roll() * float(high - low + 1)); }
};
inline uint64_t hashOf(const char* name) { uint64_t h = 1469598103934665603ull; for (; *name; ++name) h = (h ^ uint8_t(*name)) * 1099511628211ull; return h; }

// ---- Loot: things of the game itself that lie in the home. The player picks them up with the game's own action, and the game puts them in the
// bag it gives for that. worth: what the game's own counter said on 2026-12-26 (LMB); for cash the middle of what was seen.
// guess: not measured yet.
struct Item { const char* name; const char* model; int worth; bool guess; };
enum : int { CashClip, CashEnvelope, CashRoll, Jewels, Weed, Shrooms, Pills, Crystal, Ecstasy, Coke, LooseCash, Bills, CashPile, FatClip, FatEnvelope, FatRoll, Acid, Lean, Steroids, Vape, kItems };
inline const Item kItem[kItems] = {
    {"cash clip", "prop_am_com_cash_clip_pocket_01a", 44, false}, {"cash envelope", "prop_am_com_cash_envelope_pocket_01a", 71, false},
    {"cash roll", "prop_am_com_cash_roll_pocket_01a", 88, false}, {"jewelry", "prop_am_com_gems_bagged_01a", 300, false},
    {"weed", "prop_am_com_drugs_weed_bagged_01a", 150, false}, {"shrooms", "prop_am_com_drugs_mushrooms_bagged_01a", 150, false},
    {"pills", "prop_am_com_drugs_pharma_bagged_01a", 260, false}, {"crystal", "prop_am_com_drugs_meth_bagged_01a", 280, false},
    {"ecstasy", "prop_am_com_drugs_ecstacy_bagged_01a", 330, false}, {"cocaine", "prop_am_com_drugs_coke_bagged_01a", 400, false},
    {"loose cash", "prop_am_com_cash_pile_pocket_01b", 35, false}, {"bills", "prop_am_com_cash_pile_pocket_01d", 101, false},
    {"pile of cash", "prop_am_com_cash_pile_used_02a", 135, false}, {"fat cash clip", "prop_am_com_cash_clip_pocket_01b", 196, false},
    {"fat envelope", "prop_am_com_cash_envelope_pocket_01b", 185, false}, {"fat cash roll", "prop_am_com_cash_roll_pocket_01b", 168, false},
    {"acid", "prop_am_com_drugs_acid_bagged_01a", 190, false}, {"lean", "prop_am_com_drugs_lean_bagged_01a", 50, false},
    {"steroids", "prop_am_com_drugs_steroids_bagged_01a", 230, false}, {"vapes", "prop_am_com_drugs_vape_bagged_01a", 80, false}};
struct Odds { int item; int weight; };
struct KindRules {
    int low, high;            // how many things lie in a home
    int most;                 // what they are worth together at most
    float alarm, armed;       // how often there is an alarm, and how often a resident has a gun
    float pickOnly;           // how often the door can't be broken open: the snap gun only
    std::vector<Odds> odds;
};
inline const KindRules& of(Kind k) {
    static const KindRules t[] = {
        /* Plain  */ {2, 4, 550, .14f, .06f, .00f, {{LooseCash, 15}, {CashClip, 17}, {CashEnvelope, 15}, {Bills, 14}, {CashRoll, 10}, {FatClip, 5}, {FatEnvelope, 6}, {Jewels, 12}, {Vape, 2}, {Weed, 2}, {Pills, 2}}},
        /* Rich   */ {4, 7, 1700, .85f, .08f, 1.00f, {{CashEnvelope, 8}, {Bills, 10}, {FatClip, 11}, {FatEnvelope, 14}, {FatRoll, 9}, {Jewels, 42}, {Coke, 4}, {Pills, 2}}},
        /* Shady  */ {3, 6, 1300, .45f, .20f, .35f, {{CashClip, 8}, {Bills, 10}, {CashRoll, 10}, {FatRoll, 12}, {CashPile, 14}, {Pills, 8}, {Ecstasy, 6}, {Coke, 6}, {Weed, 10}, {Acid, 6}, {Lean, 6}, {Vape, 4}}},
        /* Remote */ {2, 4, 480, .05f, .28f, .00f, {{LooseCash, 20}, {CashClip, 18}, {CashEnvelope, 12}, {Bills, 9}, {Weed, 14}, {Shrooms, 8}, {Crystal, 5}, {Lean, 5}, {Steroids, 4}, {Vape, 3}, {Jewels, 2}}},
        /* Squat  */ {2, 4, 650, .00f, .15f, .00f, {{Crystal, 20}, {Weed, 16}, {Pills, 14}, {Lean, 12}, {Acid, 6}, {LooseCash, 24}, {CashClip, 8}}},
    };
    return t[int(k)];
}
constexpr float kMixed = .05f;   // now and then something of another kind of home
// What lies in a home this time.
inline std::vector<int> stock(Kind k, Dice& d) {
    const KindRules& home = of(k);
    std::vector<int> out;
    int worth = 0;
    for (int n = d.between(home.low, home.high); n > 0; --n) {
        const KindRules& from = d.chance(kMixed) && k != Kind::Squat ? of(Kind(d.between(0, 3))) : home;
        int all = 0;
        for (const Odds& o : from.odds) all += o.weight;
        int item = LooseCash;
        for (int tries = 0; tries < 3; ++tries) {                           // not twice the same, if it can be helped: jewels may
            int at = d.between(1, all);
            for (const Odds& o : from.odds) if ((at -= o.weight) <= 0) { item = o.item; break; }
            if (item == Jewels || std::find(out.begin(), out.end(), item) == out.end()) break;
        }
        if (worth + kItem[item].worth > home.most) item = LooseCash;
        if (worth + kItem[item].worth > home.most) break;
        worth += kItem[item].worth;
        out.push_back(item);
    }
    return out;
}
inline int worthOf(const std::vector<int>& things) { int w = 0; for (int i : things) w += kItem[i].worth; return w; }

// ---- What a home is, always the same.
struct Facts { bool alarm, pickOnly, silent; };                             // silent: the alarm makes no noise and only warns the police
inline Facts facts(const Home& h) { Dice d{hashOf(h.name)}; const KindRules& r = of(h.kind); Facts f; f.alarm = d.chance(r.alarm); f.pickOnly = d.chance(r.pickOnly);
    f.silent = f.alarm && d.chance(h.kind == Kind::Rich ? .35f : h.kind == Kind::Shady ? .15f : .10f); return f; }

// ---- Safes and strongboxes. Which home has one never changes. A strongbox is all of the game: it opens it, and it puts the cash in. A safe that stands loose it leaves alone: that one is ours.
enum class Chest { None, Box, Safe };
inline Chest chestOf(const Home& h) {
    static const float safe[] = {0, .45f, .35f, 0, 0}, box[] = {.12f, .2f, .2f, .15f, 0}; Dice d{hashOf(h.name) ^ 0xD1B54A32D192ED03ull}; const float r = d.roll(); const int k = int(h.kind);
    return r < safe[k] ? Chest::Safe : r < safe[k] + box[k] ? Chest::Box : Chest::None;
}
inline std::vector<int> inSafe(Kind k, Dice& d) {
    static const int safe[] = {FatClip, FatRoll, FatEnvelope, CashPile, Jewels, Jewels}; std::vector<int> t;
    for (int i = 0; i < 3; ++i) t.push_back(k == Kind::Shady && d.chance(.25f) ? int(Coke) : safe[d.between(0, 5)]);
    return t;
}
inline float opens(bool key) { return key ? 1.5f : 10.f; }                   // seconds; a safe without its key is slow, and it can be heard
inline int keyNext(int at, int right, int down) {                           // on a keypad: 1 2 3, 4 5 6, 7 8 9 and the 0 under the 8
    if (at == 0) return down < 0 ? 8 : 0;
    const int x = (at - 1) % 3, y = (at - 1) / 3, x2 = x + right, y2 = y + down;
    if (y2 == 3) return 0;
    return x2 < 0 || x2 > 2 || y2 < 0 ? at : y2 * 3 + x2 + 1;
}
constexpr float kGivesKey = 2.5f;                                           // held at gunpoint this long, a resident gives the key

// ---- Dogs: where there is a bed or a bowl for one, and a guard dog in some other homes. Always the same dog, with a character of its own.
enum class Temper { Guards, Barks, Shy, Kind };                             // attacks who comes in; makes a noise and wakes everybody; runs from you; does not mind you
struct Dog { const char* model; const char* breed; Temper is; };
inline const Dog kDogs[] = {
    {"crm_dog_rottweiler_m_00", "Rottweiler", Temper::Guards}, {"crm_dog_pinscherdoberman_m_00", "Doberman", Temper::Guards},
    {"crm_dog_shepherdgerman_m_00", "Shepherd", Temper::Guards}, {"crm_dog_terrierbullpitamerican_m_00", "pit bull", Temper::Guards},
    {"crm_dog_chihuahua_m_00", "Chihuahua", Temper::Barks}, {"crm_dog_terrieryorkshire_f_00", "Yorkshire terrier", Temper::Barks},
    {"crm_dog_dachshund_m_00", "dachshund", Temper::Barks}, {"crm_dog_boxer_m_00", "boxer", Temper::Barks}, {"crm_dog_foxhoundamerican_m_00", "foxhound", Temper::Barks},
    {"crm_dog_collieborder_f_00", "collie", Temper::Shy}, {"crm_dog_maltese_f_00", "Maltese", Temper::Shy},
    {"crm_dog_retrieverlabrador_m_00", "Labrador", Temper::Kind}, {"crm_dog_bulldogfrench_m_00", "French bulldog", Temper::Kind}, {"crm_dog_poodlestandard_f_00", "poodle", Temper::Kind}};
inline const DogPlace* dogPlace(const Home& h) { for (const DogPlace& p : kDogPlaces) if (!std::strcmp(p.name, h.name)) return &p; return nullptr; }
inline const Dog* dogOf(const Home& h) {                                    // null: no dog
    Dice d{hashOf(h.name) ^ 0x5851F42D4C957F2Dull}; const bool guarded = d.chance(h.kind == Kind::Shady ? .25f : h.kind == Kind::Rich ? .20f : h.kind == Kind::Remote ? .10f : 0.f);
    if (!guarded && !dogPlace(h)) return nullptr;
    const float a = d.roll(), guards = guarded ? 1.f : h.kind == Kind::Shady ? .60f : h.kind == Kind::Remote ? .40f : .20f, rest = (1.f - guards) / 3.f;
    const Temper t = a < guards ? Temper::Guards : a < guards + rest * 1.4f ? Temper::Barks : a < guards + rest * 2.1f ? Temper::Shy : Temper::Kind;
    int n = 0; for (const Dog& g : kDogs) n += g.is == t;
    int at = d.between(0, n - 1); for (const Dog& g : kDogs) if (g.is == t && !at--) return &g;
    return nullptr;
}

struct DogSpot { bool there = false; float x = 0, y = 0, z = 0; };
inline DogSpot dogSpot(const Home& h, bool newest = false) { if (newest) for (const DogPlace& p : kDogPlaces) if (std::string(h.name) + "/17" == p.name) return {true, p.x, p.y, p.z};
    if (const DogPlace* p = dogPlace(h)) return {true, p->x, p->y, p->z}; return {}; }
constexpr uint32_t joaat(const char* s) { uint32_t h = 0; for (; *s; ++s) { h += uint8_t(*s); h += h << 10; h ^= h >> 6; } h += h << 3; h ^= h >> 11; return h + (h << 15); }
constexpr uint32_t kAnimal = joaat("weapon_animal");

// ---- When nobody is home: every home its own rhythm, the same for everybody, so that watching a home pays. day counts on from any start.
struct Rhythm { bool work; int leaves, back, freeDay; int outOn; int outFrom, outTo; int tripEvery, tripAt, tripDays; };
inline Rhythm rhythmOf(const Home& h) {
    Dice d{hashOf(h.name) ^ 0xA24BAED4963EE407ull}; Rhythm r{};
    r.work = d.chance(h.kind == Kind::Plain ? .55f : h.kind == Kind::Rich ? .60f : .25f);   // everybody out by day: work, school
    r.leaves = d.between(7, 9); r.back = d.between(15, 18); r.freeDay = d.between(0, 6);        // two days a week they stay in
    r.outOn = d.between(0, 6); r.outFrom = d.between(18, 20); r.outTo = d.between(22, 23);      // one evening a week out
    r.tripEvery = d.between(12, 24); r.tripAt = d.between(0, r.tripEvery - 1); r.tripDays = d.chance(h.kind == Kind::Rich ? .6f : .2f) ? d.between(2, 3) : 0;
    if (h.kind == Kind::Squat) r.work = false, r.outOn = -1, r.tripDays = 0;                    // no work to go to, and somebody always watches the place
    return r;
}
inline bool nobodyIn(const Rhythm& r, int day, int hour) {
    const int week = day % 7;
    if ((day + r.tripAt) % r.tripEvery < r.tripDays) return true;                            // away for a few days
    if (r.work && week != r.freeDay && week != (r.freeDay + 1) % 7 && hour >= r.leaves && hour < r.back) return true;
    return week == r.outOn && hour >= r.outFrom && hour < r.outTo;
}

// ---- Residents. Every home has a mood of its own and everybody in it a character, always the same: so that no two homes go the same way.
enum class Character { Flees, Hides, GivesUp, Fights, Armed, Blusters };   // Blusters: shouts at the burglar first, and then comes at them or backs down
enum class Mood { Timid, Runners, Watchful, Defenders, Hotheads, Mixed };
struct Person { Character is; bool calls; float nerve; };                   // nerve, 0 to 1: how much it takes before they give in
inline Mood moodOf(const Home& h) {
    if (h.kind == Kind::Squat) return Mood::Hotheads;                       // and not in the list of homes
    static constexpr float kOf[4][6] = {                                    // plain, rich, shady, remote; out of 100
        {22, 18, 22, 16, 8, 14}, {20, 20, 28, 14, 4, 14}, {8, 14, 3, 22, 38, 15}, {12, 10, 12, 28, 24, 14}};
    // By the place in the list, which goes by area: steps of the golden ratio, so that homes next to each other differ.
    const double step = (double(&h - kHomes) + .5) * .6180339887; float at = float(step - std::floor(step)) * 100.f;
    for (int m = 0; m < 6; ++m) if ((at -= kOf[int(h.kind)][m]) <= 0) return Mood(m);
    return Mood::Mixed;
}
inline Person personOf(const Home& h, int person) {
    using C = Character;
    const Mood mood = moodOf(h); const bool alarm = facts(h).alarm;
    Dice home{hashOf(h.name) ^ 0x8CB92BA72F3D8DD7ull}, d{hashOf(h.name) ^ (uint64_t(person + 1) * 0xD6E8FEB86659FD93ull)};
    const int first = home.between(0, 1), caller = home.between(0, 1);      // who stands up for the others, and who would pick up the phone
    const float often = mood == Mood::Watchful ? 1.f : mood == Mood::Defenders ? .40f : mood == Mood::Mixed ? .35f : mood == Mood::Runners ? .25f : 0.f;
    const bool someone = home.chance(often) && !alarm;                      // the alarm does the calling: then they only want to get away
    Person p{C::Hides, false, d.roll()};
    if (h.kind == Kind::Squat) {                                            // junkies: they come at you, a gun hardly stops them, and nobody there calls the police
        p.nerve = .6f + .4f * p.nerve; p.is = d.chance(of(h.kind).armed) ? C::Armed : d.chance(.65f) ? C::Fights : C::Blusters; return p;
    }
    const float spread = home.roll() + float(person) * .3820f, a = spread - std::floor(spread); const bool armed = d.chance(std::min(.85f, of(h.kind).armed * 2.2f));
    const C fighter = armed ? C::Armed : a < .55f ? C::Fights : C::Blusters;
    switch (mood) {
    case Mood::Timid:     p.is = a < .55f ? C::GivesUp : C::Hides; break;
    case Mood::Runners:   p.is = a < .75f ? C::Flees : C::Hides; break;
    case Mood::Watchful:  p.is = a < .50f ? C::Hides : a < .75f ? C::GivesUp : C::Flees; break;
    case Mood::Defenders: p.is = person == first ? fighter : a < .40f ? C::Hides : a < .70f ? C::GivesUp : C::Flees; break;
    case Mood::Hotheads:  p.is = person == first || d.chance(.65f) ? fighter : C::Flees; break;
    case Mood::Mixed:     p.is = a < .26f ? C::Flees : a < .50f ? C::Hides : a < .70f ? C::GivesUp : armed ? C::Armed : a < .87f ? C::Fights : C::Blusters; break;
    }
    if (alarm && (p.is == C::Hides || p.is == C::GivesUp) && d.chance(.7f)) p.is = C::Flees;
    if (someone && person == caller && p.is != C::Fights && p.is != C::Armed && p.is != C::Blusters) { p.calls = true; if (p.is == C::GivesUp) p.is = C::Hides; }
    return p;
}
constexpr float kOnTheSpot = .45f;            // how often a caller the burglar does not see picks up the phone right there, and does not run first
constexpr float kBrave = .55f;                // from this nerve on somebody who fights does not stop for a gun
enum class Found { Stays, Bolts, LashesOut };
constexpr Found found(float nerve) { return nerve < .60f ? Found::Stays : nerve < .82f ? Found::Bolts : Found::LashesOut; }   // somebody in hiding, when the burglar stands before them

// What somebody has noticed: 0 nothing, from kUneasy on they go and look, at 1 they know.
constexpr float kUneasy = .35f;
struct Senses { bool sees, hears, asleep, close; };
inline float notice(float now, const Senses& s, float seconds) {
    float up = 0;
    if (s.sees && !s.asleep) up += s.close ? 2.5f : 1.0f;       // known in 0.4 s near by, in a second across the room
    if (s.hears) up += s.asleep ? .25f : .6f;
    return std::clamp(now + (up > 0 ? up : -.08f) * seconds, 0.f, 1.f);
}
enum class Noise { DoorBroken, Shot, AlarmLoud, Bark };
inline float wake(Noise n, float metres) {                      // how much of a loud noise reaches somebody, asleep or not
    const float reach = n == Noise::DoorBroken ? 30.f : n == Noise::Shot ? 60.f : n == Noise::Bark ? 16.f : 45.f;
    return metres >= reach ? 0.f : std::min(1.f, 1.3f * (1.f - metres / reach));
}

// A loud noise somebody took notice of: they go and look, and find the burglar out by themselves. Seconds until then; 0: they did not take notice.
inline float findsOut(Noise n, float metres, bool asleep, float roll) {
    const float w = wake(n, metres);
    if (w < kUneasy) return 0.f;
    if (n != Noise::Bark) return (asleep ? 1.5f + 1.5f * roll : .1f) + .04f * metres;      // a door that is kicked in, a shot, the siren: at once, or as soon as they are out of bed
    return (asleep ? 9.f : 3.f) + 7.f * roll + 6.f * (1.f - w);
}

// ---- An open home by day: a stranger may come in, but not stay. Seconds in which somebody there sees them.
constexpr float kAsks = 1.5f, kStranger = 9.f;   // they say something about it; then it is a burglar
inline float strangerFor(Kind k) { return k == Kind::Squat ? 3.5f : kStranger; }   // in a squat they have no patience

// ---- The call and the alarm.
constexpr float kDial = 20.f;                 // seconds with the phone before the police know; a threat or a blow stops it
constexpr float kPoliceAfterCall = 25.f;      // and before they are sent
struct Alarm {
    bool there = false, on = false, called = false, silent = false;       // silent: no noise, only the call
    float t = 0;
    static constexpr float kSilent = 12.f, kCalls = 40.f;   // the box beeps; then it is loud; then the police know
    static constexpr float kCut = 2.f, kCutLoud = 3.5f;      // seconds at the box to switch it off
    bool loud() const { return on && !silent && t >= kSilent; }
    float cut() const { return loud() ? kCutLoud : kCut; }
    void opened() { if (there) on = true; }
    bool tick(float seconds) {                // true once: the police know
        if (!on || called) return false;
        t += seconds;
        return called = t >= kCalls;
    }
};
}  // namespace rules
