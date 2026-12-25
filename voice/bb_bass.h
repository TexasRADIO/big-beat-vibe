/* SPDX-License-Identifier: GPL-3.0-only */
/* BB1 3.0: Dillo, the bass line. One voice (vendor/x0x/bass303, the bass of BB1 2.4) played by one lane of the
 * Big Beat sequencer. Built only into the BB1 package (-DBB1=1): Big Beat itself does not hold this file.
 *
 * The lane is the last one, BB_BASS_LANE. Its steps are ordinary steps: a step's own PITCH is its note (64 is C2,
 * one for a semitone), an accented step is an accented note, and a step that slides holds its note and glides to the
 * next one. A soft or ghost step, or one with a velocity of its own, is quieter (or louder) by that much; a step's
 * own DECAY, EMPHASIS and RANDOM (the fourth knob's place in a step, which a drum's level has) are that note's alone, as a drum step's are. The lane's four sound knobs are the bass's: PITCH the note of a step with none of its own, DECAY,
 * EMPHASIS the cutoff, RANDOM the resonance; the four behind them are ENV MOD, ACCENT, the wave and DRIVE. */
#pragma once
#include "../core/bb_inst.h"
#include "../vendor/x0x/bass303.h"

enum { BB_BASS_LANE = BB_LANES - 1, BB_BASS_C2 = 36 };

typedef struct {
    bass303_t synth;
    uint32_t gate;            /* frames until the note is let go; 0: it is not held, or it is held for a slide */
    uint8_t sliding;          /* the step sounding slides to the next */
    uint8_t set[8];           /* the knobs as last given to the voice (0xFF: never) */
    uint8_t volume;
    uint8_t own[4];           /* the sounding step's own DECAY, cutoff and resonance ([1..3]) and its level by its strength ([0]); 0xFF: the lane's */
    uint8_t global_volume;    /* whole-machine VOLUME, latched on the latest bass hit, as for drums */
} bb_bass;

void bb_bass_init(bb_bass *b);
void bb_bass_hit(bb_bass *b, const bb_inst *m, const bb_hit *h, unsigned rate_hz);
void bb_bass_stop(bb_bass *b);
void bb_bass_into(bb_bass *b, const bb_inst *m, float *left, float *right, unsigned frames, float gain);
void bb_bass_into_sends(bb_bass *b, const bb_inst *m, float *left, float *right, float *delay, float *spring, unsigned frames, float gain);
/* added to left and right, in the middle */
void bb_bass_render(bb_bass *b, const bb_inst *m, float *left, float *right, unsigned frames);
/* voice/bb_pads.c, with BB1: the bass joins the drums before their output stage (0: none) */
void bb_pads_set_bass(bb_bass *b);
