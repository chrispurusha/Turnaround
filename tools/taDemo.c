/*
 * Turnaround - a listening clip: every kind of fill in turn, over parts made here. taDemo out.wav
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
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include "taEngine.h"

#define RATE      (48000)
#define TEMPO     (126.0)
#define PARTS     (5)
#define PHRASE    (16)           // beats
#define BLOCK     (256)

static double noise(void) {
    return (2.0 * rand() / RAND_MAX) - 1.0;
}

// One sample of one part at a time in beats
static double part(int which, double beat, double t) {
    static double low  = 0.0;
    static double hats = 0.0;
    double        secs = 60.0 / TEMPO;
    double        on   = fmod(beat, 1.0) * secs;

    switch (which) {
        case 0:
            return 0.8 * exp(-on * 7.0) * sin(2.0 * M_PI * ((48.0 * on) + (5.0 * (1.0 - exp(-on * 30.0)))));

        case 1:
        {
            double into = fmod(beat + 0.5, 1.0) * secs;
            double hz   = 55.0 * ((fmod(beat, 16.0) >= 12.0) ? 1.189 : 1.0);

            return 0.35 * exp(-into * 5.0) * (sin(2.0 * M_PI * hz * t) + (0.4 * sin(4.0 * M_PI * hz * t)));
        }
        case 2:
        {
            double into = fmod(beat + 1.0, 2.0) * secs;

            low += (noise() - low) * 0.5;
            return 0.4 * exp(-into * 18.0) * (low + (0.7 * sin(2.0 * M_PI * 190.0 * into)));
        }
        case 3:
        {
            double into = fmod(beat + 0.5, 1.0) * secs;
            double n    = noise();
            double high = n - hats;

            hats = n;
            return 0.12 * high * (exp(-into * 25.0) + (0.4 * exp(-fmod(beat, 0.25) * secs * 60.0)));
        }
        default:
        {
            static const double chord[] = {220.0, 261.63, 329.63, 392.0};
            double              into    = fmod(beat + 0.25, 0.75) * secs;
            double              sum     = 0.0;

            for (int i = 0; i < 4; i++) {
                sum += (2.0 * fmod(chord[i] * t, 1.0)) - 1.0;
            }

            return 0.05 * sum * exp(-into * 6.0);
        }
    }
}

int main(int argc, char ** argv) {
    static const int role[PARTS] = {eTaRoleKick, eTaRoleBass, eTaRoleSnare, eTaRoleDrums, eTaRoleMusic};
    tTaEngine *      copy[PARTS + 1];
    int              total       = (int)(((eTaKindCount * PHRASE) + 4) * RATE * 60.0 / TEMPO);
    FILE *           f           = (argc == 2) ? fopen(argv[1], "wb") : NULL;
    uint32_t         bytes       = (uint32_t)total * 4u;
    uint32_t         word[]      = {0x46464952u, 36u + bytes, 0x45564157u, 0x20746D66u, 16u, 0x00020001u, RATE, RATE * 4u, 0x00100004u, 0x61746164u, bytes};

    if (f == NULL) {
        fprintf(stderr, "usage: taDemo out.wav\n");
        return 2;
    }
    fwrite(word, 4, 11, f);

    for (int c = 0; c <= PARTS; c++) {
        copy[c] = ta_create(RATE);
    }

    for (int at = 0; at < total; at += BLOCK) {
        float     sum[2][BLOCK] = {{0.0f}};
        double    beat          = at * TEMPO / (60.0 * RATE);
        int       kind          = (int)(beat / PHRASE);
        // One kind for each phrase, in the order of tTaKind
        tTaPhrase phrase        = {4, 0, 1.0, eTaLengthBar, 1, 0, (kind < eTaKindCount) ? (1u << kind) : 0u};
        tTaClock  clock         = {true, beat, TEMPO, 4.0};

        for (int c = 0; c <= PARTS; c++) {
            float    l[BLOCK] = {0.0f}, r[BLOCK] = {0.0f};
            tTaSound sound = {(c < PARTS) ? role[c] : eTaRoleRiser, 2650.0, 3.0, 0.75, 0.6, 0.8, 0.25, 2.0, 1.0};

            for (int i = 0; (c < PARTS) && (i < BLOCK); i++) {
                l[i] = r[i] = (float)part(c, beat + (i * TEMPO / (60.0 * RATE)), (double)(at + i) / RATE);
            }

            ta_process(copy[c], &phrase, &sound, &clock, l, r, l, r, BLOCK);

            for (int i = 0; i < BLOCK; i++) {
                sum[0][i] += l[i];
                sum[1][i] += r[i];
            }
        }

        for (int i = 0; (i < BLOCK) && ((at + i) < total); i++) {
            for (int side = 0; side < 2; side++) {
                int16_t v = (int16_t)lrint(32000.0 * tanh(0.8 * sum[side][i]));

                fwrite(&v, 2, 1, f);
            }
        }
    }

    for (int c = 0; c <= PARTS; c++) {
        ta_destroy(copy[c]);
    }

    fclose(f);
    return 0;
}
