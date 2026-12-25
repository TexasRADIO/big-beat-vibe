/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef BB_COMPACT_TRANSPORT_H
#define BB_COMPACT_TRANSPORT_H
#include "bb_pattern_slots.h"

/* Host/prototype transport seam. The owner serializes these operations with
 * pool metadata operations and the audio IRQ. No packing or decoding occurs
 * here. The caller owns the clock and calls tick once per sequencer tick.
 * Each non-NONE role owns one pin, even when the roles share a slot. */
enum { BB_CT_NONE = 255, BB_CT_BAR_TICKS = 16 * BB_STEP_TICKS };
typedef struct {
    bb_pattern_slots *pool;
    bb_slots_token playing_pin, editing_pin, queued_pin;
    uint32_t tick, bar_ticks;
    uint8_t playing, editing, queued, running;
} bb_compact_transport;

int bb_ct_init(bb_compact_transport *t, bb_pattern_slots *pool, unsigned initial, uint32_t bar_ticks);
void bb_ct_close(bb_compact_transport *t);
void bb_ct_start(bb_compact_transport *t);
void bb_ct_stop(bb_compact_transport *t);
/* Cue immediately when stopped, otherwise at the next bar. Missing slots
 * leave the current cue and playing slot unchanged. */
int bb_ct_cue(bb_compact_transport *t, unsigned slot);
int bb_ct_edit(bb_compact_transport *t, unsigned slot);
/* After publishing a new revision, refresh any roles on that slot under
 * the same metadata/audio lock. Failure leaves all role pins unchanged. */
int bb_ct_refresh(bb_compact_transport *t, unsigned slot);
/* Borrowed until the next role change. Copy/unpack outside the audio lock
 * only while holding a separate pin. */
const bb_pattern_compact_view *bb_ct_edit_view(const bb_compact_transport *t);
unsigned bb_ct_tick(bb_compact_transport *t, const bb_live *live, bb_hit out[BB_LANES * 2]);
#endif
