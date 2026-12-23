/*
 * Turnaround - offline checks of the engine: ./tools/do-test.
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
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "taEngine.h"

#define RATE     (48000.0)
#define TEMPO    (120.0)
#define FPB      ((int)(RATE * 60.0 / TEMPO))
#define ALL      ((1u << eTaKindCount) - 1u)

static int failures = 0;

static void check(bool ok, const char * what) {
    printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
    failures += ok ? 0 : 1;
}

static tTaPhrase phrase_of(uint32_t kinds) {
    return (tTaPhrase){
        4, 0, 1.0, eTaLengthBar, 1, 0, kinds
    };
}

static tTaSound sound_of(int role) {
    return (tTaSound){
        role, 2000.0, 0.0, 0.75, 0.55, 0.5, 0.5, 1.0, 1.0
    };
}

typedef struct {
    float * l;
    float * r;
    int     frames;
} tSong;

// 4 bars and one more: a drum on every beat, a tone, or silence
static tSong song_of(char what, int beats) {
    tSong s = {calloc((size_t)(beats * FPB), sizeof(float)), calloc((size_t)(beats * FPB), sizeof(float)), beats * FPB};

    for (int i = 0; i < s.frames; i++) {
        double t = i / RATE;
        double v = 0.0;

        if (what == 'd') {
            double into = fmod(t, 60.0 / TEMPO);

            v = 0.7 * exp(-into * 25.0) * sin(2.0 * M_PI * 3000.0 * into);
        } else if (what == 't') {
            v = 0.5 * sin(2.0 * M_PI * 100.0 * t);
        } else if (what == 'n') {
            v = 0.4 * ((rand() / (double)RAND_MAX) - 0.5);
        }
        s.l[i] = (float)v;
        s.r[i] = (float)(0.9 * v);
    }

    return s;
}

static void song_free(tSong s) {
    free(s.l);
    free(s.r);
}

// loopBeats: 0, or where the song jumps back to its start; block: 0 for sizes that keep changing
static tSong play(tSong in, tTaPhrase phrase, tTaSound sound, int block, int loopBeats) {
    tTaEngine * e   = ta_create(RATE);
    tSong       out = {calloc((size_t)in.frames, sizeof(float)), calloc((size_t)in.frames, sizeof(float)), in.frames};

    srand(1);

    for (int at = 0; at < in.frames;) {
        int      n     = (block > 0) ? block : (1 + (rand() % 700));

        n   = (n > (in.frames - at)) ? (in.frames - at) : n;
        double   beat  = (double)at / FPB;
        tTaClock clock = {true, (loopBeats > 0) ? fmod(beat, loopBeats) : beat, TEMPO, 4.0};

        ta_process(e, &phrase, &sound, &clock, in.l + at, in.r + at, out.l + at, out.r + at, (uint32_t)n);
        at += n;
    }

    ta_destroy(e);
    return out;
}

static double peak(const float * d, double fromBeat, double toBeat) {
    double most = 0.0;

    for (int i = (int)(fromBeat * FPB); i < (int)(toBeat * FPB); i++) {
        most = fmax(most, fabs(d[i]));
    }

    return most;
}

static double worst_difference(const float * a, const float * b, double fromBeat, double toBeat) {
    double most = 0.0;

    for (int i = (int)(fromBeat * FPB); i < (int)(toBeat * FPB); i++) {
        most = fmax(most, fabs((double)a[i] - b[i]));
    }

    return most;
}

static double steepest(const float * d, double fromBeat, double toBeat) {
    double most = 0.0;

    for (int i = (int)(fromBeat * FPB) + 1; i < (int)(toBeat * FPB); i++) {
        most = fmax(most, fabs((double)d[i] - d[i - 1]));
    }

    return most;
}

static void plan_checks(void) {
    bool twice = false, clashes = false, unknown = false, same = true, longer = false;
    int  count[eTaKindCount] = {0};
    int  some                = 0;

    for (int variation = 0; variation < 50; variation++) {
        uint32_t before = 0;

        for (int n = 0; n < 180; n++) {
            tTaPhrase one   = {16, 0, 1.0, eTaLengthVaries, 1, variation, ALL};
            tTaPhrase three = {16, 0, 1.0, eTaLengthVaries, 3, variation, ALL & ~(1u << eTaThrow)};
            tTaPhrase half  = {16, 0, 0.5, eTaLengthBar, 1, variation, ALL};
            tTaPlan   a, b, c;

            ta_plan(&one, n, 4.0, &a);
            ta_plan(&one, n, 4.0, &b);
            same    = same && (memcmp(&a, &b, sizeof(a)) == 0);
            twice   = twice || (a.kinds == before);
            before  = a.kinds;

            for (int k = 0; k < eTaKindCount; k++) {
                count[k] += ((a.kinds >> k) & 1u) ? 1 : 0;
            }

            ta_plan(&three, n, 4.0, &c);
            unknown = unknown || ((c.kinds & (1u << eTaThrow)) != 0u);
            clashes = clashes || (((c.kinds >> eTaLowOut) & 1u) && (((c.kinds >> eTaKickOut) & 1u) || ((c.kinds >> eTaBassOut) & 1u)))
                      || (((c.kinds >> eTaStop) & 1u) && (((c.kinds >> eTaRoll) & 1u) || ((c.kinds >> eTaStutter) & 1u)));
            longer  = longer || (c.beats > 8.0) || (c.beats < 2.0) || (__builtin_popcount(c.kinds) > 3);
            ta_plan(&half, n, 4.0, &c);
            some   += c.fill ? 1 : 0;
        }
    }

    check(same, "the same bar gives the same fill");
    check(!twice, "no kind twice running");
    check(!clashes, "no two kinds that undo each other");
    check(!unknown, "a kind switched off is never drawn");
    check(!longer, "lengths and layers stay within what was asked");
    check((count[0] == 1000) && (count[eTaStop] == 1000), "every kind gets its turn");
    check(abs(some - 4500) < 200, "half a chance is half the phrases");
    tTaPhrase two = {16, 0, 1.0, eTaLengthBar, 1, 3, 3u};
    tTaPlan   a, b;

    ta_plan(&two, 6, 4.0, &a);
    ta_plan(&two, 7, 4.0, &b);
    check(a.kinds != b.kinds, "two kinds take turns");
    two.bars   = 4;
    two.length = eTaLengthTwoBars;
    ta_plan(&two, 0, 7.0 / 2.0, &a);
    check(fabs(a.beats - 7.0) < 1e-9, "two bars of 7/8");
}

static void sound_checks(void) {
    tSong drum = song_of('d', 24), tone = song_of('t', 24), noise = song_of('n', 24), none = song_of(' ', 24);
    char  line[160];

    for (int role = 0; role < eTaRoleCount; role++) {
        tSong out = play(noise, phrase_of(ALL & ~(1u << eTaThrow) & ~(1u << eTaRiser)), sound_of(role), 0, 0);

        snprintf(line, sizeof(line), "role %d leaves the rest of the phrase alone", role);
        check(worst_difference(out.l, noise.l, 0.0, 11.9) == 0.0, line);
        song_free(out);
    }

    tSong out  = play(drum, phrase_of(1u << eTaKickOut), sound_of(eTaRoleKick), 512, 0);

    check(peak(out.l, 12.0, 15.98) == 0.0, "kick out: silent for the bar");
    check(worst_difference(out.l, drum.l, 16.0, 24.0) == 0.0, "kick out: whole again from the line's first sample");
    song_free(out);

    out = play(drum, phrase_of(1u << eTaBassOut), sound_of(eTaRoleKick), 512, 0);
    check(worst_difference(out.l, drum.l, 0.0, 24.0) == 0.0, "bass out: not the kick's business");
    song_free(out);

    out = play(drum, phrase_of(1u << eTaRoll), sound_of(eTaRoleSnare), 512, 0);
    int   hits = 0;

    for (int i = 0; i < 128; i++) {     // a thirty-second is an eighth of a beat
        double from = 12.0 + (i / 32.0);
        double here = peak(out.l, from, from + (1.0 / 32.0));
        double last = peak(out.l, from - (1.0 / 32.0), from);

        hits += (here > (1.5 * last)) ? 1 : 0;
    }

    printf("      %d hits\n", hits);
    check(hits == 16, "roll: 4 eighths, 4 sixteenths, 8 thirty-seconds");
    check(peak(out.l, 15.5, 15.9) > (1.7 * peak(out.l, 12.0, 12.4)), "roll: builds");
    check(worst_difference(out.l, drum.l, 16.0, 24.0) < 1e-6, "roll: gone on the line");
    song_free(out);

    out = play(noise, phrase_of(1u << eTaStutter), sound_of(eTaRoleDrums), 512, 0);
    check(worst_difference(out.l, noise.l, 12.0, 12.49) == 0.0, "stutter: starts as the part itself");
    check(worst_difference(out.l + (FPB / 2), out.l, 12.01, 12.48) < 1e-3, "stutter: then repeats it");
    check(worst_difference(out.l, noise.l, 16.0, 24.0) == 0.0, "stutter: over on the line");
    song_free(out);

    tSong looped = play(noise, phrase_of(1u << eTaStutter), sound_of(eTaRoleDrums), 512, 16);

    check(peak(looped.l, 12.6, 16.0) > 0.05, "stutter: in a loop too");
    song_free(looped);

    out = play(tone, phrase_of(1u << eTaSweep), sound_of(eTaRoleMusic), 512, 0);
    check(peak(out.l, 15.5, 15.95) < 0.02, "sweep: a low note is gone by the end");
    check(worst_difference(out.l, tone.l, 16.0, 24.0) < 1e-6, "sweep: back on the line");
    check(steepest(out.l, 11.0, 17.0) < 0.05, "sweep: no click");
    song_free(out);

    out = play(drum, phrase_of(1u << eTaLowOut), sound_of(eTaRoleDrums), 512, 0);
    check(peak(out.l, 12.0, 16.0) > (0.6 * peak(drum.l, 12.0, 16.0)), "low end out on a drum bus: the hats stay");
    song_free(out);
    out = play(tone, phrase_of(1u << eTaLowOut), sound_of(eTaRoleMix), 512, 0);
    check(peak(out.l, 13.0, 15.9) < (0.12 * peak(tone.l, 13.0, 15.9)), "low end out on a mix: 100 Hz is down 18 dB or more");
    song_free(out);

    out = play(drum, phrase_of(1u << eTaThrow), sound_of(eTaRoleMusic), 512, 0);
    check(worst_difference(out.l, drum.l, 0.0, 15.0) < 1e-6, "throw: nothing before the last beat");
    check(worst_difference(out.l, drum.l, 16.2, 18.0) > 0.03, "throw: rings over the line");
    song_free(out);

    out = play(none, phrase_of(1u << eTaRiser), sound_of(eTaRoleRiser), 512, 0);
    check((peak(out.l, 0.0, 12.0) == 0.0) && (peak(out.l, 12.5, 13.0) < peak(out.l, 14.0, 14.5)) && (peak(out.l, 14.0, 14.5) < peak(out.l, 15.5, 15.95)), "riser: rises");
    check(peak(out.l, 16.001, 24.0) == 0.0, "riser: cut on the line");
    song_free(out);

    out = play(noise, phrase_of(1u << eTaStop), sound_of(eTaRoleBass), 512, 0);
    check((peak(out.l, 15.0, 15.98) == 0.0) && (peak(out.l, 14.0, 14.9) > 0.1), "stop: the last beat only");
    song_free(out);

    // The answer does not hang on how the host cuts its blocks
    for (int role = 0; role < eTaRoleCount; role++) {
        tTaPhrase p = phrase_of(ALL);

        p.layers = 3;
        tSong     a = play(noise, p, sound_of(role), 64, 0);
        tSong     b = play(noise, p, sound_of(role), 0, 0);

        snprintf(line, sizeof(line), "role %d: any block size gives the same sound", role);
        check(worst_difference(a.l, b.l, 0.0, 24.0) < 2e-4, line);
        song_free(a);
        song_free(b);
    }

    song_free(drum);
    song_free(tone);
    song_free(noise);
    song_free(none);
}

// Copies that never speak to each other, over a looping song
static void agree_checks(void) {
    tTaEngine * a = ta_create(RATE), * b = ta_create(RATE);
    tTaPhrase   p        = {4, 0, 1.0, eTaLengthBar, 2, 5, ALL};
    tTaSound    kick = sound_of(eTaRoleKick), music = sound_of(eTaRoleMusic);
    float       l[512] = {0}, r[512] = {0};
    bool        agree    = true;
    uint32_t    first[6] = {0};
    int         changes  = 0;

    for (int i = 0; i < ((6 * 16 * FPB) / 512); i++) {
        tTaClock  c = {true, fmod((i * 512.0) / FPB, 16.0), TEMPO, 4.0};
        tTaStatus x, y;

        ta_process(a, &p, &kick, &c, l, r, l, r, 512);
        ta_process(b, &p, &music, &c, l, r, l, r, 512);
        ta_status(a, &x);
        ta_status(b, &y);
        agree                         = agree && (memcmp(&x.plan, &y.plan, sizeof(x.plan)) == 0);
        first[(i * 512) / (16 * FPB)] = x.plan.kinds;
    }

    for (int i = 1; i < 6; i++) {
        changes += (first[i] != first[i - 1]) ? 1 : 0;
    }

    check(agree, "two copies plan the same fill at every moment");
    check(changes == 5, "a loop of one phrase has another fill each time round");
    ta_destroy(a);
    ta_destroy(b);
}

static void odd_checks(void) {
    static const double rates[] = {44100.0, 96000.0, 192000.0};
    bool                sane    = true;

    for (int r = 0; r < 3; r++) {
        for (int role = 0; role < eTaRoleCount; role++) {
            tTaEngine * e = ta_create(rates[r]);
            tTaPhrase   p = {4, 1, 1.0, eTaLengthVaries, 3, role, ALL};
            tTaSound    s = sound_of(role);
            float       l[333], o[333], q[333];

            s.throwFeedback = 0.9;
            s.rollRise      = 12.0;
            s.riserTimes    = 8.0;
            srand(3);

            for (int i = 0; i < 6000; i++) {
                tTaClock c = {(i % 700) > 3, (rand() % 40 == 0) ? (rand() % 64) : (i * 0.02), 20.0 + (rand() % 280), (i % 2) ? 4.0 : 3.5};

                for (int k = 0; k < 333; k++) {
                    l[k] = (float)((rand() / (double)RAND_MAX) - 0.5);
                }

                ta_process(e, &p, &s, &c, l, (i % 5) ? l : NULL, o, (i % 5) ? q : NULL, 333);

                for (int k = 0; k < 333; k++) {
                    sane = sane && isfinite(o[k]) && (fabsf(o[k]) < 8.0f);
                }
            }

            ta_destroy(e);
        }
    }

    check(sane, "wild tempos, jumps, stops and rates stay finite and bounded");
}

int main(void) {
    plan_checks();
    sound_checks();
    agree_checks();
    odd_checks();
    printf("%s\n", (failures == 0) ? "all passed" : "FAILED");
    return (failures == 0) ? 0 : 1;
}
