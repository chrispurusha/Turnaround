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

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "taEngine.h"

#define GATE_SECONDS     (0.003)
#define HIT_SECONDS      (0.35)
#define HIT_LEAD         (0.002)    // kept from before the hit was noticed
#define HIT_LEAST        (0.05)
#define HIT_SPACING      (0.06)
#define THROW_SECONDS    (3.0)
#define LOW_CUT_HZ       (180.0)
#define SWEEP_FROM_HZ    (20.0)
#define SLOWEST_BPM      (30.0)
#define COEFF_EVERY      (16)
#define NOWHERE          (-1e9)

typedef struct {
    double g, k, a1, a2, a3;
    double z1[2], z2[2];
} tSvf;

typedef struct {
    int64_t   phrase;           // the one the plan is for
    int64_t   number;
    tTaPhrase from;
    double    bar;
    tTaPlan   plan;
    double    end, start;       // of the fill, in beats
    double    riserStart;
    double    phraseStart, phraseBeats;
} tWindow;

struct tTaEngine {
    double   rate;
    double   at1k, at180, at4500;   // one-pole coefficients

    // The song's position
    bool     playing;
    double   expected;          // where the next block should start
    int64_t  pass;              // notes §3: times the song has jumped back
    tWindow  window;
    bool     windowValid;

    // The last good hit. notes §5
    float *  ring[2];
    uint32_t ringMask, ringAt;
    float *  hit[2];
    uint32_t hitSize, hitLength;
    double   hitLevel;
    bool     pending;
    uint32_t pendingFrom, pendingFrames;
    double   pendingPeak;
    double   fast, slow, low;
    uint32_t sinceHit;

    // The slice a stutter repeats. notes §6
    float *  slice[2];
    uint32_t sliceSize, sliceFilled;
    double   sliceStart;        // the fill it belongs to

    // The echo. notes §8
    float *  echo[2];
    uint32_t echoMask, echoAt;
    double   echoBeats, echoFrames;
    double   echoLow[2], echoHigh[2];
    double   send;

    double   gate, wetFilter, wetCut, wetRiser, outGain;
    double   cutoff;
    tSvf     high[2], band;
    uint32_t noise[2];
    uint32_t tick;
    double   riser;
    double   beat;
};

static double clamp01(double v) {
    return (v < 0.0) ? 0.0 : ((v > 1.0) ? 1.0 : v);
}

static uint32_t power_of_two(double atLeast) {
    uint32_t n = 1;

    while (n < atLeast) {
        n <<= 1;
    }
    return n;
}

// ---- The plan: the same answer in every copy. notes §3 --------------------------------------------------------

static uint64_t mix(uint64_t x) {
    x ^= x >> 30;
    x *= 0xBF58476D1CE4E5B9ull;
    x ^= x >> 27;
    x *= 0x94D049BB133111EBull;
    return x ^ (x >> 31);
}

static uint64_t draw(int variation, int64_t number, int purpose) {
    return mix(mix(((uint64_t)variation * 0x9E3779B97F4A7C15ull) + (uint64_t)purpose) + ((uint64_t)number * 0xD1B54A32D192ED03ull));
}

static double draw01(int variation, int64_t number, int purpose) {
    return (double)(draw(variation, number, purpose) >> 11) * (1.0 / 9007199254740992.0);
}

static void shuffle(int * list, int count, int variation, int64_t number, int purpose) {
    for (int i = count - 1; i > 0; i--) {
        int j = (int)(draw(variation, number, purpose + i) % (uint64_t)(i + 1));
        int t = list[i];

        list[i] = list[j];
        list[j] = t;
    }
}

// The kinds in the order this round of fills takes them, and never the last of the round before first
static void round_order(int * order, const int * on, int count, int variation, int64_t round) {
    int before[eTaKindCount];

    memcpy(order, on, (size_t)count * sizeof(int));

    if (count < 3) {
        return;                 // one kind, or two taking turns
    }
    shuffle(order, count, variation, round, 100);
    memcpy(before, on, (size_t)count * sizeof(int));
    shuffle(before, count, variation, round - 1, 100);

    if (order[0] == before[count - 1]) {
        order[0] = order[1];
        order[1] = before[count - 1];
    }
}

