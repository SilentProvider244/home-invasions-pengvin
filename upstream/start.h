// Why there are no homes to break into yet. Apart from the mod, so that tests/start.cpp can try it without the game.
#pragma once
#include "vi_interiors.h"

namespace start {
enum class Lacks { Mod, Newer, Buildings, Homes };

inline Lacks lacks() {
    ViInteriors vi{};
    if (!GetModuleHandleW(L"addon-packs.asi")) return Lacks::Mod;
    if (!ViInteriorsFind(&vi)) return Lacks::Newer;            // before 0.7.1-win.9
    return vi.Count() <= 0 ? Lacks::Buildings : Lacks::Homes;
}

// What the player is told, or null for nothing.
inline const char* tells(Lacks what) {
    switch (what) {
    case Lacks::Mod: return "Home Invasions needs VI Interiors, and did not find it.";
    case Lacks::Newer: return "Home Invasions needs a newer VI Interiors: 0.7.1-win.11 or later.";
    case Lacks::Buildings: return nullptr;                     // its first start: it makes its buildings, and itself tells to restart the game, or what went wrong
    case Lacks::Homes: return "Home Invasions found VI Interiors, but none of the homes it knows.";
    }
    return nullptr;
}
}  // namespace start
