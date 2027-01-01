// g++ -std=c++20 -Iupstream -Iport tests/glint.cpp -o /tmp/glint && /tmp/glint
#include <cstdio>
#include <cstdlib>
#include "glint.h"
#define CHECK(x) do { if (!(x)) { std::printf("line %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)
int main() {
    for (int how = 0; how < 3; ++how) {
        float low = 99, high = 0, before = glint::power(0, 3, 1.f, how);
        for (uint64_t t = 0; t < 20000; t += 4) {
            const float p = glint::power(t, 3, 1.f, how); low = std::fmin(low, p); high = std::fmax(high, p);
            CHECK(std::fabs(p - before) < 4.f); before = p;                                       // it swells, it does not flicker
            CHECK(glint::power(t, 3, glint::kNear, how) == 0 && glint::power(t, 3, 50.f, how) == 0);
        }
        std::printf("%d: %.2f to %.2f\n", how, low, high);
        CHECK(how ? low > 30.f && high > low * 1.3f && high < 150 : high == 0);
    }
    CHECK(glint::reaches(3, .5f) && glint::reaches(3, -1.f) && !glint::reaches(3, 2.9f) && !glint::reaches(3, -2.9f) && !glint::reaches(7.1f, 0));
    bool apart = false; for (uint64_t t = 0; t < glint::kEvery; t += 10) apart |= glint::power(t, 1, 1, 1) > 42 && glint::power(t, 2, 1, 1) < 34;
    CHECK(apart);                                                                                  // not all at once
}