// Kinds that would do the same thing twice, or silence each other
static bool clash(uint32_t kinds, int kind) {
    static const uint32_t against[eTaKindCount] = {
        [eTaKickOut]     = 1u << eTaLowOut,
            [eTaBassOut] = 1u << eTaLowOut,
            [eTaLowOut]  = (1u << eTaKickOut) | (1u << eTaBassOut),
            [eTaRoll]    = (1u << eTaStutter) | (1u << eTaStop),
            [eTaStutter] = (1u << eTaRoll) | (1u << eTaStop),
            [eTaRiser]   = 0,
            [eTaStop]    = (1u << eTaRoll) | (1u << eTaStutter),
    };

    return (kinds & (against[kind] | (1u << kind))) != 0u;
}

void ta_plan(const tTaPhrase * phrase, int64_t number, double beatsPerBar, tTaPlan * out) {
    int on[eTaKindCount], order[eTaKindCount], count = 0;

    memset(out, 0, sizeof(*out));

    for (int kind = 0; kind < eTaKindCount; kind++) {
        if ((phrase->kinds & (1u << kind)) != 0u) {
            on[count++] = kind;
        }
    }

    if ((count == 0) || (number < 0) || (draw01(phrase->variation, number, 1) >= phrase->chance)) {
        return;
    }
    round_order(order, on, count, phrase->variation, number / count);
    out->fill  = true;
    out->kinds = 1u << order[number % count];

    shuffle(on, count, phrase->variation, number, 200);

    for (int i = 0, left = phrase->layers - 1; (i < count) && (left > 0); i++) {
        if (!clash(out->kinds, on[i])) {
            out->kinds |= 1u << on[i];
            left--;
        }
    }

    int    length = phrase->length;

    if (length == eTaLengthVaries) {
        length = eTaLengthHalfBar + (int)(draw(phrase->variation, number, 2) % 3u);
    }
    double beats  = (length == eTaLengthBeat) ? 1.0
                    : ((length == eTaLengthHalfBar) ? (beatsPerBar / 2.0) : ((length == eTaLengthBar) ? beatsPerBar : (2.0 * beatsPerBar)));

    out->beats = fmin(beats, (phrase->bars * beatsPerBar) / 2.0);
}

uint32_t ta_role_kinds(int role) {
    static const uint32_t kinds[eTaRoleCount] = {
        [eTaRoleMix]   = (1u << eTaKindCount) - 1u,
        [eTaRoleKick]  = (1u << eTaKickOut) | (1u << eTaLowOut) | (1u << eTaStop),
        [eTaRoleBass]  = (1u << eTaBassOut) | (1u << eTaLowOut) | (1u << eTaStop),
        [eTaRoleSnare] = (1u << eTaRoll) | (1u << eTaStop),
        [eTaRoleDrums] = (1u << eTaKickOut) | (1u << eTaLowOut) | (1u << eTaRoll) | (1u << eTaStutter) | (1u << eTaStop),
        [eTaRoleMusic] = (1u << eTaSweep) | (1u << eTaThrow) | (1u << eTaStop),
        [eTaRoleRiser] = 1u << eTaRiser,
        [eTaRolePercussion] = (1u << eTaStutter) | (1u << eTaStop),
    };

    return ((role >= 0) && (role < eTaRoleCount)) ? kinds[role] : 0u;
}

static bool same_phrase(const tTaPhrase * a, const tTaPhrase * b) {
    return (a->bars == b->bars) && (a->offset == b->offset) && (a->chance == b->chance) && (a->length == b->length)
           && (a->layers == b->layers) && (a->variation == b->variation) && (a->kinds == b->kinds);
}

