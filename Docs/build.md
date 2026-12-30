# Building Turnaround

macOS 12 or later. [SynthLib](https://github.com/chrispurusha/SynthLib) must be checked out beside this folder, and the VST3 SDK at
`~/Documents/vst3sdk` or `$VST3_SDK` (the Audio Unit alone needs no SDK).

```
./do-plugin          # both formats, and installs them
./do-plugin au       # one format
tools/do-test        # the engine, offline
tools/do-hosttest    # the plug-in's own code, as a host drives it
./do-release beta    # the .dmg and the Linux .tar.gz, on the Desktop
```
