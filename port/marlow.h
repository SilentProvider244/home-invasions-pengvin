// What Marlow says when one meets him. Each line has its number for good: its sound is HomeInvasions/voices/NN.wav, and without one there is only the subtitle.
// Here is what does not need the game.
#pragma once
#include <cmath>
#include <cstdint>
#include <vector>
#include "rules.h"

namespace marlow {
struct Line { const char *english, *german; };
// The number of a line is its place here, from 1. Lines are only ever added at the end: the sounds have these numbers.
inline const Line kLines[] = {
    {"There you are. Got the laptop?", "Da bist du ja. Hast du den Laptop?"},
    {"There you are. Got the video camera?", "Da bist du ja. Hast du die Videokamera?"},
    {"There you are. Got the old camera?", "Da bist du ja. Hast du die alte Kamera?"},
    {"There you are. Got the camera?", "Da bist du ja. Hast du die Kamera?"},
    {"There you are. Got the notebook?", "Da bist du ja. Hast du das Notizbuch?"},
    {"Took you long enough. Show me.", "Hat ja gedauert. Zeig her."},
    {"Anybody follow you? Good. Hand it over.", "Ist dir jemand gefolgt? Gut. Gib her."},
    {"Hope they didn't change the password.", "Hoffentlich haben die das Passwort nicht geändert."},
    {"Don't ask what's on the tape.", "Frag nicht, was auf dem Band ist."},
    {"Somebody's grandpa is going to miss this.", "Da wird ein Opa ziemlich traurig sein."},
    {"I never saw these pictures. Neither did you.", "Die Bilder hab ich nie gesehen. Du auch nicht."},
    {"If you read any of it, forget it.", "Falls du drin gelesen hast, vergiss es."},
    {"Nice. Here's your money.", "Sauber. Hier ist dein Geld."},
    {"Good work. Count it if you like.", "Gut gemacht. Zähl ruhig nach."},
    {"As promised. Don't spend it all at once.", "Wie versprochen. Gib nicht alles auf einmal aus."},
    {"Your wallet is stuffed. I'll send it to your account.", "Dein Geldbeutel ist ja randvoll. Ich überweise es dir."},
    {"Are you crazy? You brought the cops!", "Bist du verrückt? Du bringst die Polizei mit!"},
    {"Cops! I was never here.", "Polizei! Ich war nie hier."},
    {"We never met.", "Wir haben uns nie gesehen."},
    {"I'll text you.", "Ich schreib dir."},
    {"Keep your phone on.", "Lass dein Handy an."},
    {"What is wrong with you?", "Was stimmt nicht mit dir?"},
};
constexpr int kCount = int(sizeof kLines / sizeof *kLines);
enum class When { Greets, Takes, Pays, Banks, Police, Leaves, Hurt };
// What fits: thing is that of errand::kThings, 0 to 4.
inline std::vector<int> fitting(When when, int thing) {
    switch (when) {
    case When::Greets: return {1 + thing, 6, 7};
    case When::Takes: return {8 + thing};
    case When::Pays: return {13, 14, 15};
    case When::Banks: return {16};
    case When::Police: return {17, 18};
    case When::Leaves: return {19, 20, 21};
    case When::Hurt: return {22};
    }
    return {};
}
// Never the same line twice in a row, if there is another; last is kept from one meeting to the next.
inline int pick(When when, int thing, int last, rules::Dice& d) {
    std::vector<int> can = fitting(when, thing);
    if (can.size() > 1) for (size_t i = 0; i < can.size(); ++i) if (can[i] == last) { can.erase(can.begin() + ptrdiff_t(i)); break; }
    return can.empty() ? 0 : can[size_t(d.between(0, int(can.size()) - 1))];
}
inline const char* words(int line, bool german) { return line < 1 || line > kCount ? "" : german ? kLines[line - 1].german : kLines[line - 1].english; }
// How long a subtitle stays without a sound: long enough to read it.
inline uint64_t reads(int line, bool german) { uint64_t letters = 0; for (const char* c = words(line, german); *c; ++c) letters += (*c & 0xC0) != 0x80; return letters < 20 ? 1800 : 800 + letters * 55; }

// Where he can stand at a door, the best first: straight away from the middle of the home, then more and more to the side; never on the inner side.
struct Side { float x, y; };
inline std::vector<Side> sides(float doorX, float doorY, float midX, float midY) {
    float x = doorX - midX, y = doorY - midY; const float far_ = std::hypot(x, y);
    if (far_ < .5f) return {};
    x /= far_; y /= far_; std::vector<Side> out;
    for (float away : {1.7f, 2.4f}) for (float a : {0.f, .5f, -.5f, 1.f, -1.f}) { const float c = std::cos(a), n = std::sin(a); out.push_back({doorX + (x * c - y * n) * away, doorY + (x * n + y * c) * away}); }
    return out;
}
// One line at a time. What is urgent, the police or a blow, breaks off what he is saying; anything else waits for its end.
struct Mouth {
    int line = 0, next = 0; uint64_t until = 0;
    // Whether the line begins now. lasts: how long its sound is, 0 without one.
    bool say(int number, bool urgent, uint64_t now, uint64_t lasts, bool german) {
        if (!number) return false;
        if (line && now < until && !urgent) { next = number; return false; }
        line = number; next = 0; until = now + (lasts ? lasts + 300 : reads(number, german)); return true;
    }
    // Every look: the line that waits, once its turn has come; 0 if none.
    int turn(uint64_t now) { if (line && now < until) return 0; line = 0; const int n = next; next = 0; return n; }
};
}  // namespace marlow