static void find_window(tTaEngine * e, const tTaPhrase * phrase, const tTaSound * sound, double beatsPerBar, double beat) {
    tWindow * w           = &e->window;
    double    phraseBeats = phrase->bars * beatsPerBar;
    double    from        = phrase->offset * beatsPerBar;
    int64_t   at          = (int64_t)floor((beat - from) / phraseBeats);
    int64_t   number      = (at < 0) ? at : (at + e->pass);

    if (!e->windowValid || (w->phrase != at) || (w->number != number) || (w->bar != beatsPerBar) || !same_phrase(&w->from, phrase)) {
        w->phrase      = at;
        w->number      = number;
        w->from        = *phrase;
        w->bar         = beatsPerBar;
        w->phraseBeats = phraseBeats;
        w->phraseStart = from + ((double)at * phraseBeats);
        w->end         = w->phraseStart + phraseBeats;
        ta_plan(phrase, number, beatsPerBar, &w->plan);
        w->start       = w->end - w->plan.beats;
        e->windowValid = true;
    }
    w->riserStart = w->end - fmin(w->plan.beats * sound->riserTimes, phraseBeats);
}

// ---- Filters ---------------------------------------------------------------------------------------------------

static void svf_set(tSvf * f, double hz, double q, double rate) {
    f->g  = tan(M_PI * fmin(hz, 0.45 * rate) / rate);
    f->k  = 1.0 / q;
    f->a1 = 1.0 / (1.0 + (f->g * (f->g + f->k)));
    f->a2 = f->g * f->a1;
    f->a3 = f->g * f->a2;
}

static double svf_step(tSvf * f, int side, double x, bool high) {
    double v3 = x - f->z2[side];
    double v1 = (f->a1 * f->z1[side]) + (f->a2 * v3);
    double v2 = f->z2[side] + (f->a2 * f->z1[side]) + (f->a3 * v3);

    f->z1[side] = (2.0 * v1) - f->z1[side];
    f->z2[side] = (2.0 * v2) - f->z2[side];
    return high ? (x - (f->k * v1) - v2) : (f->k * v1);
}

static double towards(double value, double target, double step) {
    return (value < target) ? fmin(value + step, target) : fmax(value - step, target);
}

// ---- The last good hit. notes §5 -------------------------------------------------------------------------------

static void keep_hit(tTaEngine * e) {
    e->pending   = false;
    e->hitLevel *= 0.9;

    if ((e->pendingFrames < (uint32_t)(HIT_LEAST * e->rate)) || (e->pendingPeak < (0.6 * e->hitLevel))) {
        return;
    }
    e->hitLength = (e->pendingFrames < e->hitSize) ? e->pendingFrames : e->hitSize;
    e->hitLevel  = e->pendingPeak;

    for (int side = 0; side < 2; side++) {
        for (uint32_t i = 0; i < e->hitLength; i++) {
            e->hit[side][i] = e->ring[side][(e->pendingFrom + i) & e->ringMask];
        }
    }
}

static void listen(tTaEngine * e, double left, double right, bool filling) {
    e->ring[0][e->ringAt] = (float)left;
    e->ring[1][e->ringAt] = (float)right;

    // Hits are told apart by their upper half, so a kick on the same track does not win over the snare
    double mono  = 0.5 * (left + right);

    e->low               += (mono - e->low) * e->at1k;
    double level = fabs(mono - e->low);

    e->fast               = fmax(level, e->fast * (1.0 - (1.0 / (0.02 * e->rate))));
    e->slow              += (e->fast - e->slow) / (0.15 * e->rate);
    e->sinceHit++;

    if (filling) {
        e->pending = false;     // what is rolled does not change while it rolls
    } else {
        if ((e->fast > (3.0 * e->slow)) && (e->fast > 0.005) && (e->sinceHit > (uint32_t)(HIT_SPACING * e->rate))) {
            if (e->pending) {
                e->pendingFrames -= (e->pendingFrames < (uint32_t)(HIT_LEAD * e->rate)) ? e->pendingFrames : (uint32_t)(HIT_LEAD * e->rate);
                keep_hit(e);
            }
            e->pending       = true;
            e->pendingFrames = (uint32_t)(HIT_LEAD * e->rate);
            e->pendingFrom   = e->ringAt - e->pendingFrames;
            e->pendingPeak   = 0.0;
            e->sinceHit      = 0;
        }

        if (e->pending) {
            e->pendingPeak = fmax(e->pendingPeak, level);

            if (++e->pendingFrames >= e->hitSize) {
                keep_hit(e);
            }
        }
    }
    e->ringAt = (e->ringAt + 1u) & e->ringMask;
}

