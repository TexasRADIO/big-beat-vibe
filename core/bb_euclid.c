/* SPDX-License-Identifier: GPL-3.0-only */
#include "bb_euclid.h"
#include <string.h>

int bb_euclid_hit(unsigned hits, unsigned length, int rotate, unsigned step)
{
    if (!length || length > BB_STEPS || step >= length) return 0;
    if (hits > length) hits = length;
    int r = rotate % (int)length;
    unsigned at = (step + length - (unsigned)(r < 0 ? r + (int)length : r)) % length;
    return at * hits % length < hits;
}

void bb_euclid_keep(bb_pattern *p, unsigned lane, unsigned hits, unsigned length, int rotate, bb_euclid_saved *undo)
{
    if (lane >= BB_LANES || !length || length > BB_STEPS) return;
    bb_lane *l = &p->lane[lane];
    if (undo) {
        undo->lane = *l;
        memcpy(undo->lock, p->lock, sizeof undo->lock);
        memcpy(undo->lock_used, p->lock_used, sizeof undo->lock_used);
    }
    l->length = (uint8_t)length;
    for (unsigned s = 0; s < length; s++) {
        bb_step *step = &l->step[s];
        if (!bb_euclid_hit(hits, length, rotate, s)) {
            bb_step_unlock(p, lane, s);
            step->flags &= (uint8_t)~BB_STEP_ON; l->velocity[s] = 0;
            continue;
        }
        if (step->flags & BB_STEP_ON) continue;
        bb_step_unlock(p, lane, s);
        *step = (bb_step){.flags = BB_STEP_ON}; l->velocity[s] = 0;
    }
}

void bb_euclid_undo(bb_pattern *p, unsigned lane, const bb_euclid_saved *undo)
{
    if (lane >= BB_LANES || !undo) return;
    p->lane[lane] = undo->lane;
    memcpy(p->lock, undo->lock, sizeof p->lock);
    memcpy(p->lock_used, undo->lock_used, sizeof p->lock_used);
}

