# Turnaround

[![Turnaround: a new fill, every 16 bars. For Mac and Linux](Docs/Turnaround-promo.png)](https://github.com/chrispurusha/Turnaround)

Fills at the end of a phrase, for a DAW: an effect plug-in, made new each time.
A VST3 and an Audio Unit for Mac, and a VST3 for Linux (experimental).

**The easiest way to install it is with [ChrisPurushaInstaller](https://github.com/chrispurusha/ChrisPurushaInstaller)**, which also keeps it up to date and can remove it.
Or download it from the [releases page](https://github.com/chrispurusha/Turnaround/releases) and follow the "Read Me First.txt" inside:

| | |
|---|---|
| Mac | `.dmg`: macOS 12 or later, Apple silicon or Intel. VST3 and Audio Unit |
| Linux | `-linux.tar.gz`: glibc 2.31 or later (Ubuntu 20.04, Debian 11), X11 or XWayland. Intel and ARM. VST3 |

It is free and open source. Donations are gratefully received: see [Support](#support).

## What it does

Every 16 bars (or 4, 8, 32) it plays a fill drawn at random from the kinds you leave on, and never leads with the same kind twice running.

| Fill | What it does |
|---|---|
| Kick Out, Bass Out, Low Out | the kick, the bass or both drop out, and come back on the line |
| Snare Roll | the last snare it heard, as eighths, sixteenths, then thirty-seconds, building |
| Stutter | the start of the fill repeated, faster and faster |
| Sweep | a high-pass climbs through the fill and lets go on the line |
| Throw | the last beat goes into an echo that rings over the line |
| Riser | noise climbing to the line, and a MIDI controller to move another plug-in |
| Full Stop | silence for the last beat |

## Using it

**The quick way:** put one copy on the whole mix. It plays every kind itself, cutting the lows where a kick or bass would drop out.

**The better way:** put a copy on each track and set **Track** to what it carries: Kick, Bass, Snare, Drums, Music, or Riser (on an empty
audio track). Copies with **Link** on share the PHRASE and FILLS settings: change one and the rest follow. They all play the same fill at the
same bar, each doing its own part. A kind marked NO TRACK is one none of your copies can play.

- Bars are counted from the start of the song. In Ableton Live's Session View that is where the transport started; **Offset** moves it.
- A song played from the start has the same fills each time. **Variation** picks another run of them. A loop has other fills each time round.
- Do not use a copy on the whole mix together with copies on tracks: the fills would be played twice.

### The riser on another plug-in

Turn **MIDI Out** on in the RISER card. The rise goes out as a controller, 0 to 127, on channel 16 of a MIDI port called **Turnaround**. In
Live's MIDI settings switch Remote on for that input, press MIDI Map, click the dial to move (a macro, a filter), and let a riser play. **Level** at
Off sends the controller alone.

## State of it

A beta, not yet used in a real song in a DAW: that takes in linked copies, saving and reopening a project, and the riser's MIDI.

| | |
|---|---|
| Mac | Checked by its own tests and in a test host. The riser's MIDI Out is here only |
| Linux | Its window and its fills were checked in REAPER on ARM. The Intel and AMD version has not been run yet |

A change of time signature during a song puts the fills on the wrong bars.

A report helps, that something works as much as that it does not: please [open an issue](https://github.com/chrispurusha/Turnaround/issues/new) with your system and your DAW.

## Building

See [Docs/build.md](Docs/build.md). It is built on a Mac, with [SynthLib](https://github.com/chrispurusha/SynthLib) checked out beside this folder, and the VST3 SDK for the VST3.

## Support

If this is useful to you, you can [buy me a coffee](https://www.buymeacoffee.com/chrispurusha).

## Licence

GPL v3 or later: [LICENSE](LICENSE). Others' work it uses: [THIRD_PARTY.md](THIRD_PARTY.md).

## Trademarks

VST is a trademark of Steinberg Media Technologies GmbH. Other names here are trademarks of their owners, who have nothing to do with this project.

## Working with LLMs

Development uses LLM assistance as a tool for research, coding, debugging and experimentation.
