// How much lies in a home: as the author has it, more, or a lot. The setting "loot" is this port's.
#pragma once
#include "rules.h"

namespace loot {
enum class Much { Normal, More, Lots };

inline int times(int number, Much much) { return much == Much::Normal ? number : much == Much::More ? (number * 3 + 1) / 2 : (number * 5 + 1) / 2; }

// As rules::stock, which does it for Normal. More things need a higher limit for what they are worth together, too.
inline std::vector<int> stock(Kind k, rules::Dice& d, Much much) {
    if (much == Much::Normal) return rules::stock(k, d);
    const rules::KindRules& home = rules::of(k);
    const size_t things = size_t(d.between(times(home.low, much), times(home.high, much)));
    const int most = times(home.most, much);
    std::vector<int> out;
    int worth = 0;
    for (int rounds = 0; out.size() < things && rounds < 12; ++rounds)
        for (int item : rules::stock(k, d)) {
            if (out.size() == things || worth + rules::kItem[item].worth > most) break;
            worth += rules::kItem[item].worth;
            out.push_back(item);
        }
    return out;
}
}  // namespace loot
