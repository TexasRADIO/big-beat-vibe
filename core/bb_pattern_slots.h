/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef BB_PATTERN_SLOTS_H
#define BB_PATTERN_SLOTS_H
#include "bb_pattern_compact_view.h"

/* RAM-only immutable images for independent playing, editing and queued slots.
 * One foreground producer. Serialize metadata operations with the audio IRQ
 * (or use the same mutex on a host). The pool must not move after initialization.
 * Never hold that lock while packing,
 * validating or copying bytes. A successful pin must be released exactly once.
 */
enum { BB_SLOTS_COUNT = 16, BB_SLOTS_BYTES = 24 * 1024, BB_SLOTS_BLOCKS = 32 };
typedef struct { uint32_t serial; uint8_t block; } bb_slots_token;
typedef struct {
    bb_pattern_compact_view view;
    uint32_t serial, revision;
    uint16_t offset, bytes, pins;
    uint8_t state, slot, loop;
} bb_slots_block;
typedef struct {
    bb_slots_block block[BB_SLOTS_BLOCKS];
    uint32_t revision[BB_SLOTS_COUNT], serial;
    uint8_t current[BB_SLOTS_COUNT]; /* block index + 1, zero means empty */
    uint8_t data[BB_SLOTS_BYTES];
} bb_pattern_slots;

void bb_slots_init(bb_pattern_slots *p);
/* Move live images together in address order. Requires exclusive access and no
 * pins, reservations or retired images. Failure leaves the pool unchanged.
 * Borrowed views/pointers are invalidated by success; revisions stay the same. */
int bb_slots_compact(bb_pattern_slots *p);
/* Replace an unpinned live image when the new sparse encoding fits the pool.
 * Growth may compact and move other images, so it requires no pins or
 * reservations anywhere. Requires exclusive access and a separate, stable
 * source pattern. A same-size or smaller replacement makes pending
 * reservations for this slot stale. */
int bb_slots_replace(bb_pattern_slots *p, unsigned slot, const bb_pattern *src, unsigned loop);
/* Reserve under the metadata lock. Failure leaves all slots unchanged. */
int bb_slots_reserve(bb_pattern_slots *p, unsigned slot, unsigned bytes, unsigned loop, bb_slots_token *ticket);
/* Foreground only, outside the lock. No concurrent cancel/publish of this ticket.
 * Fill once from a separately packed pattern.
 * src must be separate from the pool. On failure the ticket remains reserved. */
int bb_slots_fill(bb_pattern_slots *p, bb_slots_token ticket, const uint8_t *src, unsigned bytes);
/* Pack directly into a reserved block. The source pattern must not overlap the pool. */
int bb_slots_pack(bb_pattern_slots *p, bb_slots_token ticket, const bb_pattern *src);
/* Publish or cancel under the metadata lock. A stale reservation cannot
 * overwrite a slot changed since reservation. Existing pins remain valid. */
int bb_slots_publish(bb_pattern_slots *p, bb_slots_token ticket);
int bb_slots_cancel(bb_pattern_slots *p, bb_slots_token ticket);
/* Remove a slot under the metadata lock. Existing pins remain readable. */
int bb_slots_drop(bb_pattern_slots *p, unsigned slot);
/* Pin and obtain the view under the metadata lock. Reading the returned view
 * needs no lock while the pin is held. It remains valid through unpin, even
 * across publication. A token must not be copied into additional owners. */
int bb_slots_pin(bb_pattern_slots *p, unsigned slot, bb_slots_token *pin);
const bb_pattern_compact_view *bb_slots_view(const bb_pattern_slots *p, bb_slots_token pin);
/* Loop length in steps (zero means whole bars), from the same pinned revision. */
int bb_slots_loop(const bb_pattern_slots *p, bb_slots_token pin, unsigned *loop);
int bb_slots_unpin(bb_pattern_slots *p, bb_slots_token pin);
#endif
