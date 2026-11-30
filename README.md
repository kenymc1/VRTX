# CKT

A two-in-one effect plugin by McEastland Media Group, in the same family as HITT.

- **FX mode:** a performance multi-FX. Turn the big dial and six effects come in around the ring: FILTER, ECHO, WASH, CRUSH, PHASE and GATE. Drag a slot onto another to change the order, click it to edit it.
- **TRANSITION mode:** a build to the drop. The build turns the dial for you over 1, 2, 4 or 8 bars, plays the built-in risers (noise sweep, up-lifter, down-lifter, reverse cymbal) and hits an impact on the drop, all in time with your track.
- **PERFORM pads:** STUTTER, HALF-TIME, TAPE STOP and REVERSE, held or latched, landing on the beat.

Colours follow the effect: FILTER and PHASE glow cyan, ECHO and WASH violet, CRUSH, GATE and the pads rose.

VST3 and standalone on Mac and Windows, Audio Unit on Mac. Every control can be automated.

## A build in Ableton Live

1. Put CKT on the track, group or master and switch it to **TRANSITION**.
2. Pick the risers in the RISER panel and the build **LENGTH**, say 4 bars.
3. Show CKT's automation, choose **Go**, and draw it on at the bar where the build should start. A short blip is enough.
4. Press play. CKT builds the effects and risers so everything lands on the drop 4 bars later, then snaps back.

GO is a trigger: switching it on starts a build at that bar, and switching it on again during a build stops it. Switching it off does nothing, so the length of the blip doesn't matter. You can also click GO live; the build starts at the next bar. CKT never moves GO itself, so it won't fight your automation. If the song jumps (a loop, or you click somewhere else), a build in progress stops.

**LOOP** instead of PRESS GO repeats the build every build length while the track plays.

## Presets, snapshots, undo

16 factory presets (8 FX, 8 TRANSITION), your own with SAVE, **ROLL** for a fresh idea, four snapshots A to D, and UNDO and REDO. The pads and GO are played live, so presets, snapshots and undo leave them alone.

## Building

Needs CMake 3.22+ and a C++20 compiler. JUCE 8.0.10 is downloaded automatically (or pass `-DJUCE_SOURCE_DIR=/path/to/JUCE`).

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

Tests:

- `CktDspTests`: the sound engine (every effect is untouched at zero, builds drop on the bar, pads stay in time, stability at extreme settings).
- `CktHostTest path/to/CKT.vst3`: loads the VST3 the way a DAW does, automates it, saves and reloads it, and runs a build from GO automation.
- `CktUiPreview path/to/CKT.vst3 [seconds] [width] ["Param=0..1" ...]`: opens the screen with a drum loop playing.

Installers are built on GitHub Actions: every push runs the Linux build and tests; press **Run workflow** on the Actions tab for the Mac .pkg and Windows .exe. See INSTALL.md for installing.
