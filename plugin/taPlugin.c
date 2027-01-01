/*
 * Turnaround - random fills at the end of a phrase, as an effect plug-in.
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
// Notes: Docs/code-notes/taPlugin.md - "// notes §k" refers there.

#include <math.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "synthlibPlugin.h"
#include "synthlibDefs.h"
#include "synthlibPanelView.h"
#include "synthlibPanelUi.h"
#include "tooltip.h"
#include "taEngine.h"
#include "taHelp.h"
#include "taMenu.h"
#include "taSet.h"

#ifndef TA_VERSION_STRING
#define TA_VERSION_STRING    "0.0.0"
#endif
#ifndef TA_AU_VERSION
#define TA_AU_VERSION        (0)
#endif

#define START_RATE           (48000.0)
#define CHUNK                (512)
#define RISER_OFF_DB         (-60.0)
#define DEFAULT_TEMPO        (120.0)

static const uint8_t gProcessorUid[16]  = {0xFA, 0xAD, 0x88, 0xA2, 0x04, 0xDF, 0x42, 0xA6, 0x95, 0x63, 0xB9, 0xEC, 0xC7, 0x8D, 0x54, 0x77};
static const uint8_t gControllerUid[16] = {0x78, 0x82, 0x3E, 0x62, 0x08, 0x12, 0x4F, 0x92, 0xA2, 0x3F, 0xA4, 0x59, 0x9D, 0xB1, 0xCB, 0x1B};

// ---- Parameters - ids are saved in projects and never change; new ones go at the end ---------------------------

enum {
    // Shared by every linked copy
    kEvery = 0,
    kOffset,
    kChance,
    kLength,
    kLayers,
    kVariation,
    kKinds,                                 // one per tTaKind
    kSharedCount = kKinds + eTaKindCount,
    // This copy's own
    kRole        = kSharedCount,
    kLink,
    kSweepTop,
    kRollRise,
    kThrowTime,
    kThrowFeedback,
    kThrowLevel,
    kRiserLevel,
    kRiserLength,
    kRiserMidi,
    kRiserController,
    kOutput,
    kParamCount
};

static const char *         kRoleName[eTaRoleRiser + 1] = {"Full Mix", "Kick", "Bass", "Snare", "Drums", "Music", "Riser"};
static const char *         kEveryName[]                = {"4 bars", "8 bars", "16 bars", "32 bars"};
static const int            kEveryBars[]                = {4, 8, 16, 32};
static const char *         kLengthName[eTaLengthCount] = {"1 beat", "Half bar", "1 bar", "2 bars", "Varies"};
static const char *         kThrowName[]                = {"1/8", "1/8 dotted", "1/4", "1/4 dotted"};
static const double         kThrowBeats[]               = {0.5, 0.75, 1.0, 1.5};
static const char *         kTimesName[]                = {"The fill", "2 x fill", "4 x fill", "8 x fill"};
static const double         kTimes[]                    = {1.0, 2.0, 4.0, 8.0};
static const char *         kOnOffName[]                = {"OFF", "ON"};
static const char *         kKindName[eTaKindCount]     = {"Kick Out", "Bass Out", "Low End Out", "Snare Roll", "Stutter", "Filter Sweep", "Echo Throw", "Riser", "Full Stop"};

#define NONE    SYNTHLIB_MIDI_NONE
#define LIST(id, title, shortTitle, last, at)          {id, title, shortTitle, eSynthLibUnitIndexed, 0.0, last, (double)(at) / (last), last, NONE, SYNTHLIB_PARAM_LIST}
#define STEPS(id, title, shortTitle, low, high, at)    {id, title, shortTitle, eSynthLibUnitGeneric, low, high, (double)((at) - (low)) / ((high) - (low)), (high) - (low), NONE, 0}
#define KIND(kind, title)                              {kKinds + (kind), title, title, eSynthLibUnitIndexed, 0.0, 1.0, 1.0, 1, NONE, SYNTHLIB_PARAM_LIST}

static const tSynthLibParam gParams[kParamCount]        = {
    LIST(kEvery,            "Every",            "Every",                          3,            2),
    STEPS(kOffset,          "Offset",           "Offset",                         0,            31,    0),
    {kChance,               "Chance",           "Chance",     eSynthLibUnitPercent,            0.0, 100.0,         1.0, 100, NONE,                   0},
    LIST(kLength,           "Length",           "Length",                         4, eTaLengthBar),
    STEPS(kLayers,          "Layers",           "Layers",                         1,             4,    2),
    STEPS(kVariation,       "Variation",        "Variation",                      0,            99,    0),
    KIND(eTaKickOut,        "Kick Out"),
    KIND(eTaBassOut,        "Bass Out"),
    KIND(eTaLowOut,         "Low End Out"),
    KIND(eTaRoll,           "Snare Roll"),
    KIND(eTaStutter,        "Stutter"),
    KIND(eTaSweep,          "Filter Sweep"),
    KIND(eTaThrow,          "Echo Throw"),
    KIND(eTaRiser,          "Riser"),
    KIND(eTaStop,           "Full Stop"),
    LIST(kRole,             "Track",            "Track",      eTaRoleRiser,          eTaRoleMix),
    {kLink,                 "Link",             "Link",       eSynthLibUnitIndexed,            0.0,   1.0,         1.0,   1, NONE, SYNTHLIB_PARAM_LIST},
    {kSweepTop,             "Sweep Top",        "Top",        eSynthLibUnitHertz,              0.0, 100.0,        0.70, 100, NONE,                   0},
    STEPS(kRollRise,        "Roll Rise",        "Rise",                           0,            12,    0),
    LIST(kThrowTime,        "Throw Time",       "Time",                           3,            1),
    {kThrowFeedback,        "Throw Feedback",   "Feedback",   eSynthLibUnitPercent,            0.0,  90.0, 55.0 / 90.0,  90, NONE,                   0},
    {kThrowLevel,           "Throw Level",      "Level",      eSynthLibUnitDecibels,         -30.0,   6.0, 26.0 / 36.0,  72, NONE,                   0},
    {kRiserLevel,           "Riser Level",      "Level",      eSynthLibUnitDecibels, RISER_OFF_DB,    0.0, 48.0 / 60.0, 120, NONE,                   0},
    LIST(kRiserLength,      "Riser Length",     "Length",                         3,            1),
    {kRiserMidi,            "Riser MIDI Out",   "MIDI Out",   eSynthLibUnitIndexed,            0.0,   1.0,         0.0,   1, NONE, SYNTHLIB_PARAM_LIST},
    STEPS(kRiserController, "Riser Controller", "Controller",                     1,           119,   20),
    {kOutput,               "Output",           "Output",     eSynthLibUnitDecibels,         -24.0,  12.0, 24.0 / 36.0,  72, NONE,                   0},
};

// Sweep Top's hundred steps, 200 Hz to 8 kHz
static double sweep_hz(double normalized) {
    return 200.0 * pow(40.0, normalized);
}

// ---- One copy ---------------------------------------------------------------------------------------------------

typedef struct {
    tTaEngine *      engine;
    double           rate;
    _Atomic double   value[kParamCount];
    tTaMember        member;
    // What the panel shows, written by the audio thread. notes §2
    _Atomic bool     playing;
    _Atomic bool     fill;
    _Atomic uint32_t kinds;
    _Atomic float    at, fillFrom, barsToFill;
} tTurnaround;

static double plain(const tTurnaround * t, uint32_t id) {
    return gParams[id].plainMin + (atomic_load(&t->value[id]) * (gParams[id].plainMax - gParams[id].plainMin));
}

static int step_of(const tTurnaround * t, uint32_t id) {
    return (int)lround(plain(t, id));
}

static double gain_of(double db) {
    return pow(10.0, db / 20.0);
}

static void tell_set(tTurnaround * t) {
    atomic_store(&t->member.linked, step_of(t, kLink) == 1);
    atomic_store(&t->member.plays, ta_role_kinds(step_of(t, kRole)));
    atomic_store(&t->member.controller, (step_of(t, kRiserMidi) == 1) ? step_of(t, kRiserController) : -1);
}

static void * ta_plugin_create(const tSynthLibPluginDesc * desc) {
    tTurnaround * t = (tTurnaround *)calloc(1, sizeof(tTurnaround));

    (void)desc;

    if (t == NULL) {
        return NULL;
    }
    synthlib_panel_ui_prefs_init("Turnaround");
    t->rate          = START_RATE;
    t->engine        = ta_create(START_RATE);

    if (t->engine == NULL) {
        free(t);
        return NULL;
    }

    for (uint32_t id = 0; id < kParamCount; id++) {
        atomic_store(&t->value[id], gParams[id].defaultNormalized);
    }

    _Static_assert(kSharedCount <= TA_SET_SHARED_MAX, "a bit for every shared parameter");
    t->member.inst   = t;
    t->member.value  = t->value;
    t->member.shared = kSharedCount;
    tell_set(t);
    ta_set_join(&t->member);
    return t;
}

static void ta_plugin_destroy(void * inst) {
    tTurnaround * t = (tTurnaround *)inst;

    ta_set_leave(&t->member);
    ta_destroy(t->engine);
    free(t);
}

// The host never renders while it prepares
static void ta_plugin_prepare(void * inst, const tSynthLibSetup * setup) {
    tTurnaround * t = (tTurnaround *)inst;

    if (setup->sampleRate != t->rate) {
        tTaEngine * engine = ta_create(setup->sampleRate);

        if (engine != NULL) {
            ta_destroy(t->engine);
            t->engine = engine;
            t->rate   = setup->sampleRate;
        }
    }
    ta_reset(t->engine);
}

static void ta_plugin_reset(void * inst) {
    ta_reset(((tTurnaround *)inst)->engine);
}

// ---- Audio ------------------------------------------------------------------------------------------------------

static void ta_plugin_process(void * inst, const float *const * in, uint32_t numIn, float ** out, uint32_t numOut,
                              uint32_t frames, const tSynthLibTransport * transport) {
    static const float silence[CHUNK];
    tTurnaround *      t       = (tTurnaround *)inst;

    if ((out == NULL) || (numOut == 0u)) {
        return;
    }
    tTaPhrase          phrase  = {
        .bars      = kEveryBars[step_of(t,            kEvery)],
        .offset    = step_of(t,                       kOffset),
        .chance    = atomic_load(&t->value[kChance]),
        .length    = step_of(t,                       kLength),
        .layers    = step_of(t,                       kLayers),
        .variation = step_of(t,                       kVariation),
    };

    for (int kind = 0; kind < eTaKindCount; kind++) {
        phrase.kinds |= (step_of(t, kKinds + (uint32_t)kind) == 1) ? (1u << kind) : 0u;
    }

    double             riserDb = plain(t, kRiserLevel);
    tTaSound           sound   = {
        .role          = step_of(t,                                          kRole),
        .sweepHz       = sweep_hz(atomic_load(&t->value[kSweepTop])),
        .rollRise      = plain(t,                                            kRollRise),
        .throwBeats    = kThrowBeats[step_of(t,                              kThrowTime)],
        .throwFeedback = plain(t,                                            kThrowFeedback) / 100.0,
        .throwGain     = gain_of(plain(t,                                    kThrowLevel)),
        .riserGain     = (riserDb <= RISER_OFF_DB) ? 0.0 : gain_of(riserDb),
        .riserTimes    = kTimes[step_of(t,                                   kRiserLength)],
        .outGain       = gain_of(plain(t,                                    kOutput)),
    };
    bool               known   = (transport != NULL) && transport->valid && transport->musicTimeValid;
    tTaClock           clock   = {
        .playing     = known && transport->playing,
        .beat        = known ? transport->projectTimeMusic : 0.0,
        .tempo       = (known && transport->tempoValid) ? transport->tempo : DEFAULT_TEMPO,
        .beatsPerBar =                                                                 4.0,
    };

    if (known && transport->timeSigValid && (transport->timeSigNumerator > 0) && (transport->timeSigDenominator > 0)) {
        clock.beatsPerBar = (transport->timeSigNumerator * 4.0) / transport->timeSigDenominator;
    }
    double             start   = clock.beat;

    for (uint32_t done = 0; done < frames; done += CHUNK) {
        uint32_t      n     = ((frames - done) < CHUNK) ? (frames - done) : CHUNK;
        const float * left  = ((in != NULL) && (numIn > 0u) && (in[0] != NULL)) ? (in[0] + done) : silence;
        const float * right = ((in != NULL) && (numIn > 1u) && (in[1] != NULL)) ? (in[1] + done) : left;

        clock.beat = start + ((double)done * clock.tempo / (60.0 * t->rate));
        ta_process(t->engine, &phrase, &sound, &clock, left, right, out[0] + done, (numOut > 1u) ? (out[1] + done) : NULL, n);
    }

    tTaStatus          status;

    ta_status(t->engine, &status);
    atomic_store(&t->playing, status.playing);
    atomic_store(&t->fill, status.plan.fill);
    atomic_store(&t->kinds, status.plan.kinds);
    atomic_store(&t->at, (float)status.at);
    atomic_store(&t->fillFrom, (float)status.fillFrom);
    atomic_store(&t->barsToFill, (float)status.barsToFill);
    atomic_store(&t->member.riser, (int)lround(127.0 * status.riser));
}

// ---- Parameters -------------------------------------------------------------------------------------------------

static void ta_plugin_set_param(void * inst, uint32_t id, double normalized) {
    tTurnaround * t = (tTurnaround *)inst;

    if (id >= kParamCount) {
        return;
    }
    normalized = fmin(fmax(normalized, 0.0), 1.0);

    if (atomic_exchange(&t->value[id], normalized) == normalized) {
        return;
    }

    if (id < kSharedCount) {
        atomic_fetch_or(&t->member.moved, 1u << id);
    } else {
        tell_set(t);
    }
}

static double ta_plugin_get_param(void * inst, uint32_t id) {
    return (id < kParamCount) ? atomic_load(&((tTurnaround *)inst)->value[id]) : 0.0;
}

static bool dial_text(uint32_t id, double normalized, char * out, size_t len) {
    double at = gParams[id].plainMin + (normalized * (gParams[id].plainMax - gParams[id].plainMin));
    double hz = sweep_hz(normalized);

    switch (id) {
        case kSweepTop:
            snprintf(out, len, (hz >= 1000.0) ? "%.2f kHz" : "%.0f Hz", (hz >= 1000.0) ? (hz / 1000.0) : hz);
            return true;

        case kOffset:
            snprintf(out, len, "%.0f %s", at, (lround(at) == 1) ? "bar" : "bars");
            return true;

        case kRollRise:
            snprintf(out, len, "%.0f st", at);
            return true;

        case kRiserLevel:

            if (at <= RISER_OFF_DB) {
                snprintf(out, len, "Off");
                return true;
            }
            snprintf(out, len, "%.1f dB", at);
            return true;

        case kChance:
        case kThrowFeedback:
            snprintf(out, len, "%.0f%%", at);
            return true;

        case kThrowLevel:
        case kOutput:
            snprintf(out, len, "%+.1f dB", (rint(at * 10.0) / 10.0) + 0.0);   // never -0.0
            return true;

        case kRiserController:
            snprintf(out, len, "CC %.0f", at);
            return true;

        default:
            return false;
    }
}

static const tSynthLibPage kPage;

static bool ta_plugin_param_text(const tSynthLibPluginDesc * desc, void * inst, uint32_t id, double normalized, char * out, size_t len) {
    (void)desc;
    (void)inst;
    return (id < kParamCount) && (synthlib_panel_value_name(&kPage, 1, id, normalized, out, len) || dial_text(id, normalized, out, len));
}

// The wrapper saves the parameters; these four bytes say the state is Turnaround's
#define STATE_MAGIC    "TRN1"

static size_t ta_plugin_get_state(void * inst, void * out, size_t len) {
    (void)inst;

    if ((out != NULL) && (len >= 4)) {
        memcpy(out, STATE_MAGIC, 4);
    }
    return 4;
}

static void ta_plugin_set_state(void * inst, const void * data, size_t len) {
    (void)data;
    (void)len;
    atomic_store(&((tTurnaround *)inst)->member.restored, true);
}

// ---- The panel. notes §2 ----------------------------------------------------------------------------------------

#define CANVAS_W        (800.0)
#define CANVAS_H        (432.0)
#define MARGIN          (16.0)
#define STRIP_TOP       (52.0)
#define STRIP_H         (58.0)
#define SECTIONS_TOP    (STRIP_TOP + STRIP_H + 14.0)
#if defined (__linux__)
#include "synthlibFontLinux.h"
#define FONT_PATH       (synthlib_linux_font_path())
#else
#define FONT_PATH       "/System/Library/Fonts/Supplemental/Arial.ttf"
#endif

#define PICK(id, label, last, names)       {id, label, eSynthLibControlChoice, last, 0.0, 1.0, NULL, names, {0, 0, 0}}
#define DIAL(id, label, steps, low, by)    {id, label, eSynthLibControlDial, steps, low, by, NULL, NULL, {0, 0, 0}}
#define SWITCH(id, label)                  {id, label, eSynthLibControlToggle, 1, 0.0, 1.0, NULL, kOnOffName, {0, 0, 0}}
#define COUNT(a)                           ((uint32_t)(sizeof(a) / sizeof((a)[0])))

static const tSynthLibControl kTrackControls[]  = {
    PICK(kRole,   "Track", eTaRoleRiser, kRoleName),
    SWITCH(kLink, "Link"),
};
static const tSynthLibControl kPhraseControls[] = {
    PICK(kEvery,     "Every",                      3, kEveryName),
    DIAL(kOffset,    "Offset",                    31,          0.0, 1.0),
    DIAL(kChance,    "Chance",                   100,          0.0, 1.0),
    PICK(kLength,    "Length",    eTaLengthCount - 1, kLengthName),
    DIAL(kLayers,    "Layers",                     3,          1.0, 1.0),
    DIAL(kVariation, "Variation",                 99,          0.0, 1.0),
};
static const tSynthLibControl kFillControls[]   = {
    SWITCH(kKinds + eTaKickOut, "Kick Out"),
    SWITCH(kKinds + eTaBassOut, "Bass Out"),
    SWITCH(kKinds + eTaLowOut,  "Low Out"),
    SWITCH(kKinds + eTaRoll,    "Snare Roll"),
    SWITCH(kKinds + eTaStutter, "Stutter"),
    SWITCH(kKinds + eTaSweep,   "Sweep"),
    SWITCH(kKinds + eTaThrow,   "Throw"),
    SWITCH(kKinds + eTaRiser,   "Riser"),
    SWITCH(kKinds + eTaStop,    "Full Stop"),
};
static const tSynthLibControl kRollControls[]   = {
    DIAL(kRollRise, "Rise", 12, 0.0, 1.0),
};
static const tSynthLibControl kSweepControls[]  = {
    DIAL(kSweepTop, "Top", 100, 0.0, 1.0),
};
static const tSynthLibControl kThrowControls[]  = {
    PICK(kThrowTime,     "Time",      3, kThrowName),
    DIAL(kThrowFeedback, "Feedback", 90,         0.0, 1.0),
    DIAL(kThrowLevel,    "Level",    72,       -30.0, 0.5),
};
static const tSynthLibControl kRiserControls[]  = {
    PICK(kRiserLength,     "Length",       3, kTimesName),
    DIAL(kRiserLevel,      "Level",      120, RISER_OFF_DB, 0.5),
    SWITCH(kRiserMidi,     "MIDI Out"),
    DIAL(kRiserController, "Controller", 118,          1.0, 1.0),
};
static const tSynthLibControl kOutputControls[] = {
    DIAL(kOutput, "Output", 72, -24.0, 0.5),
};

#define COLOUR_TRACK     {0.95, 0.80, 0.35}
#define COLOUR_PHRASE    {0.45, 0.72, 0.90}
#define COLOUR_FILLS     {0.92, 0.58, 0.35}
#define COLOUR_ROLL      {0.85, 0.50, 0.50}
#define COLOUR_SWEEP     {0.60, 0.80, 0.42}
#define COLOUR_THROW     {0.72, 0.58, 0.90}
#define COLOUR_RISER     {0.40, 0.78, 0.74}

static const tSynthLibSection kSections[]       = {
    {"TRACK",  COLOUR_TRACK,       kTrackControls,  COUNT(kTrackControls),  false, {0, 0, 0}, NULL},
    {"PHRASE", COLOUR_PHRASE,      kPhraseControls, COUNT(kPhraseControls), false, {0, 0, 0}, NULL},
    {"FILLS",  COLOUR_FILLS,       kFillControls,   COUNT(kFillControls),   true,  {0, 0, 0}, NULL},
    {"ROLL",   COLOUR_ROLL,        kRollControls,   COUNT(kRollControls),   true,  {0, 0, 0}, NULL},
    {"SWEEP",  COLOUR_SWEEP,       kSweepControls,  COUNT(kSweepControls),  false, {0, 0, 0}, NULL},
    {"THROW",  COLOUR_THROW,       kThrowControls,  COUNT(kThrowControls),  false, {0, 0, 0}, NULL},
    {"RISER",  COLOUR_RISER,       kRiserControls,  COUNT(kRiserControls),  false, {0, 0, 0}, NULL},
    {"OUTPUT", RGB_SECTION_OUTPUT, kOutputControls, COUNT(kOutputControls), false, {0, 0, 0}, NULL},
};
static const tSynthLibPage    kPage             = {"", kSections, COUNT(kSections)};

static bool panel_units(uint32_t id, const double * values, char * out, size_t len) {
    return dial_text(id, values[id], out, len);
}

// A card is lit while this copy's role uses it
static bool panel_lit(void * user, uint32_t id, const double * values) {
    int role = (int)lround(values[kRole] * eTaRoleRiser);

    (void)user;

    switch (id) {
        case kRollRise:
            return (role == eTaRoleSnare) || (role == eTaRoleDrums);

        case kSweepTop:
        case kThrowTime:
        case kThrowFeedback:
        case kThrowLevel:
            return (role == eTaRoleMix) || (role == eTaRoleMusic);

        case kRiserLength:
        case kRiserLevel:
        case kRiserMidi:
            return (role == eTaRoleMix) || (role == eTaRoleRiser);

        case kRiserController:
            return ((role == eTaRoleMix) || (role == eTaRoleRiser)) && (values[kRiserMidi] >= 0.5);

        default:
            return true;
    }
}

static const char * panel_warning(void * user, uint32_t id) {
    (void)user;

    if ((id < kKinds) || (id >= (kKinds + eTaKindCount)) || (((ta_set_plays() >> (id - kKinds)) & 1u) != 0u)) {
        return NULL;
    }
    return "NO TRACK";
}

static void say(double x, double y, double h, tRgb colour, const char * text) {
    set_rgb_colour(colour);
    render_text(mainArea, (tRectangle){{x, y}, {BLANK_SIZE, h}}, text);
}

// The phrase going by: where it is, where the fill is, and what the fill will be
static void panel_strip(void * user) {
    tTurnaround * t          = (tTurnaround *)user;
    bool          playing    = atomic_load(&t->playing);
    bool          fill       = playing && atomic_load(&t->fill);
    double        at         = playing ? atomic_load(&t->at) : 0.0;
    double        from       = fill ? atomic_load(&t->fillFrom) : 1.0;
    double        bars       = atomic_load(&t->barsToFill);
    uint32_t      kinds      = atomic_load(&t->kinds);
    double        width      = CANVAS_W - (2.0 * MARGIN);
    tRectangle    bar        = {{MARGIN + 10.0, STRIP_TOP + 36.0}, {width - 20.0, 12.0}};
    char          names[160] = "";
    char          line[200];
    size_t        used       = 0;

    synthlib_panel_ui_draw_card((tRectangle){{MARGIN, STRIP_TOP}, {width, STRIP_H}}, NULL, (tRgb)COLOUR_FILLS);

    for (int kind = 0; fill && (kind < eTaKindCount); kind++) {
        if (((kinds >> kind) & 1u) != 0u) {
            used += (size_t)snprintf(names + used, sizeof(names) - used, "%s%s", (used > 0) ? " + " : "", kKindName[kind]);
        }
    }

    if (!playing) {
        snprintf(line, sizeof(line), "Waiting for the host to play");
    } else if (!fill) {
        snprintf(line, sizeof(line), "No fill in this phrase");
    } else if (bars > 0.0) {
        snprintf(line, sizeof(line), "Next: %s, in %.0f %s", names, ceil(bars), (ceil(bars) == 1.0) ? "bar" : "bars");
    } else {
        snprintf(line, sizeof(line), "Now: %s", names);
    }
    say(bar.coord.x, STRIP_TOP + 12.0, 13.0, (fill && (bars <= 0.0)) ? (tRgb)COLOUR_FILLS : (tRgb)RGB_WHITE, line);

    set_rgb_colour((tRgb)RGB_GREY_2);
    render_rectangle(mainArea, bar);

    if (fill) {
        set_rgb_colour((tRgb)COLOUR_FILLS);
        render_rectangle(mainArea, (tRectangle){{bar.coord.x + (from * bar.size.w), bar.coord.y}, {(1.0 - from) * bar.size.w, bar.size.h}});
    }
    set_rgb_colour((tRgb)COLOUR_PHRASE);
    render_rectangle(mainArea, (tRectangle){{bar.coord.x, bar.coord.y + 4.0}, {at * bar.size.w, bar.size.h - 8.0}});
    tooltip_at((tRectangle){{MARGIN, STRIP_TOP}, {width, STRIP_H}},
               "The phrase going by\nThe thin line is how far through the phrase the song is, and the block at the end is the fill. Above it, what the next fill is and how many bars away.");
}

static const tSynthLibPanelUi    gPanelUi = {
    .product      = "Turnaround",
    .cards        = true,
    .fitChoices   = true,
    .canvasWidth  = CANVAS_W,
    .sectionsTop  = SECTIONS_TOP,
    .sections     = kSections,
    .sectionCount = COUNT(kSections),
    .paramCount   = kParamCount,
    .menuBar      = gTaMenuBar,
    .help         = kTaHelp,
    .helpCount    = COUNT(kTaHelp),
    .hooks        = {.drawBefore = panel_strip, .units = panel_units, .lit = panel_lit, .warning = panel_warning},
};

static void panel_init(void) {
    synthlib_panel_ui_init(&gPanelUi, FONT_PATH);

    for (uint32_t i = 0; i < kParamCount; i++) {
        synthlib_panel_ui_set_default(gParams[i].id, gParams[i].defaultNormalized);
    }
}

static const tSynthLibPanel      gPanel = {
    .canvasWidth  = CANVAS_W,
    .init         = panel_init,
    .sync         = synthlib_panel_ui_sync,
    .frame        = synthlib_panel_ui_frame,
    .press        = synthlib_panel_ui_press,
    .dragBy       = synthlib_panel_ui_drag_by,
    .keepsPointer = synthlib_panel_ui_keeps_pointer,
    .dragTo       = synthlib_panel_ui_drag_to,
    .release      = synthlib_panel_ui_release,
    .scroll       = synthlib_panel_ui_scroll,
    .key          = synthlib_panel_ui_key,
    .pointer      = synthlib_panel_ui_pointer,
    .menuActive   = synthlib_panel_ui_menu_active,
};

static void * ta_plugin_create_view(const tSynthLibPluginDesc * desc, void * inst, double width, double height) {
    (void)desc;
    return synthlib_panel_view_create(&gPanel, inst, width, height);
}

// ---- The plug-in ------------------------------------------------------------------------------------------------

static const tSynthLibBus        gInputs[1]  = {{"In", 2, false, true}};
static const tSynthLibBus        gOutputs[1] = {{"Out", 2, false, true}};

static const tSynthLibPluginDesc gDescriptor = {
    .name               = "Turnaround",
    .vendor             = "Chris Purusha",
    .url                = "",
    .email              = "",
    .version            = TA_VERSION_STRING,

    .isInstrument       = false,
    .wantsBypass        = true,
    .wantsTransport     = true,
    .vst3SubCategory    = "Fx",
    .inputs             = gInputs,
    .numInputs          =                                1,
    .outputs            = gOutputs,
    .numOutputs         =                                1,

    .vst3ProcessorUid   = gProcessorUid,
    .vst3ControllerUid  = gControllerUid,
    .auType             = 'aufx',
    .auSubType          = 'TrnA',
    .auManufacturer     = 'CPur',
    .auVersion          = TA_AU_VERSION,
    .auBundleId         = "com.chrispurusha.turnaround.au",

    .params             = gParams,
    .numParams          = kParamCount,

    .editorDefaultWidth = CANVAS_W,
    .editorMinWidth     = CANVAS_W * 0.75,
    .editorMaxWidth     = CANVAS_W * 2.0,
    .editorAspect       = CANVAS_W / CANVAS_H,

    .cb                 = {
        .create     = ta_plugin_create,
        .destroy    = ta_plugin_destroy,
        .prepare    = ta_plugin_prepare,
        .reset      = ta_plugin_reset,
        .process    = ta_plugin_process,
        .setParam   = ta_plugin_set_param,
        .getParam   = ta_plugin_get_param,
        .paramText  = ta_plugin_param_text,
        .getState   = ta_plugin_get_state,
        .setState   = ta_plugin_set_state,
        .createView = ta_plugin_create_view,
    }
};

static const tSynthLibPluginSet  gSet = {
    .variants = &gDescriptor,
    .count    = 1
};

static const tSynthLibPluginSet * plugin_variants(void) {
    return &gSet;
}

SYNTHLIB_PLUGIN_REGISTER(plugin_variants, "turnaround")
