// g++ -std=c++20 -Iupstream -Iport tests/loot.cpp -o /tmp/loot && /tmp/loot
#include <cstdio>
#include <cstdlib>
#include "loot.h"
#define CHECK(x) do { if (!(x)) { std::printf("line %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)
int main() {
    using loot::Much;
    for (int kind = 0; kind < 5; ++kind) {
        const Kind k = Kind(kind); const rules::KindRules& r = rules::of(k);
        double things[3] = {}, worth[3] = {};
        for (uint64_t seed = 1; seed <= 20000; ++seed) {
            rules::Dice a{seed * 77777}, b = a;
            CHECK(rules::stock(k, a) == loot::stock(k, b, Much::Normal) && a.s == b.s);   // to the last roll
            for (int m = 0; m < 3; ++m) {
                rules::Dice d{seed * 77777}; const std::vector<int> in = loot::stock(k, d, Much(m));
                CHECK(int(in.size()) <= loot::times(r.high, Much(m)) && rules::worthOf(in) <= loot::times(r.most, Much(m)));
                CHECK(!in.empty());
                things[m] += double(in.size()) / 20000; worth[m] += double(rules::worthOf(in)) / 20000;
            }
        }
        std::printf("kind %d: things %.1f %.1f %.1f, worth %.0f %.0f %.0f\n", kind, things[0], things[1], things[2], worth[0], worth[1], worth[2]);
        CHECK(things[1] > things[0] * 1.3 && things[2] > things[0] * 2.1 && worth[1] > worth[0] * 1.3 && worth[2] > worth[0] * 2.1);
    }
}
