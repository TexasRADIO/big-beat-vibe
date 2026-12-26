# The Big Beat for VIBE FM

Eleven drums, sixteen patterns and four bars per pattern. Play from the small panel, or open Stage to see every lane at once. Both edit the same beat.

[Download the instrument](https://github.com/TexasRADIO/big-beat-vibe/releases/tag/v1.0.0-beta.1) · [Build from source](REBUILD.md)

Use **big-beat.wasm** in the [VIBE FM Playground](https://play.thefirmwarehub.com/) or drop **big-beat.zip** onto the VIBE FM plug-in. Press PLAY and open Stage. Choose SEQ, then EUCLID and TRY FOUR RINGS.

![Euclid on Stage](docs/Euclid.png)

Download the [illustrated guide](The-Big-Beat-Guide.html) and open it in a browser. All the pictures are included. Start with chapter 5 for your first groove or go to chapter 17 for the playing exercises.

## A first groove

1. Press PLAY. Press F2 and tap the sounds. Turn A to choose one. Press A to hear it.
2. Press F1. The sixteen pads are now one bar of that drum. Tap a blank step to add a hit. Tap again to accent it, once more to clear it. With transport stopped you can hear the edit.
3. Press K6 for SEQ. Hold a lit step and turn knobs 1–4 for slide, roll, odds and nudge. Let go before editing the next step. Without pads, turn A to a step and press DATA to cycle it.
4. Use the octave keys to see the next or previous bar. RETURN brings back the kit. HOME explains the current page. Press RETURN to close help.
5. Try another rhythm on a copy. Press MENU, then F2 for PATTERNS. Hold SHIFT and tap an empty slot. Release SHIFT and wait for the white line under the new pattern. Press F4 for GROOVES, turn DATA to browse and press ENTER to load.

## Find a sound

On the overview turn B for the preset or SHIFT with A for the kit. MENU remembers the last page you used. Press MENU if it’s closed, then F1 for SOUND. Use LEFT and RIGHT to change kinds. Press F3 in the menu for sampled kits. On the small overview you can also touch the kit name.

| Page | What changes |
| --- | --- |
| K1 SOUND | The chosen drum. Hold a step for one hit only. |
| K2 ENV | The kit envelope. |
| K3 LFO | Modulation for one drum. |
| K4 EUCLID | A rhythmic overlay. The written hits stay underneath. |
| K5 FX | F1–F5 choose delay, spring, distortion, phaser or pump. F6 opens audio input. |
| K6 SEQ | Step values and live performance. |

From the overview use F5 for LEVEL or F6 for GLOBAL. DATA sets tempo in GLOBAL. F5 there opens SYNC.

## Play a variation and get home

- RETURN, then F3 selects patterns. DATA queues a change at a bar boundary. F4 puts mutes on the pads.
- In MENU the six keys stay in order — F1 SOUND, F2 PATTERNS, F3 KITS, F4 GROOVES, F5 UNDO and F6 ROLLS. On PATTERNS hold SHIFT and choose an empty place to copy the playing pattern there. RIGHT on PATTERNS turns the chosen drum one step later. Press F5 to undo the turn. It changes to REDO.
- On SEQ press F5 for LIVE. Hold an effect and vary pressure. Release to hear the groove where it would have reached. F6 clears live holds and returns to steps. STOP clears holds and stops playback.
- Hold SHIFT and press PLAY during playback for a fill. For independent repeats choose ROLLS in MENU or on Stage. Set the rate before striking a drum. A new rate applies to your next hold.

## Record a drum

Select the target sound first. Choose K5, then F6. Give the host an audio input. Hold REC through the sound and release. Or open SAMPLE on Stage, choose a drum with no recording and hold HOLD TO RECORD. SAMPLE on Stage also trims and auditions the take. The next strike uses your new cut. SHIFT with REC on the input page removes the take and restores the drum. Save the project through the host to keep the result.

### Drop one WAV in the Mac plug-in

Choose **Full** in the View menu so you can see the pads. Drop a short WAV directly on pads 1–11. The pad wins over a drum code in the filename. Look for the pad number along the bottom of the window, then press F2 and play it.

If nothing changes, check **Media**. VIBE FM 0.9.1 needs a writable media folder. On the Mac it can use your Music folder. The Editor view can hide the error message, so try the drop in Full view. Save the DAW project to keep the sound.

### Load a kit

For libraries, put a folder per kit under **Big Beat Kits**. Name files like **K01 BD Example.wav**. Track codes in order are BD, SD, RS, HC, CH, OH, LT, MT, HT, CC and RC. Use short WAVs up to two seconds and under 1 MiB each. Missing drums use synthesis. Choose **Clear samples**, the first row, to remove the loaded samples. The arrows above the drums, or SHIFT with A, change the factory kit underneath. Keep your source files.

## Weight, a room and an answer

- Press K1 again for LAYERS. BODY adds a low ring under the chosen drum and WIRE a rattle over it. They belong to that drum and go back to zero when its kit, engine or recording changes.
- Press K5, then F2 twice for SPACE. EARLY is a near room, MIX and TAIL a long one. They are the whole kit's.
- Hold SHIFT and press F6 for ANSWER. Play a short phrase by hand, then ask for a fill with SHIFT and PLAY: the fill is the snare answering your rhythm, in the gaps the bass drum leaves. Hold SHIFT and press F6 again for ANS AUTO and it answers by itself, in the bar after any bar you play in. Play on the keys, or on the pads with F2 SOUNDS chosen.

On Stage the same five controls are under LAYERS.

## Stage and the studio

Four views along the top: SEQ, MIX, LAYERS and SAMPLE. Open SEQ at the top, then STEPS below the grid: it shows all eleven lanes. EUCLID beside it turns a figure for each drum; on an empty pattern touch TRY FOUR RINGS. Pick a drum on the left, a bar at the top and a step in the middle. The right edge mutes. In AUTO drag on a hit to write a value or tap its baseline to clear it. Save two mix snapshots under SCENES and move between them. CHAIN orders patterns. Save the project to keep the order. Start the chain again after reopening.

MIX shows the host routes. Outputs 1–2 are the stereo mix. When the host exposes them, 5–15 carry individual dry drums. Reserve 3–4 for sync. Start with either the stereo mix or the stems in your monitors so the drums do not double. Check separate headphone availability before cueing. Leave the pulse off any output connected to speakers.

## Build and licence

Use Zig 0.13.0 and the VIBE FM SDK. From the SDK run `sh tools/build.sh /path/to/vibe/big-beat` with the complete exported source tree in place. The released WASM is built with `-g0` added to the compiler flags; without it only the WASM's producers section differs.

GPL-3.0-only. The six-operator FM renderer comes from msfa (Apache-2.0, see LICENSES).
