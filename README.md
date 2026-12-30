# Turnaround

Fills at the end of a phrase, for a DAW: an effect plug-in, VST3 and Audio Unit for macOS, and (experimentally) VST3 for Linux.

**The easiest way to install it is with [ChrisPurushaInstaller](https://github.com/chrispurusha/ChrisPurushaInstaller)**, for macOS. That also keeps it up to date, and can remove it.
The downloads are on the [releases page](https://github.com/chrispurusha/Turnaround/releases).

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

## Install

Download the `.dmg` from [Releases](https://github.com/chrispurusha/Turnaround/releases) and follow its "Read Me First.txt", or use
[ChrisPurushaInstaller](https://github.com/chrispurusha/ChrisPurushaInstaller). It is a beta: see the release's known issues.

**Linux** (experimental): the `-linux.tar.gz`, for Intel or AMD and for ARM. The riser's MIDI Out is on the Mac only.

## Use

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

## Build

macOS 12 or later. [SynthLib](https://github.com/chrispurusha/SynthLib) must be checked out beside this folder, and the VST3 SDK at
`~/Documents/vst3sdk` or `$VST3_SDK` (the Audio Unit alone needs no SDK).

```
./do-plugin          # both formats, and installs them
./do-plugin au       # one format
tools/do-test        # the engine, offline
tools/do-hosttest    # the plug-in's own code, as a host drives it
./do-release beta    # the .dmg and the Linux .tar.gz, on the Desktop
```

GPLv3, see `LICENSE` and `THIRD_PARTY.md`.

## Support

If this is useful to you, you can [buy me a coffee](https://www.buymeacoffee.com/chrispurusha).