// ---- Rolls and stutters. notes §6 ------------------------------------------------------------------------------

typedef struct {
    double from;       // of this repeat, in beats into the fill
    double beats;
    int    index;
} tRepeat;

// Eighths for the first half (sixteenths in a fill under two beats), twice as fast to three quarters, then twice again
static tRepeat repeat_at(double into, double length) {
    double  step    = (length >= 2.0) ? 0.5 : 0.25;
    double  segment = 0.0;
    tRepeat r;

    if (into >= (0.75 * length)) {
        segment = 0.75 * length;
        step   *= 0.25;
    } else if (into >= (0.5 * length)) {
        segment = 0.5 * length;
        step   *= 0.5;
    }
    r.index = (int)floor(((into - segment) / step) + 1e-9);
    r.from  = segment + (r.index * step);
    r.beats = step;
    return r;
}

static double read_at(const float * data, uint32_t length, double at) {
    if ((at < 0.0) || (at >= ((double)length - 1.0))) {
        return 0.0;
    }
    uint32_t i = (uint32_t)at;
    double   f = at - i;

    return data[i] + (f * (data[i + 1] - data[i]));
}

// In and out of one repeat without a click
static double edge(double at, double length, double rate) {
    double fade = 0.0015 * rate;

    return clamp01((at + 1.0) / (0.3 * fade)) * clamp01((length - at) / fade);
}

static void roll_step(tTaEngine * e, const tTaSound * sound, double into, double framesPerBeat, double * left, double * right) {
    double  length   = e->window.plan.beats;
    tRepeat r        = repeat_at(into, length);
    double  progress = r.from / length;
    double  speed    = pow(2.0, (sound->rollRise * progress) / 12.0);
    double  at       = (into - r.from) * framesPerBeat;
    double  frames   = fmin(r.beats * framesPerBeat, (double)e->hitLength / speed);
    double  level    = (0.35 + (0.65 * progress)) * (((r.index & 1) != 0) ? 0.8 : 1.0) * edge(at, frames, e->rate);

    *left  += level * read_at(e->hit[0], e->hitLength, at * speed);
    *right += level * read_at(e->hit[1], e->hitLength, at * speed);
}

static void stutter_step(tTaEngine * e, double into, double framesPerBeat, double * left, double * right) {
    double   length = e->window.plan.beats;
    double   first  = (length >= 2.0) ? 0.5 : 0.25;
    uint32_t size   = (uint32_t)fmin(first * framesPerBeat, e->sliceSize);

    if (e->sliceStart != e->window.start) {
        if (into >= (0.1 * first)) {
            return;             // the song jumped into the fill: there is nothing to repeat
        }
        e->sliceStart  = e->window.start;
        e->sliceFilled = 0;
    }

    if ((into < first) && (e->sliceFilled < e->sliceSize)) {
        e->slice[0][e->sliceFilled]   = (float)*left;
        e->slice[1][e->sliceFilled++] = (float)*right;
        return;
    }

    if (e->sliceFilled < (uint32_t)(0.8 * size)) {
        return;
    }
    tRepeat  r      = repeat_at(into, length);
    double   at     = rint((into - r.from) * framesPerBeat);   // whole samples: the same sound, not a softened one
    double   level  = edge(at, r.beats * framesPerBeat, e->rate);

    *left  = level * read_at(e->slice[0], e->sliceFilled, at);
    *right = level * read_at(e->slice[1], e->sliceFilled, at);
}

// ---- The echo. notes §8 ----------------------------------------------------------------------------------------

