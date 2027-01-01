// What src/lib.rs does for port/extras.h.
#pragma once
#include <cstdint>
#include "types.h"

#pragma GCC visibility push(hidden)
extern "C" {
uint32_t hi_mark(const Vector3* at, const char* name);                // 0: the game made none
bool hi_marked(uint32_t mark);
void hi_unmark(uint32_t mark);
bool hi_asked();                                                      // the button for a job was pressed since the last time
bool hi_way();                                                        // the player wants the way to the job: the button, or an answer on the phone
// Marlow writes. replies: 0 none, 1 the way can be asked for, 2 another job too. again: it was read before the game was started. Whether there is a phone for it.
bool hi_letter(const char* text, int replies, bool again);
bool hi_german();
const char* hi_test();                                                // what is in test.txt in the mod's folder; no release has one
}
#pragma GCC visibility pop
