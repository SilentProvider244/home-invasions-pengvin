// A small light on what lies in a home, so that it is not overlooked. The setting "glint" is this port's: 0 none, 1 subtle, 2 clear.
#pragma once
#include <cmath>
#include <cstdint>
#include <vector>
#include "rules.h"

namespace glint {
constexpr float kNear = 7.f, kFloor = 2.2f;       // metres: not from room to room through the whole home, and not through the ceiling
constexpr float kReach = .8f;                    // how far the light goes
constexpr uint64_t kEvery = 2600, kFlash = 420, kFresh = 400;   // ms: between two flashes, how long one is, and how long a list counts

constexpr int kJob = -1;                          // instead of an item: what a job is about, in the pink of its mark
struct Light { float x, y, z; int item; unsigned n; };
struct Colour { int r, g, b; };
inline Colour colour(int item) { return item == kJob ? Colour{255, 70, 170} : item == rules::Jewels ? Colour{205, 228, 255} : Colour{255, 214, 150}; }
inline bool reaches(float across, float up) { return across < kNear && std::fabs(up) < kFloor; }
// How strong the light is now: a faint glow, and a flash that comes round, for each thing at its own time.
inline float power(uint64_t ms, unsigned n, float across, int how) {
    if (how <= 0) return 0;
    const float glow = how == 1 ? 33.f : 103.f, flash = how == 1 ? 12.f : 40.f;
    const uint64_t at = (ms + n * 730ull) % kEvery;
    const float f = at < kFlash ? std::sin(3.14159265f * float(at) / float(kFlash)) : 0.f;
    const float fades = across < kNear - 2.f ? 1.f : std::fmax(0.f, (kNear - across) / 2.f);   // does not jump on at the edge
    return (glow + flash * f * f) * fades;
}
}  // namespace glint
