/*
 * Turnaround - random fills at the end of a phrase: the plan and the sound of them, free of any plug-in format.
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

#ifndef TA_ENGINE_H
#define TA_ENGINE_H

#include <stdbool.h>
#include <stdint.h>

// What a copy is on. notes §1
typedef enum {
    eTaRoleMix = 0,
    eTaRoleKick,
    eTaRoleBass,
    eTaRoleSnare,
    eTaRoleDrums,
    eTaRoleMusic,
    eTaRoleRiser,
    eTaRolePercussion,   // drums beside a snare that has a copy of its own; the plug-in does not offer it. notes §1
    eTaRoleCount
} tTaRole;

// What a fill can be made of. notes §2
typedef enum {
    eTaKickOut = 0,
    eTaBassOut,
    eTaLowOut,       // kick and bass together
    eTaRoll,
    eTaStutter,
    eTaSweep,
    eTaThrow,
    eTaRiser,
    eTaStop,         // everything silent for the last beat
    eTaKindCount
} tTaKind;

typedef enum {
    eTaLengthBeat = 0,
    eTaLengthHalfBar,
    eTaLengthBar,
    eTaLengthTwoBars,
    eTaLengthVaries,
    eTaLengthCount
} tTaLength;

// The same in every copy of a set: all of them then plan the same fill for the same bar. notes §3
typedef struct {
    int      bars;         // a fill ends every so many
    int      offset;       // bars before the first phrase
    double   chance;       // 0 to 1
    int      length;       // tTaLength
    int      layers;       // kinds in one fill
    int      variation;    // another number, another run of fills
    uint32_t kinds;        // a bit per tTaKind that may be drawn
} tTaPhrase;

typedef struct {
    bool     fill;
    uint32_t kinds;
    double   beats;
} tTaPlan;

typedef struct {
    int    role;
    double sweepHz;        // where the high-pass gets to
    double rollRise;       // semitones by the last hit
    double throwBeats;
    double throwFeedback;  // 0 to 1
    double throwGain;
    double riserGain;      // 0 for the controller alone
    double riserTimes;     // of the fill's length
    double outGain;
} tTaSound;

typedef struct {
    bool   playing;
    double beat;           // quarter notes from the song's start
    double tempo;
    double beatsPerBar;    // in quarter notes
} tTaClock;

// Where the phrase is, for the panel
typedef struct {
    bool    playing;
    double  at;            // 0 to 1 through the phrase
    double  fillFrom;      // 0 to 1
    double  barsToFill;    // 0 once it is playing
    tTaPlan plan;
    double  riser;         // 0 to 1, 0 when none is rising
} tTaStatus;

typedef struct tTaEngine tTaEngine;

void ta_plan(const tTaPhrase * phrase, int64_t number, double beatsPerBar, tTaPlan * out);
uint32_t ta_role_kinds(int role);   // the kinds a copy in this role does something for

tTaEngine * ta_create(double rate);
void ta_destroy(tTaEngine * e);
void ta_reset(tTaEngine * e);

// Audio thread. in and out may be the same buffers; right may be NULL for mono
void ta_process(tTaEngine * e, const tTaPhrase * phrase, const tTaSound * sound, const tTaClock * clock, const float * inL, const float * inR, float * outL, float * outR, uint32_t frames);
void ta_status(const tTaEngine * e, tTaStatus * out);

#endif // TA_ENGINE_H
