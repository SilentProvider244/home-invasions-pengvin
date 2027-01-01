// Jobs: somebody wants a certain thing out of a certain home, and pays for it at another door. The setting "jobs" is this port's.
// Here is what does not need the game; port/extras.h does the rest.
#pragma once
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>
#include "rules.h"

namespace errand {
struct Thing { const char *model, *english, *german, *takeEnglish, *takeGerman; };
inline const Thing kThings[] = {
    {"prop_am_laptop_01a", "a laptop", "einen Laptop", "TAKE LAPTOP", "LAPTOP NEHMEN"},
    {"prop_am_camera_video_01a", "a video camera", "eine Videokamera", "TAKE VIDEO CAMERA", "VIDEOKAMERA NEHMEN"},
    {"prop_am_camera_analog_01a", "an old camera", "eine alte Kamera", "TAKE CAMERA", "KAMERA NEHMEN"},
    {"prop_am_camera_digital_01a", "a camera", "eine Kamera", "TAKE CAMERA", "KAMERA NEHMEN"},
    {"prop_am_notebook_01a", "a notebook", "ein Notizbuch", "TAKE NOTEBOOK", "NOTIZBUCH NEHMEN"},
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
// Where the money lies: in a row before the door, away from a point behind it. The player stands on the other side, so it can be reached.
inline Spot before(float doorX, float doorY, float inX, float inY, int n, int of) {
    float x = doorX - inX, y = doorY - inY; const float far_ = std::hypot(x, y);
    if (far_ < .01f) x = 0, y = -1; else x /= far_, y /= far_;
    const float side = (float(n) - float(of - 1) * .5f) * .2f;
    return {doorX + x * .75f - y * side, doorY + y * .75f + x * side};
}
}  // namespace errand
