/* SPDX-License-Identifier: GPL-3.0-only */
/* Adapter for the sixteen-place RAM bank. The panel retains its eight shortcuts.
 * The foreground alone mutates this bank. The audio interrupt uses the separate
 * full-pattern stage, exactly as in the original bank. No pin crosses an
 * adapter call. A returned data pointer remains valid until the next mutation. */
#include "bb_pattern_slots.h"
_Static_assert((int)BB_PATTERNS == (int)BB_SLOTS_COUNT, "bank and pool slot counts must match");

#if defined(__APPLE__)
static bb_pattern_slots pool;
#else
static bb_pattern_slots pool __attribute__((section(".pool"), aligned(16)));
#endif
static bb_pattern stage;
static bb_slots_token active_pin;
static const bb_pattern_compact_view * volatile active_view;
static uint8_t active_slot = 0xFFu;

bb_pattern *bb_bank_stage(void) { return &stage; }
void bb_bank_active_clear(void)
{
    const bb_pattern_compact_view *old = active_view;
    active_view = 0;
    if (old) (void)bb_slots_unpin(&pool, active_pin);
    active_pin = (bb_slots_token){0};
    active_slot = 0xFFu;
}
int bb_bank_active_set(unsigned slot)
{
    bb_slots_token next;
    if (slot >= BB_PATTERNS || !bb_slots_pin(&pool, slot, &next)) return 0;
    const bb_pattern_compact_view *view = bb_slots_view(&pool, next);
    if (!view) { (void)bb_slots_unpin(&pool, next); return 0; }
    const bb_pattern_compact_view *old = active_view;
    bb_slots_token old_pin = active_pin;
    active_pin = next;
    active_view = view;
    active_slot = (uint8_t)slot;
    if (old) (void)bb_slots_unpin(&pool, old_pin);
    return 1;
}
const bb_pattern_compact_view *bb_bank_active_view(void) { return active_view; }
void bb_bank_clear(void) { bb_bank_active_clear(); bb_slots_init(&pool); }
int bb_bank_has(unsigned slot) { return slot < BB_PATTERNS && pool.current[slot] != 0; }

const uint8_t *bb_bank_data(unsigned slot, unsigned *loop)
{
    bb_slots_token pin;
    if (slot >= BB_PATTERNS || !bb_slots_pin(&pool, slot, &pin)) return 0;
    const bb_pattern_compact_view *view = bb_slots_view(&pool, pin);
    const uint8_t *data = view ? view->data : 0;
    if (loop && !bb_slots_loop(&pool, pin, loop)) data = 0;
    bb_slots_unpin(&pool, pin);
    return data;
}

unsigned bb_bank_bytes(unsigned slot)
{
    if (!bb_bank_has(slot)) return 0;
    return pool.block[pool.current[slot] - 1u].bytes;
}
unsigned bb_bank_used(void)
{
    unsigned used = 0;
    for (unsigned i = 0; i < BB_PATTERNS; i++) used += bb_bank_bytes(i);
    return used;
}
void bb_bank_drop(unsigned slot)
{
    if (active_view && active_slot == slot) bb_bank_active_clear();
    if (slot < BB_PATTERNS) (void)bb_slots_drop(&pool, slot);
}
static int finish(bb_slots_token ticket, int filled)
{
    if (filled && bb_slots_publish(&pool, ticket)) return 1;
    (void)bb_slots_cancel(&pool, ticket);
    return 0;
}
int bb_bank_put(unsigned slot, const bb_pattern *p, unsigned loop)
{
    if (slot >= BB_PATTERNS || !p) return 0;
    unsigned bytes = bb_pattern_compact_measure(p);
    bb_slots_token ticket;
    if (!bytes || bytes >= BB_PATTERN_COMPACT_MAX || loop > BB_STEPS) return 0;
    if (!bb_slots_reserve(&pool, slot, bytes, loop, &ticket)) {
        /* This adapter never retains pins across calls. Compact only after
         * allocation fails, so ordinary edits do not move other patterns. */
        if (!bb_slots_compact(&pool)) return 0;
        if (!bb_slots_reserve(&pool, slot, bytes, loop, &ticket))
            return bb_slots_replace(&pool, slot, p, loop);
    }
    return finish(ticket, bb_slots_pack(&pool, ticket, p));
}
int bb_bank_put_bytes(unsigned slot, const uint8_t *src, unsigned bytes, unsigned loop)
{
    bb_slots_token ticket;
    if (slot >= BB_PATTERNS || !bb_bank_valid(src, bytes) ||
        !bb_slots_reserve(&pool, slot, bytes, loop, &ticket)) return 0;
    return finish(ticket, bb_slots_fill(&pool, ticket, src, bytes));
}
int bb_bank_get(unsigned slot, bb_pattern *p, unsigned *loop)
{
    unsigned bytes = bb_bank_bytes(slot);
    const uint8_t *data = bb_bank_data(slot, loop);
    return data && p && bb_pattern_compact_unpack(p, data, bytes);
}
