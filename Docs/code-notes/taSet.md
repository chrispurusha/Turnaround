# taSet

One thread for all the copies in a process looks at them every 10 ms. A host that runs each plug-in in a process of its own gets no linking and must be set copy
by copy; the fills still agree when the settings do.

## 1. Sharing the phrase
A shared parameter the host changes in one linked copy is put into the others, and their hosts told. The host then sets it in them again, sometimes late
with a value already passed. So a parameter given to a copy is not passed on from there for a second; otherwise a follower would pull a drag back.

## 2. A new copy
It takes the phrase of the first linked copy, half a second after it is made, unless a saved state arrived by then: a copy from a saved
project brings its own.

## 3. The riser's controller
CoreMIDI is called from this thread, never the audio thread. The port appears when a copy first has MIDI Out on and goes with the last copy.
