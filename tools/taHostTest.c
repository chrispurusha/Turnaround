/*
 * Turnaround - the plug-in driven as a host drives it: linked copies, the MIDI port, the audio call.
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
#include <CoreMIDI/CoreMIDI.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "synthlibPlugin.h"

#define EVERY        (0)     // the ids taPlugin.c gives them
#define CHANCE       (2)
#define VARIATION    (5)
#define ROLE         (15)
#define LINK         (16)
#define MIDI_OUT     (24)

static int                         failures = 0;
static const tSynthLibPluginDesc * d;
static _Atomic int                 lastValue = -1, received = 0, topValue = 0;

static void check(bool ok, const char * what) {
    printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
    failures += ok ? 0 : 1;
}

static void heard(const MIDIPacketList * list, void * user, void * source) {
    (void)user;
    (void)source;
    const MIDIPacket * p = &list->packet[0];

    if ((p->length == 3) && (p->data[0] == 0xBF) && (p->data[1] == 20)) {
        lastValue = p->data[2];
        topValue  = (p->data[2] > topValue) ? p->data[2] : topValue;
        received++;
    }
}

static void render(void * inst, double beat, int frames) {
    static float       l[4096], r[4096];
    float *            io[2] = {l, r};
    tSynthLibTransport t     = {.valid = true, .playing = true, .tempoValid = true, .tempo = 120.0, .musicTimeValid = true, .projectTimeMusic = beat, .timeSigValid = true, .timeSigNumerator = 4, .timeSigDenominator = 4};

    d->cb.process(inst, (const float *const *)io, 2, io, 2, (uint32_t)frames, &t);
}

int main(void) {
    d = &synthlib_plugin_variants()->variants[0];
    void *          a = d->cb.create(d), * b = d->cb.create(d);

    usleep(700000);
    d->cb.setParam(a, EVERY, 1.0);
    usleep(60000);
    check(d->cb.getParam(b, EVERY) == 1.0, "a change reaches the other copy");
    d->cb.setParam(a, ROLE, 0.5);
    usleep(60000);
    check(d->cb.getParam(b, ROLE) == 0.0, "the track stays its own");

    for (int i = 0; i <= 60; i++) {      // a drag, with the host handing the follower old values late
        d->cb.setParam(a, CHANCE, i / 60.0);
        usleep(5000);
        d->cb.setParam(b, CHANCE, (i > 5) ? ((i - 5) / 60.0) : 0.0);
    }

    d->cb.setParam(b, CHANCE, 1.0);
    usleep(60000);
    check((d->cb.getParam(a, CHANCE) == 1.0) && (d->cb.getParam(b, CHANCE) == 1.0), "a drag is not pulled back by its follower");

    void *          c        = d->cb.create(d);

    usleep(700000);
    check(d->cb.getParam(c, EVERY) == 1.0, "a new copy takes the set's phrase");
    void *          saved    = d->cb.create(d);

    d->cb.setState(saved, "TRN1", 4);
    usleep(700000);
    check(d->cb.getParam(saved, EVERY) != 1.0, "a copy with a saved state keeps its own");
    d->cb.setParam(b, LINK, 0.0);
    d->cb.setParam(a, VARIATION, 0.25);
    usleep(60000);
    check((d->cb.getParam(b, VARIATION) == 0.0) && (d->cb.getParam(c, VARIATION) == 0.25), "a copy with Link off is left alone");

    // The riser's port
    MIDIClientRef   client;
    MIDIPortRef     port;
    char            name[64] = "";
    MIDIEndpointRef source   = 0;

    d->cb.setParam(a, ROLE, 1.0);        // Riser
    d->cb.setParam(a, EVERY, 0.0);       // 4 bars

    for (int k = 0; k < 9; k++) {
        d->cb.setParam(a, (uint32_t)(6 + k), (k == 7) ? 1.0 : 0.0);
    }

    d->cb.setParam(a, MIDI_OUT, 1.0);
    usleep(300000);
    MIDIClientCreate(CFSTR("taHostTest"), NULL, NULL, &client);
    MIDIInputPortCreate(client, CFSTR("in"), heard, NULL, &port);

    for (ItemCount i = 0; i < MIDIGetNumberOfSources(); i++) {
        CFStringRef s = NULL;

        MIDIObjectGetStringProperty(MIDIGetSource(i), kMIDIPropertyName, &s);

        if ((s != NULL) && CFStringGetCString(s, name, sizeof(name), kCFStringEncodingUTF8) && (strcmp(name, "Turnaround") == 0)) {
            source = MIDIGetSource(i);
        }
    }

    check(source != 0, "a port called Turnaround");
    MIDIPortConnectSource(port, source, NULL);

    for (int i = 0; i < 100; i++) {      // bars 3 to 5
        render(a, 8.0 + (i * 0.1), 2400);
        usleep(12000);
    }

    printf("      %d values, up to %d, ending at %d\n", received, topValue, lastValue);
    check((received > 30) && (topValue > 120) && (lastValue == 0), "the rise goes out as CC 20, and back to 0 on the line");
    d->cb.destroy(a);
    d->cb.destroy(b);
    d->cb.destroy(c);
    d->cb.destroy(saved);

    for (int i = 0; i < 200; i++) {
        void * x = d->cb.create(d), * y = d->cb.create(d);

        d->cb.setParam(x, EVERY, 0.0);
        d->cb.destroy(x);
        d->cb.destroy(y);
    }

    check(true, "copies come and go");

    for (uint32_t id = 0; id < d->numParams; id++) {
        char text[64] = "";

        if (!d->cb.paramText(d, NULL, id, d->params[id].defaultNormalized, text, sizeof(text))) {
            snprintf(text, sizeof(text), "(number)");
        }
        printf("      %2u %-18s %s\n", id, d->params[id].title, text);
    }

    printf("%s\n", (failures == 0) ? "all passed" : "FAILED");
    return (failures == 0) ? 0 : 1;
}
