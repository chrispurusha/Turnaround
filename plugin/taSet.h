/*
 * Turnaround - the copies in one host: they share a phrase and can send the riser out as MIDI.
 *
 * Copyright (C) 2026 Chris Turner <chris_purusha@icloud.com>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */
// Notes: Docs/code-notes/taEngine.md - "// notes §k" refers there.
// Notes: Docs/code-notes/taSet.md - "// notes §k" refers there.

#ifndef TA_SET_H
#define TA_SET_H

#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>

#define TA_SET_SHARED_MAX    (32)

// One copy's part of the set. The plug-in owns it; everything atomic may be touched from any thread
typedef struct {
    void *           inst;                        // what the wrapper knows the copy by
    _Atomic double * value;                       // its parameters, normalized, the shared ones first
    uint32_t         shared;                      // how many are shared
    _Atomic uint32_t moved;                       // a bit per shared parameter the host has changed
    _Atomic bool     linked;
    _Atomic bool     restored;                    // it came with a saved state, so it brings its own phrase
    _Atomic uint32_t plays;                       // the kinds its role does something for
    _Atomic int      controller;                  // the riser's MIDI controller, -1 for none
    _Atomic int      riser;                       // 0 to 127
    // The set's own
    double           born;
    bool             joined;
    int              sent;
    double           quietUntil[TA_SET_SHARED_MAX];
} tTaMember;

void ta_set_join(tTaMember * member);
void ta_set_leave(tTaMember * member);
uint32_t ta_set_plays(void);                      // the kinds some copy does something for

#endif // TA_SET_H
