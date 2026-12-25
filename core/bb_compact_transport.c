/* SPDX-License-Identifier: GPL-3.0-only */
#include "bb_compact_transport.h"
#include <string.h>

static void release(bb_compact_transport *t, uint8_t *slot, bb_slots_token *pin)
{
    if (*slot != BB_CT_NONE) bb_slots_unpin(t->pool, *pin);
    *slot = BB_CT_NONE;
    *pin = (bb_slots_token){0};
}

static int select_role(bb_compact_transport *t, unsigned next, uint8_t *slot, bb_slots_token *pin)
{
    bb_slots_token replacement;
    if (!t || !t->pool || next >= BB_SLOTS_COUNT || !bb_slots_pin(t->pool, next, &replacement)) return 0;
    release(t, slot, pin);
    *slot = (uint8_t)next;
    *pin = replacement;
    return 1;
}

int bb_ct_init(bb_compact_transport *t, bb_pattern_slots *pool, unsigned initial, uint32_t bar_ticks)
{
    if (!t || !pool || !bar_ticks || initial >= BB_SLOTS_COUNT) return 0;
    bb_compact_transport next;
    memset(&next, 0, sizeof next);
    next.pool = pool;
    next.bar_ticks = bar_ticks;
    next.playing = next.editing = next.queued = BB_CT_NONE;
    if (!select_role(&next, initial, &next.playing, &next.playing_pin)) return 0;
    if (!select_role(&next, initial, &next.editing, &next.editing_pin)) {
        release(&next, &next.playing, &next.playing_pin);
        return 0;
    }
    *t = next;
    return 1;
}

void bb_ct_close(bb_compact_transport *t)
{
    if (!t || !t->pool) return;
    release(t, &t->playing, &t->playing_pin);
    release(t, &t->editing, &t->editing_pin);
    release(t, &t->queued, &t->queued_pin);
    t->pool = NULL;
    t->running = 0;
}

void bb_ct_start(bb_compact_transport *t)
{
    if (!t || !t->pool) return;
    t->tick = 0;
    t->running = 1;
}

void bb_ct_stop(bb_compact_transport *t)
{
    if (!t || !t->pool) return;
    t->running = 0;
    release(t, &t->queued, &t->queued_pin);
}

int bb_ct_cue(bb_compact_transport *t, unsigned slot)
{
    if (!t || !t->pool) return 0;
    if (t->running) return select_role(t, slot, &t->queued, &t->queued_pin);
    if (!select_role(t, slot, &t->playing, &t->playing_pin)) return 0;
    release(t, &t->queued, &t->queued_pin);
    t->tick = 0;
    return 1;
}

int bb_ct_edit(bb_compact_transport *t, unsigned slot)
{
    if (!t || !t->pool) return 0;
    return select_role(t, slot, &t->editing, &t->editing_pin);
}

int bb_ct_refresh(bb_compact_transport *t, unsigned slot)
{
    if (!t || !t->pool || slot >= BB_SLOTS_COUNT) return 0;
    uint8_t *roles[] = {&t->playing, &t->editing, &t->queued};
    bb_slots_token *pins[] = {&t->playing_pin, &t->editing_pin, &t->queued_pin};
    bb_slots_token replacement[3];
    unsigned acquired = 0;
    for (unsigned i = 0; i < 3; i++) if (*roles[i] == slot) {
        if (!bb_slots_pin(t->pool, slot, &replacement[i])) {
            for (unsigned j = 0; j < i; j++) if (*roles[j] == slot)
                bb_slots_unpin(t->pool, replacement[j]);
            return 0;
        }
        acquired++;
    }
    if (!acquired) return 1;
    for (unsigned i = 0; i < 3; i++) if (*roles[i] == slot) {
        bb_slots_unpin(t->pool, *pins[i]);
        *pins[i] = replacement[i];
    }
    return 1;
}

const bb_pattern_compact_view *bb_ct_edit_view(const bb_compact_transport *t)
{
    return t && t->pool ? bb_slots_view(t->pool, t->editing_pin) : NULL;
}

unsigned bb_ct_tick(bb_compact_transport *t, const bb_live *live, bb_hit out[BB_LANES * 2])
{
    if (!t || !t->pool || !t->running || !out) return 0;
    if (t->tick && t->tick % t->bar_ticks == 0 && t->queued != BB_CT_NONE) {
        release(t, &t->playing, &t->playing_pin);
        t->playing = t->queued;
        t->playing_pin = t->queued_pin; /* transfer ownership of the queued pin */
        t->queued = BB_CT_NONE;
        t->queued_pin = (bb_slots_token){0};
        t->tick = 0;
    }
    const bb_pattern_compact_view *v = bb_slots_view(t->pool, t->playing_pin);
    unsigned n = bb_seq_tick_compact(v, t->tick, live, out);
    t->tick++;
    return n;
}
