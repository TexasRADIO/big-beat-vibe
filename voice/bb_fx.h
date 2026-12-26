/* SPDX-License-Identifier: GPL-3.0-only */
/* Big Beat: the effects. Three of the four live here (the fourth, distortion, is each voice's own and sits in
 * voice/bb_circuit, so two sounds never distort against each other):
 *
 *   DELAY   one tape-style echo counted in the tempo. Each repeat is darker, thinner and a little squashed, the
 *           way a tape loop loses a recording; a change of TIME slides the pitch as a moving head would.
 *   SPRING  the reverb. Since Build 54 a room (voice/bb_room): eight cross-fed delay lines behind four allpasses.
 *           The name SPRING stays in the code and the kept sets; the page says Reverb.
 *   PHASER  four all-pass stages a side swept by a slow triangle, the two sides a quarter turn apart. Only what
 *           lies above 180 Hz is phased; the low end of whatever is sent passes straight through, so a kick or
 *           a tom keeps its weight.
 *
 * Nothing allocates. The state is about 82 KB, almost all of it the echo's tape, so on the FM-1 it lives in the
 * pool rather than in the instrument's RAM. An effect nothing has been sent to costs nothing. */
#ifndef BB_FX_H
#define BB_FX_H
#include <stdint.h>
#include "bb_room.h"

enum { BB_FX_RING = 32768, BB_FX_STAGES = 6, BB_FX_BLOCK = 64 };      /* the tape: 743 ms at 44.1 kHz */

typedef struct {
    bb_room room;
    int16_t ring[BB_FX_RING];
    float rate;
    /* delay */
    float time, time_to, glide, repeat, age, tape_low, tape_high;
    uint32_t write, delay_left, flush_left;                    /* frames of echo still to come after the last thing sent */
    /* spring */
    uint32_t spring_left; float space;            /* frames of room still to ring; how far apart its two sides are heard */
    /* phaser */
    float stage[2][BB_FX_STAGES], back[2], split[2], sweep_hz, sweep_depth, feedback;
    uint32_t sweep, phase_left;
#ifdef BB_FX_FRAME_CLOCK
    unsigned phase_pos;
    float phase_a[2];
#endif
} bb_fx;

void bb_fx_init(bb_fx *f, float sample_rate);
/* Everything 0..1 but the two times. DELAY: its length in seconds (halved until the tape can hold it), repeat, and
 * age (an older tape: each repeat duller, thinner and more squashed). SPRING (the room): size (how big it is), depth (how long it
 * rings, 0.3 to 6 seconds) and space (how far apart the two sides hear it). PHASER: sweep rate in Hz, depth (how far it sweeps) and
 * feedback. */
typedef struct { float delay_seconds, repeat, age, size, depth, space, sweep_hz, sweep_depth, feedback; } bb_fx_settings;
void bb_fx_set(bb_fx *f, const bb_fx_settings *s);
/* One block of 1..BB_FX_BLOCK frames. phase_l/r is what was sent to the phaser: it comes back ADDED to dry_l/r
 * (it belongs with the dry sound, before the output stage). delay_in and spring_in are the two sends; their
 * returns are written to wet_l/r (which need not be cleared first). The inputs are left as they were. */
void bb_fx_phaser(bb_fx *f, const float *phase_l, const float *phase_r, float *dry_l, float *dry_r, unsigned frames);
void bb_fx_returns(bb_fx *f, const float *delay_in, const float *spring_in, float *wet_l, float *wet_r, unsigned frames);
#endif
