# Turnaround - design

Started 2026-12-22.

## 1. One plug-in, a role for each track
A fill touches several tracks and a plug-in sits on one, so there is a copy on each track. All are audio effects: a snare roll is made from the
last hit the copy heard, so nothing needs MIDI routed to it, which hosts make awkward.

## 2. Agreeing without wires
Each copy works the fill out for itself from the bar number and the shared settings (`taEngine.md` §3). Nothing passes between copies while they
play, so they agree at any buffer size, on any thread and in an offline render. Only the settings are copied across (`taSet.md` §1), and those
are saved in every copy.

## 3. The parts
- `src/taEngine` - the plan and the sound. No plug-in, no system calls, no allocation while playing: another program can use it as it is.
- `plugin/taSet` - the copies in one host, and the MIDI port.
- `plugin/taPlugin`, `plugin/taMenu` - parameters, panel, SynthLib's plug-in contract.

## 4. Decisions
- No latency: a gate starts moving 3 ms before it is needed, as the song's position says when that is.
- A plug-in cannot move another one's dials, so the riser goes out as a MIDI controller to be mapped in the host.
- Kinds take turns rather than being drawn with weights: with a fill every 16 bars, few enough are heard that a fair draw feels unfair.