static void echo_step(tTaEngine * e, const tTaSound * sound, double sendL, double sendR, double * left, double * right) {
    double back[2];

    for (int side = 0; side < 2; side++) {
        double   at    = (double)e->echoAt - e->echoFrames;
        double   whole = floor(at);
        uint32_t i     = (uint32_t)(int64_t)whole & e->echoMask;
        double   f     = at - whole;
        double   x     = e->echo[side][i] + (f * (e->echo[side][(i + 1u) & e->echoMask] - e->echo[side][i]));

        e->echoLow[side]  += (x - e->echoLow[side]) * e->at4500;
        e->echoHigh[side] += (e->echoLow[side] - e->echoHigh[side]) * e->at180;
        back[side]         = e->echoLow[side] - e->echoHigh[side];
    }

    // Each repeat changes sides
    e->echo[0][e->echoAt] = (float)(sendL + (sound->throwFeedback * back[1]));
    e->echo[1][e->echoAt] = (float)(sendR + (sound->throwFeedback * back[0]));
    e->echoAt             = (e->echoAt + 1u) & e->echoMask;
    *left                += sound->throwGain * back[0];
    *right               += sound->throwGain * back[1];
}

// ---- One block -------------------------------------------------------------------------------------------------

static double white(uint32_t * seed) {
    *seed ^= *seed << 13;
    *seed ^= *seed >> 17;
    *seed ^= *seed << 5;
    return ((double)*seed / 2147483648.0) - 1.0;
}

static void follow_clock(tTaEngine * e, const tTaClock * clock, double framesPerBeat) {
    if (!clock->playing) {
        e->playing = false;
        return;
    }

    if (!e->playing) {
        e->pass    = 0;
        e->beat    = clock->beat;
        e->playing = true;
        return;
    }
    double off = (clock->beat - e->expected) * framesPerBeat;

    if (off < (-0.01 * framesPerBeat)) {
        e->pass++;
    }
    // Two samples of a host's rounding are not a jump. notes §4
    e->beat = (fabs(off) > 2.0) ? clock->beat : e->expected;
}

