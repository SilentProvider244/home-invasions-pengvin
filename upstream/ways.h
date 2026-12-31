// The homes have no paths of the game's own. VI Interiors has a net of places its people walk over; this reads it from the player's own copy and finds a way.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>
namespace ways {
struct At { float x = 0, y = 0, z = 0; };
inline float flat(const At& a, const At& b) { return std::hypot(a.x - b.x, a.y - b.y); }
inline float apart(const At& a, const At& b) { return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z)); }
struct Net { std::vector<At> at; std::vector<std::vector<int>> next; bool empty() const { return at.empty(); } };

inline std::vector<double> numbers(const std::string& text, const char* key) {  // all numbers in the list behind this key
    std::vector<double> out;
    size_t i = text.find("\"" + std::string(key) + "\"");
    if (i == std::string::npos || (i = text.find('[', i)) == std::string::npos) return out;
    for (int depth = 0; i < text.size();) {
        const char c = text[i];
        if (c == '[') ++depth, ++i;
        else if (c == ']') { ++i; if (!--depth) break; }
        else if (c == '-' || (c >= '0' && c <= '9')) { char* end; out.push_back(std::strtod(text.c_str() + i, &end)); i = size_t(end - text.c_str()); }
        else ++i;
    }
    return out;
}
inline Net read(const std::string& text) {
    Net n;
    const auto p = numbers(text, "places"), l = numbers(text, "links");
    if (p.empty() || p.size() % 3 || l.size() % 2) return n;
    for (size_t i = 0; i < p.size(); i += 3) n.at.push_back({float(p[i]), float(p[i + 1]), float(p[i + 2])});
    n.next.resize(n.at.size());
    for (size_t i = 0; i < l.size(); i += 2) {
        const int a = int(l[i]), b = int(l[i + 1]);
        if (a < 0 || b < 0 || a >= int(n.at.size()) || b >= int(n.at.size())) return {};
        n.next[a].push_back(b); n.next[b].push_back(a);
    }
    return n;
}
inline int nearest(const Net& n, const At& to) {
    int best = -1; float bd = 6.f;
    for (int i = 0; i < int(n.at.size()); ++i) if (const float d = flat(n.at[i], to) + 3.f * std::abs(n.at[i].z - to.z); d < bd) bd = d, best = i;
    return best;
}
struct Reach { std::vector<float> cost; std::vector<int> from; };
inline Reach reach(const Net& n, int start, const At* avoid) {  // what it costs to get everywhere; past somebody to avoid costs a lot
    Reach r{std::vector<float>(n.at.size(), 1e9f), std::vector<int>(n.at.size(), -1)};
    std::vector<char> done(n.at.size(), 0);
    if (start < 0) return r;
    r.cost[start] = 0;
    for (;;) {
        int at = -1;
        for (int i = 0; i < int(n.at.size()); ++i) if (!done[i] && r.cost[i] < 1e8f && (at < 0 || r.cost[i] < r.cost[at])) at = i;
        if (at < 0) return r;
        done[at] = 1;
        for (int o : n.next[at]) {
            const float c = r.cost[at] + apart(n.at[at], n.at[o]) + (avoid && apart(n.at[o], *avoid) < 1.6f ? 12.f : 0.f);
            if (c < r.cost[o]) r.cost[o] = c, r.from[o] = at;
        }
    }
}
inline std::vector<At> way(const Net& n, const Reach& r, int to) {  // small steps on one line become one
    std::vector<At> all, out;
    if (to < 0 || r.cost[to] > 1e8f) return out;
    for (int i = to; i >= 0; i = r.from[i]) all.push_back(n.at[i]);
    std::reverse(all.begin(), all.end());
    for (size_t i = 0; i < all.size();) {
        out.push_back(all[i]);
        size_t next = i + 1;
        for (size_t j = i + 2; j < all.size() && flat(all[i], all[j]) < 8.f; ++j) {
            const float dx = all[j].x - all[i].x, dy = all[j].y - all[i].y, len = std::hypot(dx, dy);
            bool straight = len > .01f && std::abs(all[j].z - all[i].z) < .3f;
            for (size_t k = i + 1; straight && k < j; ++k) straight = std::abs((all[k].x - all[i].x) * dy - (all[k].y - all[i].y) * dx) / len < .12f;
            if (!straight) break;
            next = j;
        }
        i = next;
    }
    return out;
}
inline float between(const At& a, const At& b, const At& p) {  // how far somebody stands from the line between two places
    if (std::abs(p.z - a.z) > 2.f) return 99.f;
    const float dx = b.x - a.x, dy = b.y - a.y, l = dx * dx + dy * dy, t = l > 0 ? std::clamp(((p.x - a.x) * dx + (p.y - a.y) * dy) / l, 0.f, 1.f) : 0.f;
    return std::hypot(a.x + t * dx - p.x, a.y + t * dy - p.y);
}
inline bool blocked(const Net& n, const Reach& r, int to, const At& who) {  // does the way lead past somebody? Not when it starts beside them
    for (int i = to; r.from[i] >= 0; i = r.from[i]) if (between(n.at[r.from[i]], n.at[i], who) < .9f && r.cost[r.from[i]] > 1.5f) return true;
    return false;
}
// Out of the home by the door that is quickest to reach; the last step is through it.
template <class Doors> std::vector<At> out(const Net& n, const At& from, const At* avoid, const Doors& doors) {
    const Reach r = reach(n, nearest(n, from), avoid);
    int best = -1; float bc = 1e8f; At step;
    for (const At& d : doors) {
        const int i = nearest(n, d);
        if (i < 0 || r.cost[i] > bc) continue;
        const float len = std::max(.05f, flat(n.at[i], d));
        const At through{d.x + (d.x - n.at[i].x) / len * 2.5f, d.y + (d.y - n.at[i].y) / len * 2.5f, n.at[i].z};
        if (avoid && (between(n.at[i], through, *avoid) < 1.1f || blocked(n, r, i, *avoid))) continue;   // they stand in the way
        best = i; bc = r.cost[i]; step = through;
    }
    auto w = way(n, r, best);
    if (!w.empty()) w.push_back(step);
    return w;
}
inline std::vector<At> hide(const Net& n, const At& from, const At& who) {  // as far from them as one gets without passing them
    const Reach r = reach(n, nearest(n, from), &who);
    int best = -1; float bs = -1e9f;
    for (int i = 0; i < int(n.at.size()); ++i) if (r.cost[i] < 1e8f) if (const float s = std::min(12.f, apart(n.at[i], who)) - .35f * r.cost[i]; s > bs) bs = s, best = i;
    return way(n, r, best);
}
inline std::vector<At> to(const Net& n, const At& from, const At& who) { return way(n, reach(n, nearest(n, from), nullptr), nearest(n, who)); }
}  // namespace ways
