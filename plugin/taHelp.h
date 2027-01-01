/*
 * Turnaround - what each control does, for its tooltips. Included by taPlugin.c only.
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

#ifndef TA_HELP_H
#define TA_HELP_H

#include "controlHelp.h"

// *INDENT-OFF*
static const tSynthLibHelp kTaHelp[] = {
    {"TRACK", "Track", "What this track carries, which decides the part it plays in a fill. Full Mix plays every kind itself; do not use it together with copies on tracks."},
    {"TRACK", "Link", "Shares PHRASE and FILLS with every other linked copy: change one and the rest follow, so they all play the same fill together."},
    {"PHRASE", "Every", "How often a fill comes: in the last bar or so of every 4, 8, 16 or 32."},
    {"PHRASE", "Offset", "Moves where phrases start, in bars, for a song that does not count from its first bar."},
    {"PHRASE", "Chance", "How likely each phrase is to end in a fill. At 100% every one does; lower leaves some without."},
    {"PHRASE", "Length", "How long a fill lasts, up to half the phrase. Varies picks half a bar, one bar or two each time."},
    {"PHRASE", "Layers", "The most kinds of fill at once. 1 is a single idea; more is busier. Kinds that would get in each other's way are never put together."},
    {"PHRASE", "Variation", "Another run of fills. The same number gives a song the same fills each time it is played from the start."},
    {"FILLS", "Kick Out", "The kick drops out for the fill and comes back on the line. On a mix or a drum track only the lows are cut. NO TRACK means no copy can play it."},
    {"FILLS", "Bass Out", "The bass drops out for the fill and comes back on the line. On a mix only the lows are cut. NO TRACK means no copy can play it."},
    {"FILLS", "Low Out", "Kick and bass drop out together and come back on the line. NO TRACK means no copy can play it."},
    {"FILLS", "Snare Roll", "Repeats the last snare heard: eighths, then sixteenths, then thirty-seconds, building. NO TRACK means no copy can play it."},
    {"FILLS", "Stutter", "Repeats the start of the fill, faster and faster. NO TRACK means no copy can play it."},
    {"FILLS", "Sweep", "A filter climbs through the fill, thinning the sound from the bottom, and lets go on the line. NO TRACK means no copy can play it."},
    {"FILLS", "Throw", "The last beat goes into an echo that rings on over the line. NO TRACK means no copy can play it."},
    {"FILLS", "Riser", "Noise that climbs to the line, and a MIDI controller that climbs with it. NO TRACK means no copy can play it."},
    {"FILLS", "Full Stop", "Silence for the last beat, before everything comes back on the line."},
    {"ROLL", "Rise", "How far the snare roll climbs in pitch by its end, in semitones. At 0 it stays where it is."},
    {"SWEEP", "Top", "How high the sweep has climbed by the end of the fill. Higher leaves only the thinnest top of the sound."},
    {"THROW", "Time", "The time between the echoes, in note lengths at the host's tempo."},
    {"THROW", "Feedback", "How long the echoes go on. Higher repeats for longer over the next phrase."},
    {"THROW", "Level", "How loud the echoes are beside the track."},
    {"RISER", "Length", "How long the riser climbs, beside the length of the fill. Longer starts before the fill does; it always ends on the line."},
    {"RISER", "Level", "How loud the noise is at its height. Off leaves the sound out and sends the controller alone."},
    {"RISER", "MIDI Out", "Sends the climb as a controller, 0 to 127, on channel 16 of a MIDI port called Turnaround, to move a dial of another plug-in. Mac only."},
    {"RISER", "Controller", "The number of the controller that MIDI Out sends. Map it in the host to what it should move."},
    {"OUTPUT", "Output", "The level of everything that leaves this copy, fills and plain bars alike."},
};
// *INDENT-ON*

#endif // TA_HELP_H
