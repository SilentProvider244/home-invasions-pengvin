// What src/lib.rs does for port/extras.h.
#pragma once
#include <cstdint>
#include "types.h"

#pragma GCC visibility push(hidden)
extern "C" {
uint32_t hi_mark(const Vector3* at, const char* name, int look);      // 0: the game made none. look: 0 a job, 1 where the player is led to, as in a mission, 2 a villa
bool hi_line(const Vector3* at);                                      // a line to there on the map, instead of the one before; null: none. Whether the game had room for it
int64_t hi_room();                                                    // how much cash still fits into the wallet; -1: not known
bool hi_bank(int number, int amount);                                 // has it paid into the bank account, once; false: nobody is there for it
bool hi_cast(uint64_t model, uint32_t outfit, const Vector3* at, float heading, Entity* out);   // a person in one of the outfits of their model, 0: any; nobody sees them yet
bool hi_cash(int number, int amount);                                 // the same into the wallet; asked with hi_banked too
int hi_banked(int number);                                            // what came of it: 0 not known yet, 1 paid, 2 not paid
uint32_t hi_speak(int line, const Vector3* at);                         // Marlow says it there, at his own volume: how long it is, in ms; 0 without a sound
bool hi_subtitle(const char* text, int ms);                             // the game's subtitle; false: there is no such line here
void hi_hush();                                                       // he stops in the middle of it
bool hi_goal(const char* text);                                         // the line with what is to be done; empty: none. false: there is no such line here
bool hi_beam(const Vector3* at);                                      // a column of light there on the ground, instead of the one before; null: none
bool hi_lined();                                                      // whether the line is there
bool hi_games_line();                                                 // whether the game has a route to a mark; it is drawn in a car only
bool hi_mission();                                                    // whether a mission of the game is on
bool hi_marked(uint32_t mark);
void hi_unmark(uint32_t mark);
bool hi_asked();                                                      // the button for a job was pressed since the last time
int hi_way();                                                         // the player wants the way to the job: 1 the button in the menu, 2 an answer on the phone
void hi_told(const char* text, const char* near_, const Vector3* at);  // what is answered on the phone. near_: the same with {street} in it, the one at that place; null: no job
// Marlow writes. replies: 0 none, 1 the way can be asked for, 2 another job too. again: it was read before the game was started. Whether there is a phone for it.
bool hi_letter(const char* text, int replies, bool again);
bool hi_german();
const char* hi_test();                                                // what is in test.txt in the mod's folder; no release has one
}
#pragma GCC visibility pop
