# VRTX

A performance multi-FX plugin by McEastlandAudio, in the same family as HITT, TOXN and LUMN. VRTX was called CKT before version 0.2.0.

![VRTX on SIMPLE](docs/screenshots/vrtx-simple.png)

VRTX opens on **SIMPLE**: the pads big at the top, five big knobs that each move several effects at once, and the eight FX knobs. Tap **FULL** for the ring, every effect's own controls and the macros. Both views play the same sound, so nothing you set on one is lost on the other. Each set remembers which view it was left on (sets saved before 0.4 open on FULL).

- **CHOP:** brings in the gate, the stutter repeat and echo together, for a choppy, stuttering fill.
- **SWEEP:** brings in the FILTER (high-pass by default, so it thins the track for a build; pick LOW-PASS in FULL to muffle instead), adds resonance and a little phaser.
- **SPACE:** adds reverb and echo that duck under the beat.
- **DIRT:** adds bitcrush and drive.
- **WIDTH:** adds ping-pong echo and stereo widening (the mono sum stays the same).
- **MIX:** fully down gives the dry track back.
- **FX row:** DIAL, FILTER, RESO, ECHO, WASH, CRUSH, PHASE and GATE, each effect turned up directly, on top of the dial. **MIDI LEARN** picks one of the eight to learn.

Every one of them records as automation.

![VRTX on FULL](docs/screenshots/vrtx-full.png)

- **The FX ring:** turn the big dial and six effects come in around the ring: FILTER, ECHO, WASH, CRUSH, PHASE and GATE. Click a slot to edit it on the left, drag a slot onto another to change the order.
- **PERFORM pads:** STUTTER, HALF-TIME, TAPE STOP and REVERSE, held or latched, landing on the beat.
- **MASTER:** MIX, LO CUT, HI CUT, DUCK and TAILS for everything after the ring.
- **MACROS:** four knobs, each turning up to eight knobs at once. Right-click any knob and pick **Assign to Macro**, then drag its row in the MACROS strip to set how far it goes (right of centre turns it up, left turns it down).

Colours follow the effect: FILTER and PHASE glow cyan, ECHO and WASH violet, CRUSH, GATE and the pads rose.

VST3 and standalone on Mac and Windows, Audio Unit on Mac. Every control can be automated.

## Play it from a controller

- **Eight knobs ready to go:** the first eight parameters are the FX row: Dial, FX Filter, Filter Reso, FX Echo, FX Wash, FX Crush, FX Phase and FX Gate. A controller that follows the selected device in Live, like a keyboard's eight knobs (the Native Instruments S49 included), lands on those first. Before 0.4 the eight were Dial, Mix and the six slot amounts.
- **MIDI learn:** right-click (Ctrl-click on a Mac trackpad) any knob, switch, chip, pad, ring slot or the big dial, choose **MIDI Learn**, then move a knob, fader or button on your controller. **Forget MIDI** in the same menu clears it. What you learn is saved with your Live set.
- **Pads from keys:** notes C1, C#1, D1 and D#1 (36 to 39) play STUTTER, HALF-TIME, TAPE STOP and REVERSE on any MIDI channel. Held keys hold the pad; with LATCH on, a key turns it on and the next press turns it off.

- **Macros:** MIDI learn a macro knob to sweep everything on it from one controller knob.

## Record a performance in Live

Pads, the big dial, the macros and every knob record as automation, whether you play them with the mouse, keys or a learned controller knob. VRTX sends each move to Live as a touch, the same way dragging a knob does: a pad's touch lasts as long as it plays, and a knob's touch ends a moment after you stop turning it.

1. Put VRTX on your track. To play it from keys, make a MIDI track, set its **MIDI To** to that track and VRTX, and set its **Monitor** to **In**.
2. Turn on **Automation Arm** and press **Record** in the Arrangement.
3. Play the pads and turn the dial. Stop, go back and press play: the moves play back.

Record either the automation or the notes, not both: if the MIDI track is armed too, Live records the notes as a clip as well, and the pads get played twice. To record the notes instead, arm the MIDI track and leave Automation Arm off.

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
