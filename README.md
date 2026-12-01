# VRTX

A performance multi-FX plugin by McEastlandAudio, in the same family as HITT, TOXN and LUMN. VRTX was called CKT before version 0.2.0.

![VRTX](docs/screenshots/vrtx.png)

- **The FX ring:** turn the big dial and six effects come in around the ring: FILTER, ECHO, WASH, CRUSH, PHASE and GATE. Click a slot to edit it on the left, drag a slot onto another to change the order.
- **PERFORM pads:** STUTTER, HALF-TIME, TAPE STOP and REVERSE, held or latched, landing on the beat.
- **MASTER:** MIX, LO CUT, HI CUT, DUCK and TAILS for everything after the ring.

Colours follow the effect: FILTER and PHASE glow cyan, ECHO and WASH violet, CRUSH, GATE and the pads rose.

VST3 and standalone on Mac and Windows, Audio Unit on Mac. Every control can be automated.

## Play it from a controller

- **Eight knobs ready to go:** the first eight parameters are DIAL, MIX and the six slot amounts (Filter, Echo, Wash, Crush, Phase, Gate Amount). A controller that follows the selected device in Live, like a keyboard's eight knobs, lands on those first.
- **MIDI learn:** right-click (Ctrl-click on a Mac trackpad) any knob, switch, chip, pad, ring slot or the big dial, choose **MIDI Learn**, then move a knob, fader or button on your controller. **Forget MIDI** in the same menu clears it. What you learn is saved with your Live set.
- **Pads from keys:** notes C1, C#1, D1 and D#1 (36 to 39) play STUTTER, HALF-TIME, TAPE STOP and REVERSE on any MIDI channel. Held keys hold the pad; with LATCH on, a key turns it on and the next press turns it off.

MIDI learn and the pad notes work in the VST3 and the standalone app. The Audio Unit stays a plain effect, so in Logic use Logic's own controller assignments.

## Coming from CKT

VRTX keeps CKT's plugin IDs, so Live sets made with CKT open with VRTX in its place. The FX settings come back as they were. CKT's old TRANSITION mode (the build, risers and impact) is gone: it's becoming its own plugin, and sets that used it lose that part. Presets you saved in CKT are copied over the first time VRTX opens. After installing, rescan plugins in Live: the browser then lists VRTX instead of CKT.

## Presets, snapshots, undo

8 factory presets, your own with SAVE, **ROLL** for a fresh idea, four snapshots A to D, and UNDO and REDO. The pads are played live, so presets, snapshots and undo leave them alone.

## Building

Needs CMake 3.22+ and a C++20 compiler. JUCE 8.0.10 is downloaded automatically (or pass `-DJUCE_SOURCE_DIR=/path/to/JUCE`).

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

Tests:

- `CktDspTests`: the sound engine (every effect is untouched at zero, pads stay in time, stability at extreme settings).
- `CktHostTest path/to/VRTX.vst3`: loads the VST3 the way a DAW does, automates it, saves and reloads it, and loads a set saved with CKT.
- `CktUiPreview path/to/VRTX.vst3 [seconds] [width] ["Param=0..1" ...]`: opens the screen with a drum loop playing.

Installers are built on GitHub Actions: every push runs the Linux build and tests; press **Run workflow** on the Actions tab for the Mac .pkg and Windows .exe. See INSTALL.md for installing.