void ta_process(tTaEngine * e, const tTaPhrase * phrase, const tTaSound * sound, const tTaClock * clock,
                const float * inL, const float * inR, float * outL, float * outR, uint32_t frames) {
    double   tempo         = fmax(clock->tempo, SLOWEST_BPM);
    double   framesPerBeat = e->rate * 60.0 / tempo;
    double   perFrame      = 1.0 / framesPerBeat;
    double   gateStep      = 1.0 / (GATE_SECONDS * e->rate);
    double   ahead         = GATE_SECONDS * e->rate * perFrame;   // a gate has moved by the time it is needed
    double   echoFrames    = fmin(sound->throwBeats * framesPerBeat, (double)e->echoMask - 4.0);
    double   gainStep      = 1.0 / (0.01 * e->rate);
    uint32_t plays         = ta_role_kinds(sound->role);
    bool     hears         = (sound->role == eTaRoleSnare) || (sound->role == eTaRoleDrums);

    follow_clock(e, clock, framesPerBeat);

    for (uint32_t i = 0; i < frames; i++) {
        double   left    = inL[i];
        double   right   = (inR != NULL) ? inR[i] : left;
        double   beat    = e->beat + (0.01 * perFrame); // rounding must not put a bar line a sample late
        uint32_t kinds   = 0;
        double   into    = -1.0;                        // beats into the fill
        double   toCome  = -1.0;                        // the same, as far ahead as a gate takes
        double   length  = 1.0;
        double   rising  = 0.0;
        bool     riserOn = false;

        if (e->playing) {
            find_window(e, phrase, sound, clock->beatsPerBar, beat);
            tWindow * w = &e->window;

            if (w->plan.fill) {
                kinds  = w->plan.kinds & plays;
                length = w->plan.beats;
                into   = beat - w->start;
                toCome = into + ahead;

                if (((kinds & (1u << eTaRiser)) != 0u) && (beat >= w->riserStart)) {
                    rising  = clamp01((beat - w->riserStart) / (w->end - w->riserStart));
                    riserOn = (beat + ahead) < w->end;
                }
            }
        }
        bool     filling = (into >= 0.0);
        bool     soon    = (toCome >= 0.0) && (toCome < length);

        if (hears) {
            listen(e, left, right, filling && (kinds != 0u));
        }
        // The mix has no snare of its own to roll, so it stutters
        bool     rolls   = ((kinds & (1u << eTaRoll)) != 0u) && hears && (e->hitLength > 0u);
        bool     stutter = ((kinds & (1u << eTaStutter)) != 0u) || (((kinds & (1u << eTaRoll)) != 0u) && (sound->role == eTaRoleMix));

        if (filling && stutter) {
            stutter_step(e, into, framesPerBeat, &left, &right);
        } else if (!filling) {
            e->sliceStart = NOWHERE;
        }
        // Kick and bass out: gone on a track of their own, cut from a mix or a drum bus. notes §7
        bool     lowOut  = soon && ((kinds & ((1u << eTaKickOut) | (1u << eTaBassOut) | (1u << eTaLowOut))) != 0u);
        bool     shared  = (sound->role == eTaRoleMix) || (sound->role == eTaRoleDrums);
        bool     sweeps  = soon && ((kinds & (1u << eTaSweep)) != 0u);
        bool     filters = sweeps || (lowOut && shared);

        if ((e->tick++ % COEFF_EVERY) == 0u) {
            if (filters) {
                double cut = sweeps ? (SWEEP_FROM_HZ * pow(sound->sweepHz / SWEEP_FROM_HZ, clamp01(into / length))) : 0.0;

                e->cutoff = fmax(cut, (lowOut && shared) ? LOW_CUT_HZ : 0.0);
                svf_set(&e->high[0], e->cutoff, 0.6, e->rate);
                svf_set(&e->high[1], e->cutoff, sweeps ? 1.6 : 1.0, e->rate);
            }
            svf_set(&e->band, 250.0 * pow(36.0, rising), 1.5, e->rate);
        }
        e->wetFilter   = towards(e->wetFilter, filters ? 1.0 : 0.0, gateStep);

        // The filter always runs, so it is settled when it is brought in
        double   highL   = svf_step(&e->high[1], 0, svf_step(&e->high[0], 0, left, true), true);
        double   highR   = svf_step(&e->high[1], 1, svf_step(&e->high[0], 1, right, true), true);

        left          += e->wetFilter * (highL - left);
        right         += e->wetFilter * (highR - right);

        // The echo is given the fill's last beat - the one before the silence, where there is one
        double   quiet   = fmin(length, 1.0);
        double   sendEnd = length - (((kinds & (1u << eTaStop)) != 0u) ? quiet : 0.0);
        bool     sends   = ((kinds & (1u << eTaThrow)) != 0u) && filling && (into >= (sendEnd - 1.0)) && (into < sendEnd);

        e->send        = towards(e->send, sends ? 1.0 : 0.0, gateStep);
        double   sendL   = e->send * left;
        double   sendR   = e->send * right;

        bool     mutes   = (lowOut && !shared) || (soon && rolls && (sound->role == eTaRoleSnare))
                           || (soon && ((kinds & (1u << eTaStop)) != 0u) && (toCome >= (length - quiet)));

        e->gate        = towards(e->gate, mutes ? 0.0 : 1.0, gateStep);
        left          *= e->gate;
        right         *= e->gate;

        if (filling && rolls) {
            roll_step(e, sound, into, framesPerBeat, &left, &right);
        }
        e->echoFrames += (echoFrames - e->echoFrames) * ((e->echoFrames == 0.0) ? 1.0 : (1.0 / (0.05 * e->rate)));
        echo_step(e, sound, sendL, sendR, &left, &right);

        e->wetRiser    = towards(e->wetRiser, riserOn ? 1.0 : 0.0, gateStep);

        if (e->wetRiser > 0.0) {
            double level = (riserOn || (e->riser == 0.0)) ? rising : e->riser;

            if (riserOn) {
                e->riser = rising;
            }
            level  = e->wetRiser * level * level * sound->riserGain;
            left  += level * svf_step(&e->band, 0, white(&e->noise[0]), false);
            right += level * svf_step(&e->band, 1, white(&e->noise[1]), false);
        } else {
            e->riser = 0.0;
        }
        e->outGain     = towards(e->outGain, sound->outGain, gainStep);

        outL[i]        = (float)(e->outGain * ((outR != NULL) ? left : (0.5 * (left + right))));

        if (outR != NULL) {
            outR[i] = (float)(e->outGain * right);
        }

        if (e->playing) {
            e->beat += perFrame;
        }
    }

    e->expected = e->beat;
}

