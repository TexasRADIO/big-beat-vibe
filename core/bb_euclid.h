/* SPDX-License-Identifier: GPL-3.0-only */
/* Big Beat: EUCLID. Three knobs write a rhythm by ear: HITS spread as evenly as they will go over LENGTH steps,
 * turned round by ROTATE. Keep puts the figure on the lane's ordinary step row, where it is edited like any other. */
#ifndef BB_EUCLID_H
#define BB_EUCLID_H
#include "bb_seq.h"

/* Everything Keep can change: the lane and the pattern's step sounds. */
typedef struct {
    bb_lane lane;
    uint8_t lock[BB_LOCKS][BB_LOCK_PARAMS];
    uint8_t lock_used[BB_LOCKS / 8];
} bb_euclid_saved;

/* Is step (0-based) a hit? hits 0..length, length 1..BB_STEPS; rotate moves the figure later, any value. */
int bb_euclid_hit(unsigned hits, unsigned length, int rotate, unsigned step);

/* Keep: the lane takes the figure's length and hits. A step that was already on keeps its accent, ratchet,
 * nudge, condition and sound. A step the figure turns on is a plain hit: always plays, on time, the drum's own
 * sound, whatever that step held before. *undo receives what Undo needs to put it all back. */
void bb_euclid_keep(bb_pattern *p, unsigned lane, unsigned hits, unsigned length, int rotate, bb_euclid_saved *undo);
void bb_euclid_undo(bb_pattern *p, unsigned lane, const bb_euclid_saved *undo);
#endif
