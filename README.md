# The Big Beat for VIBE FM

BB-07 The Big Beat, written for the VIBE FM: a drum machine made of synthesis. Eleven sounds a kit, each one of 375
drum engines (circuit models of the classic machines, six-operator FM, struck and shaken objects), a four-bar step
sequencer with accents, flams, ratchets, slides and per-step values, sixteen patterns, Euclidean rhythms, and five
effects: tape echo, spring, distortion, phaser and PUMP.

It is the same instrument as on the M-VAVE FM-1, with a control layout written for this panel.

## What the VIBE adds

- The whole kit on one screen: eleven lanes of sixteen steps, and a tap on a step turns it on, accents it, clears it.
- The sixteen pads as steps, as the sounds (with velocity), as the sixteen patterns, or as mutes: F1 to F4.
- A, B and DATA always mean the sound, its preset and the pattern. SHIFT + A the kit, SHIFT + DATA the groove.
- It follows a DAW's tempo and position, a MIDI clock or Link; 136 parameters for automation; the mixer under the
  standard names, so a controller's faders work.
- The audio input through the echo, the spring and the phaser (FX, F6).
- Any sound can be a recording of the input: hold REC on that page.
- The 25 keys: below middle C the eleven sounds; from middle C up, the chosen sound as a tuned voice.
- Its own Editor page in the plugin: the grid, the patterns, every value.
- Everything works without pads or keys (the VIBE Box): on SEQ, A is the step, B its value, DATA pressed turns it on.

## Controls

```
A / B            the sound (pressed: hear it) / its preset (pressed: B turns the kind of drum)
DATA             the pattern, taken at the next bar
SHIFT + A / DATA the kit / the groove
Encoders 1-4     the four values on the page
K1-K6            SOUND  ENV  LFO  EUCLID  FX  SEQ
F1-F4            the pads: STEPS  SOUNDS  PATTS  MUTES        F5 LEVEL   F6 GLOBAL
FX page          F1-F5 the effect, F6 the audio input (REC there: sample it; SHIFT + REC: back to the drum)
- / +            the bar shown        REC STOP PLAY  transport
RETURN           the start page       HOME           what every control does
```

## Build

With the VIBE FM SDK and Zig 0.13.0: `sh tools/build.sh <this repository>/vibe/big-beat`.

## Licence

GPL-3.0-only. The six-operator FM renderer is from msfa (Apache-2.0, see LICENSES). The lettering is Will's and the
artwork is Texas Radio's own.
