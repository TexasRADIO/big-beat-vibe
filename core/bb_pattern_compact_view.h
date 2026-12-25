/* SPDX-License-Identifier: GPL-3.0-only */
/* Read-only view of one compact RAM pattern; it never expands a full bb_pattern. */
#ifndef BB_PATTERN_COMPACT_VIEW_H
#define BB_PATTERN_COMPACT_VIEW_H
#include "bb_pattern_compact.h"

typedef struct {
    const uint8_t *data;
    uint16_t bytes;
    uint16_t base;
    uint16_t step_offset;
    uint16_t lock_offset;
    uint16_t seed_offset;
    uint16_t lock_used_offset;
    uint16_t lane_step_rank[BB_LANES];
    uint8_t lock_count;
    uint8_t sparse;
    uint8_t unused_fill;
} bb_pattern_compact_view;

typedef struct {
    uint8_t length, rate, mute, pad;
} bb_pattern_lane_header;

/* Init validates the encoded image without allocating or expanding a pattern. On failure, *view is unchanged.
 * A view borrows its bytes and is invalid as soon as those bytes move or change. */
int bb_pattern_compact_view_init(bb_pattern_compact_view *view, const uint8_t *data, unsigned bytes);
int bb_pattern_compact_view_lane(const bb_pattern_compact_view *view, unsigned lane,
                                 bb_pattern_lane_header *header);
int bb_pattern_compact_view_step(const bb_pattern_compact_view *view, unsigned lane, unsigned step, bb_step *out);
/* Cheap conservative test for scheduling. Zero proves the step cannot sound.
 * One may include sparse records with non-ON metadata. */
int bb_pattern_compact_view_may_have_step(const bb_pattern_compact_view *view, unsigned lane, unsigned step);
/* Raw velocity includes the slide bit. */
int bb_pattern_compact_view_step_value(const bb_pattern_compact_view *view, unsigned lane, unsigned step, bb_step *out, uint8_t *velocity);
/* Lock indices are the same 1-based IDs carried by bb_step.lock. */
int bb_pattern_compact_view_lock(const bb_pattern_compact_view *view, unsigned lock_index,
                                 uint8_t out[BB_LOCK_PARAMS]);
int bb_pattern_compact_view_lock_used(const bb_pattern_compact_view *view, unsigned lock_index);
int bb_pattern_compact_view_seed(const bb_pattern_compact_view *view, uint16_t *seed);
int bb_pattern_compact_view_euclid(const bb_pattern_compact_view *view, unsigned lane,
                                  uint8_t out[BB_EUCLID]);

/* Sequencer path for a validated view; equivalent to bb_seq_tick without expanding a bb_pattern. */
unsigned bb_seq_tick_compact(const bb_pattern_compact_view *view, uint32_t tick, const bb_live *live,
                             bb_hit out[BB_LANES * 2]);

#endif
