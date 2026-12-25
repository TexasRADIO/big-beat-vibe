# The Big Beat • VIBE performance study

Joe's five priorities, 25 December. Review build only. This follows bf62171 and the merged #372 and #373. The shared FM-1 engine has no changes.

## First minute

1. Press PLAY. Tap a step or play a velocity pad. Stop and press a step to hear its stored strength and locks. On K6 SEQ hold a step to adjust slide, roll, odds and nudge. The device shows two rows of eight. A tap on a filled step cycles accent and then off. Hand editing retains the original velocity unless you explicitly change strength.
2. On a 4×4 grid play the visible bar. An 8×8 grid gives one sound across four bars. 16×8 gives eight sounds in one bar. 8×16 gives two sounds across four bars. Use A on the overview to bring another drum into view. Blue identifies the chosen drum, pink its neighbours, brightness the accent and white the transport. Short patterns leave unused pads dark. The 25 keys remain available for direct playing.
3. From K6 press F5 LIVE. Hold a pink pad to repeat a slice of the recent stereo output, yellow for rhythmic gates, cream for stereo moves, blue for tone or cut. F6 restores steps. On the device, RETURN takes you home. Letting go of the last effect fades back to the uninterrupted output over 128 samples. The rolls repeat the mix and the variations gate it. No rewritten steps, queued pattern or changed sends.
4. K5 FX, IN, hold REC with an input signal. On Stage choose SAMPLE and select a row. Drag the closer edge to choose the playable range, audition and reset. Trims last for this session. The original take stays intact.
5. On Stage choose STEPS to edit all eleven rows and select bars 1–4 within the current length. Choose MIX for levels. Drag across a lane or wheel after choosing a lane. Mutes remain at the right of all three views. Stage and the panel share selection, bar, playback, mutes and levels. A and B retain their SEQ-specific functions on K6. One held edit at a time. Several momentary actions can overlap.

## Engineering and review

KRACHT's bounded preparation approach inspired the scheduling. Four pairs of pitch and decay values are prepared per panel draw. Only finished pairs become available. A cold hit uses the original formula. Stage processes 32 of 960 waveform columns per draw and drops the prior job when the sample generation changes. No idle full waveform scan. The Stage framebuffer takes 1,843,200 bytes and the stereo history takes 524,288 bytes. No overall DSP saving claimed.

Use node tests/vibe-stage-test.cjs path/to/big-beat.wasm and node tests/vibe-pad-test.cjs path/to/big-beat.wasm. Also run the recording regressions and SDK checker. Use the public factory export before distribution. The preview has no SONGS content. Physical controller layouts, plugin automation, the Playground, audible seams between repeats, subjective gain and simultaneous performance under real host load need independent review. A held slice has up to 65,536 frames of history. It follows the host tempo while playing. An early press or a very slow session stretches the available audio. Changing tempo while held changes pitch. The splice has a 32-frame blend.
