// g++ -std=c++20 -I<the build's out folder> -Iport tests/marlow.cpp -o /tmp/marlow && /tmp/marlow
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <set>
#include "errand.h"
#include "marlow.h"
#define CHECK(x) do { if (!(x)) { std::printf("line %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)
using namespace marlow;
int main() {
    CHECK(kCount == 22 && errand::kCount == 5); std::set<int> used; rules::Dice d{7};
    for (int w = 0; w <= int(When::Hurt); ++w) for (int t = 0; t < errand::kCount; ++t) {
        int last = 0; for (int i = 0; i < 400; ++i) { const int n = pick(When(w), t, last, d); CHECK(n >= 1 && n <= kCount && (n != last || fitting(When(w), t).size() == 1)); used.insert(n); last = n; }
    }
    CHECK(used.size() == size_t(kCount));                                   // every line can come
    for (int n = 1; n <= kCount; ++n) for (bool german : {false, true}) CHECK(std::strlen(words(n, german)) > 8 && std::strlen(words(n, german)) < 90 && reads(n, german) >= 1800 && reads(n, german) < 6000);
    for (int t = 0; t < errand::kCount; ++t) CHECK(std::strstr(words(1 + t, true), errand::kTheGerman[t]) && std::strstr(words(1 + t, false), errand::kTheEnglish[t] + 4));   // he asks for the right thing
    Mouth m; CHECK(m.say(1, false, 1000, 2000, true) && !m.say(8, false, 1500, 0, true) && !m.turn(3000) && m.turn(3400) == 8 && !m.turn(3500));
    CHECK(m.say(13, false, 4000, 2000, true) && m.say(17, true, 4500, 1000, true) && m.line == 17 && !m.turn(5000) && m.turn(9000) == 0);
    std::puts("marlow: ok");
}
