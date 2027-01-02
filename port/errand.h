// Jobs: somebody wants a certain thing out of a certain home, and pays for it at another door. The setting "jobs" is this port's.
// Here is what does not need the game; port/extras.h does the rest.
#pragma once
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>
#include "rules.h"

namespace errand {
struct Thing { const char *model, *english, *german, *takeEnglish, *takeGerman, *it, *him; };   // it, him: German, as the thing is a he, a she or an it
inline const Thing kThings[] = {
    {"prop_am_laptop_01a", "a laptop", "einen Laptop", "TAKE LAPTOP", "LAPTOP NEHMEN", "Er", "ihn"},
    {"prop_am_camera_video_01a", "a video camera", "eine Videokamera", "TAKE VIDEO CAMERA", "VIDEOKAMERA NEHMEN", "Sie", "sie"},
    {"prop_am_camera_analog_01a", "an old camera", "eine alte Kamera", "TAKE CAMERA", "KAMERA NEHMEN", "Sie", "sie"},
    {"prop_am_camera_digital_01a", "a camera", "eine Kamera", "TAKE CAMERA", "KAMERA NEHMEN", "Sie", "sie"},
    {"prop_am_notebook_01a", "a notebook", "ein Notizbuch", "TAKE NOTEBOOK", "NOTIZBUCH NEHMEN", "Es", "es"},
};
constexpr int kCount = int(sizeof kThings / sizeof *kThings);
enum class Stage { None, Wanted, Carried };
constexpr double kFirst = 4, kNext = 12, kAgain = 5, kLasts = 45;     // minutes of play: until the first, after one is done, after one came to nothing, and how long one stands

struct Errand {
    Stage is = Stage::None; int thing = 0; std::string home, to; double since = 0;
    std::string text() const { char out[256]; std::snprintf(out, sizeof out, "%d %d %s %s %.1f\n", int(is), thing, home.empty() ? "-" : home.c_str(), to.empty() ? "-" : to.c_str(), since); return out; }
    static Errand read(const char* text) {
        Errand e; int is = 0; char home[64] = "", to[64] = "";
        if (std::sscanf(text, "%d %d %63s %63s %lf", &is, &e.thing, home, to, &e.since) != 5 || is < 1 || is > 2 || e.thing < 0 || e.thing >= kCount) return {};
        e.is = Stage(is); e.home = home; e.to = to; return e;
    }
};
// What Marlow writes on the phone. At most 240 bytes: the phone cuts off the rest.
enum class Letter { New, Taken, Meet, Done, Banked, Late, Lost };
inline std::string letter(Letter which, int thing, bool german, int dollars = 0, bool line = true) {   // line: whether there is one on the map
    const Thing& t = kThings[thing]; const std::string it = t.it, him = t.him;
    switch (which) {
    case Letter::New: return german ? "Jemand will " + std::string(t.german) + ". " + it + " liegt in einem Haus in deiner Nähe, auf der Karte \"Einbruch-Auftrag\". Die Tür ist zu, da musst du einbrechen. Hol " + him + " und bring " + him + " mir."
                                    : "Somebody wants " + std::string(t.english) + ". It is in a home near you, \"Break-in job\" on the map. The door is locked, so you have to break in. Get it and bring it to me.";
    case Letter::Taken: if (!line) return german ? "Gut. Bring " + him + " zu der Tür, die auf deiner Karte als \"Auftrag: abgeben\" markiert ist. Steig dort aus, und keine Polizei. Dann liegt dein Geld dort am Boden." : "Good. Bring it to the door that your map calls \"Job: hand it over\". Get out there, and no police. Then your money lies there on the ground.";
        return german ? "Gut. Folge der pinken Linie und bring " + him + " zu der Tür an ihrem Ende. Steig dort aus, und keine Polizei. Dann liegt dein Geld dort vor der Tür am Boden, heb es auf." : "Good. Follow the pink line and bring it to the door at its end. Get out there, and no police. Then your money lies on the ground at that door, pick it up.";
    case Letter::Meet: if (!line) return german ? "Gut. Bring " + him + " zu der Tür, die auf deiner Karte als \"Auftrag: abgeben\" markiert ist, ich warte dort. Keine Polizei. Bin ich nicht da, liegt dein Geld an der Tür." : "Good. Bring it to the door that your map calls \"Job: hand it over\", I'll wait there. No police. If I'm not there, your money lies at the door.";
        return german ? "Gut. Folge der pinken Linie und bring " + him + " zu der Tür an ihrem Ende, ich warte dort. Steig aus, und keine Polizei. Bin ich nicht da, liegt dein Geld an der Tür." : "Good. Follow the pink line and bring it to the door at its end, I'll wait there. Get out of the car, and no police. If I'm not there, your money lies at the door.";
    case Letter::Done: return german ? "Hab " + him + ". Dein Geld liegt an der Tür. Ich melde mich wieder." : "Got it. Your money lies by the door. I'll be in touch.";
    case Letter::Banked: return german ? "Hab " + him + ". Dein Geldbeutel ist voll, deshalb habe ich dir " + std::to_string(dollars) + " $ aufs Konto geschickt. Ich melde mich wieder." : "Got it. Your wallet is full, so I sent $" + std::to_string(dollars) + " to your account. I'll be in touch.";
    case Letter::Late: return german ? "Hat sich erledigt, die Sache war zu alt. Ich melde mich, wenn es was Neues gibt." : "Forget it, that took too long. I'll write when there is something new.";
    case Letter::Lost: return german ? "Du hast " + him + " verloren? Dann gibt es auch kein Geld. Nächstes Mal." : "You lost it? Then there is no money either. Next time.";
    }
    return {};
}
// What the player hears who asked for the way: on the phone, and in short on the screen. The script on the phone puts the street's name in, if there is one.
struct Way { std::string text, near_, screen; };
inline Way way(bool carried, float metres, bool german, bool line = true) {
    char far_[32]; const int tens = int(metres / 10.f + .5f) * 10;
    if (tens >= 1000) std::snprintf(far_, sizeof far_, german ? "%d,%d km" : "%d.%d km", (tens + 50) / 1000, (tens + 50) % 1000 / 100); else std::snprintf(far_, sizeof far_, "%d m", tens < 50 ? 50 : tens);
    const std::string about = german ? std::string(tens < 50 ? "keine " : "etwa ") + far_ : std::string(tens < 50 ? "less than " : "about ") + far_;
    const std::string start = german ? std::string("Ist markiert. ") + (carried ? "Die Tür" : "Das Haus") + " ist " + about + " weg" : std::string("It's marked. The ") + (carried ? "door" : "home") + " is " + about + " away";
    if (!line) {                                  // in a mission of the game, or if it is switched off
        const std::string map = german ? std::string(". Auf der Karte heißt es \"") + (carried ? "Auftrag: abgeben" : "Einbruch-Auftrag") + "\"." : std::string(". Your map calls it \"") + (carried ? "Job: hand it over" : "Break-in job") + "\".";
        return {start + map, start + (german ? ", Nähe {street}" : ", near {street}") + map, (german ? "Weg: " : "The way: ") + about + map};
    }
    const std::string end = german ? ". Folge der pinken Linie auf der Karte bis zur pinken Tür." : ". Follow the pink line on the map to the pink door.";
    return {start + end, start + (german ? ", Nähe {street}" : ", near {street}") + end,
            german ? "Weg markiert, " + about + ". Folge der pinken Linie auf der Karte bis zur pinken Tür." : "Way marked, " + about + ". Follow the pink line on the map to the pink door."};
}
// What is to be done now, as the game's missions say it: shown when it changes.
enum class Goal { None, Go, Break, Find, Bring, Lose, Hand, Give, GetOut, Money };
inline const char* const kTheGerman[] = {"den Laptop", "die Videokamera", "die alte Kamera", "die Kamera", "das Notizbuch"};
inline const char* const kTheEnglish[] = {"the laptop", "the video camera", "the old camera", "the camera", "the notebook"};
static_assert(sizeof kTheGerman / sizeof *kTheGerman == size_t(kCount) && sizeof kTheEnglish / sizeof *kTheEnglish == size_t(kCount));
inline std::string goal(Goal g, int thing, bool german) {
    const std::string the = (german ? kTheGerman : kTheEnglish)[thing];
    switch (g) {
    case Goal::None: return "";
    case Goal::Go: return german ? "Fahr zum markierten Haus." : "Go to the marked home.";
    case Goal::Break: return german ? "Brich in das Haus ein." : "Break into the home.";
    case Goal::Find: return german ? "Finde " + the + "." : "Find " + the + ".";
    case Goal::Bring: return german ? "Bring " + the + " zur markierten Tür." : "Bring " + the + " to the marked door.";
    case Goal::Lose: return german ? "Häng zuerst die Polizei ab." : "Lose the cops first.";
    case Goal::Hand: return german ? "Gib " + the + " an der Tür ab." : "Hand over " + the + " at the door.";
    case Goal::Give: return german ? "Gib Marlow " + the + "." : "Give Marlow " + the + ".";
    case Goal::GetOut: return german ? "Steig aus und gib " + the + " an der Tür ab." : "Get out and hand over " + the + " at the door.";
    case Goal::Money: return german ? "Heb dein Geld auf." : "Pick up your money.";
    }
    return "";
}
// near: within sight of the door, a little further once it was near, so that it does not go to and fro.
inline Goal next(Stage is, bool led, bool inside, bool near, bool police, bool driving, bool money) {
    if (is == Stage::None) return money ? Goal::Money : Goal::None;
    if (is == Stage::Wanted) return inside ? Goal::Find : near ? Goal::Break : led ? Goal::Go : Goal::None;   // who has not asked for the way has only the message yet
    return police ? Goal::Lose : !near ? Goal::Bring : driving ? Goal::GetOut : Goal::Hand;
}
inline int worth(Kind k) { return k == Kind::Rich ? 1100 : k == Kind::Shady ? 800 : k == Kind::Remote ? 450 : 500; }
// The money, as the game's own bundles.
inline std::vector<int> pay(Kind k, rules::Dice& d) {
    static const int bundles[] = {rules::FatClip, rules::FatEnvelope, rules::FatRoll, rules::CashPile};
    const int wanted = int(float(worth(k)) * (.85f + .3f * d.roll()));
    std::vector<int> out;
    for (int sum = 0; sum < wanted && out.size() < 8;) { const int item = bundles[d.between(0, 3)]; out.push_back(item); sum += rules::kItem[item].worth; }
    return out;
}
// How good a home is for it, by how far it is: 0 is not at all.
inline bool fitsHome(float metres) { return metres > 250.f && metres < 2500.f; }
inline bool fitsDoor(float metres) { return metres > 200.f && metres < 1600.f; }
struct Spot { float x, y; };
// Where the money lies: two by two before the door, away from a point behind it. The player stands on the other side, so it can be reached. Far enough
// from each other that the game offers every bundle.
inline Spot before(float doorX, float doorY, float inX, float inY, int n, int of) {
    float x = doorX - inX, y = doorY - inY; const float far_ = std::hypot(x, y);
    if (far_ < .01f) x = 0, y = -1; else x /= far_, y /= far_;
    const float side = of == 1 ? 0.f : n % 2 ? .22f : -.22f, ahead = .6f + .42f * float(n / 2);
    return {doorX + x * ahead - y * side, doorY + y * ahead + x * side};
}
}  // namespace errand
