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

#include <pthread.h>
#include <time.h>
#include <unistd.h>

#include "synthlibPlugin.h"
#include "synthlibLog.h"
#include "taSet.h"

#if defined (__APPLE__)
#include <CoreMIDI/CoreMIDI.h>
#endif

#define MEMBERS          (256)
#define POLL_US          (10000)
#define SETTLE_S         (0.5)    // notes §2: a saved state has arrived by then
#define QUIET_S          (1.0)    // notes §1
#define RISER_CHANNEL    (15)     // MIDI channel 16

static pthread_mutex_t  gLock = PTHREAD_MUTEX_INITIALIZER;
static tTaMember *      gMember[MEMBERS];
static int              gCount;
static pthread_t        gWorker;
static bool             gRunning;
static atomic_bool      gStop;
static _Atomic uint32_t gPlays;

static double now(void) {
    struct timespec t;

    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec + ((double)t.tv_nsec * 1e-9);
}

// ---- The riser as a MIDI controller. notes §3 -----------------------------------------------------------------

#if defined (__APPLE__)
static MIDIClientRef    gClient;
static MIDIEndpointRef  gSource;

static void send_controller(int controller, int value) {
    if (gSource == 0) {
        if (  (MIDIClientCreate(CFSTR("Turnaround"), NULL, NULL, &gClient) != noErr)
           || (MIDISourceCreate(gClient, CFSTR("Turnaround"), &gSource) != noErr)) {
            synthlib_log_line("Turnaround: no MIDI source");
            return;
        }
    }
    const Byte     bytes[3] = {(Byte)(0xB0 | RISER_CHANNEL), (Byte)controller, (Byte)value};
    MIDIPacketList list;
    MIDIPacket *   packet   = MIDIPacketListInit(&list);

    MIDIPacketListAdd(&list, sizeof(list), packet, 0, sizeof(bytes), bytes);
    MIDIReceived(gSource, &list);
}

// The port is there as soon as a copy is told to send, so the host can be set up before a riser plays
static void send_risers(void) {
    for (int i = 0; i < gCount; i++) {
        tTaMember * m          = gMember[i];
        int         controller = atomic_load(&m->controller);
        int         value      = atomic_load(&m->riser);

        if (controller < 0) {
            m->sent = -1;
        } else if (value != m->sent) {
            send_controller(controller, value);
            m->sent = value;
        }
    }
}

static void close_port(void) {
    if (gClient != 0) {
        MIDIClientDispose(gClient);
    }
    gClient = 0;
    gSource = 0;
}

#else

static void send_risers(void) {
}

static void close_port(void) {
}

#endif

// ---- One phrase for every linked copy. notes §1 ---------------------------------------------------------------

static void give(tTaMember * to, uint32_t id, double value, double at) {
    if (atomic_exchange(&to->value[id], value) != value) {
        to->quietUntil[id] = at + QUIET_S;
        synthlib_plugin_param_edited(to->inst, id, value);
    }
}

static void share(double at) {
    uint32_t plays = 0;

    for (int i = 0; i < gCount; i++) {
        tTaMember * m     = gMember[i];

        plays |= atomic_load(&m->plays);

        // A new copy takes the phrase the others are playing. notes §2
        if (!m->joined && ((at - m->born) > SETTLE_S)) {
            m->joined = true;

            for (int k = 0; !atomic_load(&m->restored) && atomic_load(&m->linked) && (k < gCount); k++) {
                if ((k != i) && gMember[k]->joined && atomic_load(&gMember[k]->linked)) {
                    for (uint32_t id = 0; id < m->shared; id++) {
                        give(m, id, atomic_load(&gMember[k]->value[id]), at);
                    }

                    break;
                }
            }
        }
        uint32_t    moved = atomic_exchange(&m->moved, 0u);

        for (uint32_t id = 0; (moved != 0u) && atomic_load(&m->linked) && (id < m->shared); id++) {
            if (((moved & (1u << id)) == 0u) || (at < m->quietUntil[id])) {
                continue;
            }

            for (int k = 0; k < gCount; k++) {
                if ((k != i) && atomic_load(&gMember[k]->linked)) {
                    give(gMember[k], id, atomic_load(&m->value[id]), at);
                }
            }
        }
    }

    atomic_store(&gPlays, plays);
}

static void * work(void * arg) {
    (void)arg;
#if defined (__APPLE__)
    pthread_setname_np("Turnaround set");
#endif

    while (!atomic_load(&gStop)) {
        pthread_mutex_lock(&gLock);
        share(now());
        send_risers();
        pthread_mutex_unlock(&gLock);
        usleep(POLL_US);
    }
    return NULL;
}

void ta_set_join(tTaMember * member) {
    member->born   = now();
    member->joined = false;
    member->sent   = -1;
    pthread_mutex_lock(&gLock);

    if (gCount < MEMBERS) {
        gMember[gCount++] = member;
    }

    if (!gRunning) {
        atomic_store(&gStop, false);
        gRunning = (pthread_create(&gWorker, NULL, work, NULL) == 0);
    }
    pthread_mutex_unlock(&gLock);
}

void ta_set_leave(tTaMember * member) {
    pthread_t worker;
    bool      last = false;

    pthread_mutex_lock(&gLock);

    for (int i = 0; i < gCount; i++) {
        if (gMember[i] == member) {
            gMember[i] = gMember[--gCount];
            break;
        }
    }

    if ((gCount == 0) && gRunning) {
        last     = true;
        worker   = gWorker;
        gRunning = false;
        atomic_store(&gStop, true);
    }
    pthread_mutex_unlock(&gLock);

    if (last) {
        pthread_join(worker, NULL);
        pthread_mutex_lock(&gLock);

        if (!gRunning) {
            close_port();
        }
        pthread_mutex_unlock(&gLock);
    }
}

uint32_t ta_set_plays(void) {
    return atomic_load(&gPlays);
}
