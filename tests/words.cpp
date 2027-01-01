// g++ -std=c++20 -Iport tests/words.cpp -o /tmp/words && /tmp/words < upstream/homeinvasions.cpp
// Every text that the author's script says has to have a German one.
#include <cstdio>
#include <iostream>
#include <iterator>
#include <regex>
#include "words.h"
int main() {
    const std::string code(std::istreambuf_iterator<char>(std::cin), {}); int all = 0, bad = 0;
    auto check = [&](std::string t) { while (!t.empty() && t[0] == ' ') t.erase(0, 1); ++all; if (inGerman(t.c_str()) == t) ++bad, std::printf("English only: %s\n", t.c_str()); };
    const std::regex line("[^\n]*(say\\(|std::string t = | t \\+= )[^\n]*"), text("\"( ?[A-Z][^\"]{9,}[.!])\"");
    for (auto l = std::sregex_iterator(code.begin(), code.end(), line); l != std::sregex_iterator(); ++l) { const std::string s = l->str(); for (auto t = std::sregex_iterator(s.begin(), s.end(), text); t != std::sregex_iterator(); ++t) check((*t)[1]); }
    check("They tell you the code of the safe: 1234."); check("The code is 1234. Move to a digit, jump to press it, aim to leave.");
    check("More than one voice inside. It has an alarm: the box is inside, by the door. There is a dog. You have been here not long ago.");
    std::printf("%d texts, %d without German\n", all, bad); return bad || all < 30;
}
