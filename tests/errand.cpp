// g++ -std=c++20 -Iupstream -Iport tests/errand.cpp -o /tmp/errand && /tmp/errand
#include <cstdio>
#include <cstdlib>
#include "errand.h"
#define CHECK(x) do { if (!(x)) { std::printf("line %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)
using namespace errand;
int main() {
    for (int kind = 0; kind < 4; ++kind) {
        double all = 0; size_t most = 0; rules::Dice d{uint64_t(kind) + 5};
        for (int i = 0; i < 20000; ++i) { const auto p = pay(Kind(kind), d); const int w = rules::worthOf(p); CHECK(!p.empty() && p.size() <= 8 && w >= worth(Kind(kind)) * .84 && w < worth(Kind(kind)) * 1.15 + 200); all += w; most = std::max(most, p.size()); }
        std::printf("kind %d: $%.0f, at most %zu bundles\n", kind, all / 20000, most);
    }
    Errand e; e.is = Stage::Carried; e.thing = 3; e.home = "int_home_a"; e.to = "int_home_b"; e.since = 12.5;
    const Errand r = Errand::read(e.text().c_str()); CHECK(r.is == e.is && r.thing == 3 && r.home == e.home && r.to == e.to && r.since == 12.5);
    for (const char* bad : {"", "0 0 - - 0", "3 0 a b 1", "1 9 a b 1", "1 -1 a b 1", "1 2 a", "x"}) CHECK(Errand::read(bad).is == Stage::None);
    CHECK(Errand::read(Errand{}.text().c_str()).is == Stage::None);
    for (int i = 0; i < 6; ++i) { const Spot s = before(10, 0, 4, 0, i, 6); CHECK(s.x > 10.7f && s.x < 10.8f && std::fabs(s.y) < .6f); if (i) CHECK(std::fabs(s.y - before(10, 0, 4, 0, i - 1, 6).y) > .19f); }
    const Spot odd = before(1, 1, 1, 1, 0, 1); CHECK(std::isfinite(odd.x) && std::isfinite(odd.y));
    CHECK(!fitsHome(100) && fitsHome(800) && !fitsHome(4000) && !fitsDoor(50) && fitsDoor(500));
}
