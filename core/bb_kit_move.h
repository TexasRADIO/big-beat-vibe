/* SPDX-License-Identifier: GPL-3.0-only */
/* Kit-wide keep and revert (4 December, Joe's Elixir 1.7.1 audit: its CONTROL ALL "changes compatible parameters
 * relative to each voice's starting value. It snapshots the kit and offers a revert on release, with track
 * exclusions"). A contract for the instrument, with no panel use until Will's studies give it one.
 *
 *   bb_kit_move_begin   keeps every sound of the kit as it is now (engine, level, the four, the LFO): the home
 *   bb_kit_move_by      one control moved by the same amount on every sound not left out, from each sound's own
 *                       home value: always from home, never from where the last move left it, so a value held at
 *                       0 or 127 comes back exactly when the amount comes back
 *   bb_kit_move_keep    what is sounding now becomes the kit: the move ends
 *   bb_kit_move_revert  the kit as it was at begin, whatever was done meanwhile (an engine changed included): ends
 *
 * Only the sounds' settings are touched, never the pattern, the steps' locks, the tempo or the effects (one Mix for
 * every sound, rule 2.8). Pure: tests/test_kit_move.c. */
#ifndef BB_KIT_MOVE_H
#define BB_KIT_MOVE_H
#include "bb_inst.h"

enum { BB_MOVE_LEVEL = BB_PARAMS, BB_MOVE_CONTROLS };   /* 0..3 the four (EDIT's knobs), then the sound's level */

typedef struct {
    bb_pad home[BB_PADS];
    uint32_t left_out;                  /* bit n: sound n is not moved */
    uint8_t active;
} bb_kit_move;

static inline void bb_kit_move_begin(bb_kit_move *k, const bb_inst *m, uint32_t left_out)
{
    for (unsigned n = 0; n < BB_PADS; n++) k->home[n] = m->pad[n];
    k->left_out = left_out; k->active = 1;
}

/* control: 0..3 or BB_MOVE_LEVEL; amount -127..127 from home. 0 when no move is under way or the control is unknown. */
static inline int bb_kit_move_by(const bb_kit_move *k, bb_inst *m, unsigned control, int amount)
{
    if (!k->active || control >= BB_MOVE_CONTROLS) return 0;
    for (unsigned n = 0; n < BB_PADS; n++) {
        if (k->left_out >> n & 1u) continue;
        int from = control == BB_MOVE_LEVEL ? k->home[n].volume : k->home[n].param[control], to = from + amount;
        to = to < 0 ? 0 : to > 127 ? 127 : to;
        if (control == BB_MOVE_LEVEL) m->pad[n].volume = (uint8_t)to; else m->pad[n].param[control] = (uint8_t)to;
    }
    return 1;
}

static inline void bb_kit_move_keep(bb_kit_move *k) { k->active = 0; }

static inline int bb_kit_move_revert(bb_kit_move *k, bb_inst *m)
{
    if (!k->active) return 0;
    for (unsigned n = 0; n < BB_PADS; n++) m->pad[n] = k->home[n];
    k->active = 0;
    return 1;
}
#endif
