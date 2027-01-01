// What the villas bring: g++ -std=c++20 -Iport -I<the build's out folder> tests/villas.cpp -o /tmp/villas && /tmp/villas
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include "places.h"
#include "rooms.h"
#include "rules.h"
#define CHECK(x) do { if (!(x)) { std::printf("line %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)
int main() {
    const int places = sizeof kPlaces / sizeof *kPlaces, signs = sizeof kSigns / sizeof *kSigns; int villas = 0, guarded = 0, alarms = 0, picks = 0, safes = 0, boxes = 0; double worth = 0, old = 0; int olds = 0; int end = 0;
    for (const Places& p : kPlacesOf) { CHECK(p.first == end && p.first + p.count <= places); end += p.count; } CHECK(end == places);
    for (const Home& h : kHomes) {
        rules::Dice d{77}; double w = 0; for (int i = 0; i < 4000; ++i) w += rules::worthOf(rules::stock(h.kind, d)); w /= 4000;
        if (!isVilla(h)) { if (h.kind == Kind::Rich) old += w, ++olds; continue; }
        ++villas; const std::string as = std::string(h.name) + "/17"; const Places* of = nullptr; for (const Places& p : kPlacesOf) if (as == p.name) of = &p;
        const Signs* room = nullptr; for (const Signs& p : kSignsOf) if (as == p.name) room = &p;
        CHECK(of && of->count >= 15 && room && room->count > 0 && room->first + room->count <= signs); int good = 0, doors = 0; for (int i = 0; i < room->count; ++i) good += kSigns[room->first + i].good; CHECK(good > 0);
        int kinds[3] = {}; float low = 1e9, high = -1e9; for (int i = 0; i < of->count; ++i) { const Place& p = kPlaces[of->first + i]; ++kinds[p.kind]; low = std::min(low, p.z); high = std::max(high, p.z); for (int o = 0; o < i; ++o) { const Place& q = kPlaces[of->first + o]; CHECK(std::hypot(std::hypot(p.x - q.x, p.y - q.y), p.z - q.z) > .4f); } }
        CHECK(kinds[0] && kinds[1]); for (const Door& o : kDoors) if (as == o.name) { ++doors; CHECK(std::fabs(o.z - low) < 3.f); } CHECK(doors);
        const rules::Facts f = rules::facts(h); alarms += f.alarm; picks += f.pickOnly; const rules::Chest c = rules::chestOf(h); safes += c == rules::Chest::Safe; boxes += c == rules::Chest::Box; const rules::Dog* g = rules::dogOf(h); guarded += g != nullptr; worth += w;
        std::printf("%-34s %3d places, %2d doors,%s%s%s%s%s\n", h.name + 9, of->count, doors, f.alarm ? f.silent ? " silent alarm" : " alarm" : "", f.pickOnly ? " snap gun only" : "", c == rules::Chest::Safe ? " safe" : c == rules::Chest::Box ? " strongbox" : "", g ? " dog: " : "", g ? g->breed : "");
    }
    CHECK(!picks && villas == 14 && std::fabs(worth / villas - old / olds) < 1);
    std::printf("loot in a villa $%.0f, in the author's rich homes $%.0f; %d alarms, %d for the snap gun, %d safes, %d strongboxes, %d dogs\n", worth / villas, old / olds, alarms, picks, safes, boxes, guarded);
}
