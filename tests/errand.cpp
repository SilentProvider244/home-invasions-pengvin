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
    for (int i = 0; i < 8; ++i) { const Spot s = before(10, 0, 4, 0, i, 8); CHECK(s.x > 10.5f && s.x < 12.f && std::fabs(s.y) < .3f); for (int o = 0; o < i; ++o) { const Spot q = before(10, 0, 4, 0, o, 8); CHECK(std::hypot(s.x - q.x, s.y - q.y) > .4f); } }
    for (float m : {3.f, 47.f, 440.f, 994.f, 996.f, 1560.f, 9949.f}) for (bool carried : {false, true}) for (bool german : {false, true}) {
        const Way w = way(carried, m, german); CHECK(w.text.size() <= 240 && w.near_.size() + 42 - 8 <= 240 && w.near_.find("{street}") != std::string::npos && w.text.find("{") == std::string::npos);
    }
    CHECK(way(false, 441, true).text == "Ist markiert. Das Haus ist etwa 440 m weg. Folge der pinken Linie auf der Karte bis zur pinken Tür.");
    CHECK(way(true, 1560, true).near_.find("Die Tür ist etwa 1,6 km weg, Nähe {street}. Folge") != std::string::npos && way(false, 996, false).text.find("about 1.0 km away") != std::string::npos);
    CHECK(way(false, 12, true).screen == "Weg markiert, keine 50 m. Folge der pinken Linie auf der Karte bis zur pinken Tür." && way(false, 12, false).text.find("is less than 50 m away") != std::string::npos);
    const Spot odd = before(1, 1, 1, 1, 0, 1); CHECK(std::isfinite(odd.x) && std::isfinite(odd.y));
    CHECK(letter(Letter::Banked, 0, true, 836) == "Hab ihn. Dein Geldbeutel ist voll, deshalb habe ich dir 836 $ aufs Konto geschickt. Ich melde mich wieder.");
    for (int l = 0; l < 6; ++l) for (int t = 0; t < kCount; ++t) for (bool german : {false, true}) {
        const std::string s = letter(Letter(l), t, german); CHECK(!s.empty() && s.size() <= 240 && s.find("  ") == std::string::npos);
    }
    CHECK(letter(Letter::New, 0, true) == "Jemand will einen Laptop. Er liegt in einem Haus in deiner Nähe, auf der Karte \"Einbruch-Auftrag\". Die Tür ist zu, da musst du einbrechen. Hol ihn und bring ihn mir.");
    CHECK(letter(Letter::Taken, 1, true).rfind("Gut. Folge der pinken Linie und bring sie zu der Tür", 0) == 0 && letter(Letter::Done, 4, true).rfind("Hab es. ", 0) == 0);
    CHECK(goal(Goal::Find, 0, true) == "Finde den Laptop." && goal(Goal::Bring, 4, true) == "Bring das Notizbuch zur markierten Tür." && goal(Goal::GetOut, 3, false) == "Get out and hand over the camera at the door.");
    for (int g = 1; g <= int(Goal::Money); ++g) for (int t = 0; t < kCount; ++t) for (bool german : {false, true}) { const std::string s = goal(Goal(g), t, german); CHECK(!s.empty() && s.size() < 80 && s.back() == '.'); }
    CHECK(next(Stage::None, true, true, true, true, true, false) == Goal::None && next(Stage::Wanted, false, false, false, false, false, false) == Goal::None && next(Stage::Wanted, false, false, true, true, false, false) == Goal::Break);
    CHECK(next(Stage::Wanted, true, true, true, false, false, false) == Goal::Find && next(Stage::Carried, true, false, true, true, false, false) == Goal::Lose && next(Stage::Carried, true, false, false, false, true, false) == Goal::Bring);
    CHECK(!fitsHome(100) && fitsHome(800) && !fitsHome(4000) && !fitsDoor(50) && fitsDoor(500));
}