void ta_status(const tTaEngine * e, tTaStatus * out) {
    memset(out, 0, sizeof(*out));
    out->playing = e->playing && e->windowValid;
    out->riser   = e->riser;

    if (out->playing) {
        const tWindow * w = &e->window;

        out->plan       = w->plan;
        out->at         = clamp01((e->beat - w->phraseStart) / w->phraseBeats);
        out->fillFrom   = w->plan.fill ? ((w->start - w->phraseStart) / w->phraseBeats) : 1.0;
        out->barsToFill = fmax(0.0, (w->start - e->beat) / w->bar);
    }
}

// ---- Made and freed --------------------------------------------------------------------------------------------

void ta_reset(tTaEngine * e) {
    for (int side = 0; side < 2; side++) {
        memset(e->ring[side], 0, (e->ringMask + 1u) * sizeof(float));
        memset(e->echo[side], 0, (e->echoMask + 1u) * sizeof(float));
        e->echoLow[side] = e->echoHigh[side] = 0.0;
    }

    e->playing     = false;
    e->windowValid = false;
    e->pass        = 0;
    e->pending     = false;
    e->sinceHit    = 0;
    e->fast        = e->slow = e->low = 0.0;
    e->sliceFilled = 0;
    e->sliceStart  = NOWHERE;
    e->gate        = 1.0;
    e->outGain     = 1.0;
    e->wetFilter   = e->wetRiser = e->send = e->riser = 0.0;
    e->echoFrames  = 0.0;
    memset(e->high, 0, sizeof(e->high));
    memset(&e->band, 0, sizeof(e->band));

    for (int i = 0; i < 2; i++) {
        svf_set(&e->high[i], SWEEP_FROM_HZ, 0.7, e->rate);
    }
}

tTaEngine * ta_create(double rate) {
    tTaEngine * e    = (tTaEngine *)calloc(1, sizeof(tTaEngine));

    if (e == NULL) {
        return NULL;
    }
    uint32_t    ring = power_of_two((HIT_SECONDS + 0.05) * rate);
    uint32_t    echo = power_of_two(THROW_SECONDS * rate);
    bool        made = true;

    e->rate      = rate;
    e->at1k      = 1.0 - exp(-2.0 * M_PI * 1000.0 / rate);
    e->at180     = 1.0 - exp(-2.0 * M_PI * 180.0 / rate);
    e->at4500    = 1.0 - exp(-2.0 * M_PI * 4500.0 / rate);
    e->ringMask  = ring - 1u;
    e->echoMask  = echo - 1u;
    e->hitSize   = (uint32_t)(HIT_SECONDS * rate);
    e->sliceSize = (uint32_t)(0.5 * rate * 60.0 / SLOWEST_BPM) + 8u;
    e->noise[0]  = 0x2545F491u;
    e->noise[1]  = 0x9E3779B9u;

    for (int side = 0; side < 2; side++) {
        e->ring[side]  = (float *)calloc(ring, sizeof(float));
        e->echo[side]  = (float *)calloc(echo, sizeof(float));
        e->hit[side]   = (float *)calloc(e->hitSize, sizeof(float));
        e->slice[side] = (float *)calloc(e->sliceSize, sizeof(float));
        made           = made && (e->ring[side] != NULL) && (e->echo[side] != NULL) && (e->hit[side] != NULL) && (e->slice[side] != NULL);
    }

    if (!made) {
        ta_destroy(e);
        return NULL;
    }
    ta_reset(e);
    return e;
}

void ta_destroy(tTaEngine * e) {
    if (e == NULL) {
        return;
    }

    for (int side = 0; side < 2; side++) {
        free(e->ring[side]);
        free(e->echo[side]);
        free(e->hit[side]);
        free(e->slice[side]);
    }

    free(e);
}
