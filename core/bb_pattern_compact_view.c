/* SPDX-License-Identifier: GPL-3.0-only */
/* Indexed access to compact patterns for runtime consumers that cannot afford a full-pattern cache. */
#include "bb_pattern_compact_view.h"
#include <string.h>

enum {
    PACK_DENSE = BB_PATTERN_PACK_DENSE,
    PACK_SPARSE = BB_PATTERN_PACK_SPARSE,
    LANE_HEADER_BYTES = 4,
    STEP_BYTES = 5,
    SEED_BYTES = 2,
    STEP_BITMAP_BYTES = (BB_LANES * BB_STEPS + 7) / 8,
    SPARSE_FIXED_BYTES = 1 + BB_LANES * LANE_HEADER_BYTES + SEED_BYTES + STEP_BITMAP_BYTES + 1,
    LOCK_RECORD_BYTES = 1 + BB_LOCK_PARAMS
};

_Static_assert(sizeof(bb_step) == 4, "compact step fields changed");

static unsigned bit(const uint8_t *bits, unsigned n)
{
    return (bits[n >> 3] >> (n & 7u)) & 1u;
}

static unsigned popcount8(uint8_t x)
{
    x = (uint8_t)(x - ((x >> 1) & 0x55u));
    x = (uint8_t)((x & 0x33u) + ((x >> 2) & 0x33u));
    return (unsigned)((x + (x >> 4)) & 0x0Fu);
}

static void read_step(const uint8_t *p, bb_step *out, uint8_t *velocity)
{
    out->flags = p[0];
    out->nudge = (int8_t)p[1];
    out->cond = p[2];
    out->lock = p[3];
    if (velocity) *velocity = p[4];
}

int bb_pattern_compact_view_init(bb_pattern_compact_view *view, const uint8_t *data, unsigned bytes)
{
    if (!view || !data || !bytes || bytes > UINT16_MAX) return 0;
    bb_pattern_compact_view next;
    memset(&next, 0, sizeof next);
    next.data = data;
    next.bytes = (uint16_t)bytes;
    if (data[0] == BB_PATTERN_PACK_SPARSE_EUCLID) {
        unsigned head = bb_pattern_compact_euclid(data, bytes, 0);
        if (!head) return 0;
        next.base = (uint16_t)(head - 1u);
        data += next.base;
        bytes -= next.base;
    }

    if (!next.base && (data[0] == PACK_DENSE || data[0] == BB_PATTERN_PACK_DENSE_EUCLID)) {
        unsigned figures = data[0] == BB_PATTERN_PACK_DENSE_EUCLID ? BB_LANES * BB_EUCLID : 0u;
        unsigned prefix = 1u + figures;
        if (bytes != prefix + BB_PATTERN_RAW_BYTES) return 0;
        next.base = (uint16_t)figures; /* dense lane headers start after the A4 figure block */
        next.sparse = 0;
        next.step_offset = (uint16_t)(prefix + BB_LANES * LANE_HEADER_BYTES);
        next.lock_offset = (uint16_t)(next.step_offset + BB_LANES * BB_STEPS * STEP_BYTES);
        next.lock_used_offset = (uint16_t)(next.lock_offset + BB_LOCKS * BB_LOCK_PARAMS);
        next.seed_offset = (uint16_t)(prefix + BB_PATTERN_RAW_BYTES - SEED_BYTES);
        *view = next;
        return 1;
    }
    /* A figure prefix replaces the sparse tag. data[0] is then the final
     * figure's turn byte, occupying the tag's logical position. */
    if ((!next.base && data[0] != PACK_SPARSE) || bytes < SPARSE_FIXED_BYTES + 1u) return 0;

    unsigned n = 1u + BB_LANES * LANE_HEADER_BYTES + SEED_BYTES;
    const uint8_t *bitmap = data + n;
    n += STEP_BITMAP_BYTES;
    uint8_t fill = data[n++];
    if (fill != 0 && fill != BB_LOCK_KEEP) return 0;

    unsigned step_count = 0;
    for (unsigned i = 0; i < STEP_BITMAP_BYTES; i++) step_count += popcount8(bitmap[i]);
    unsigned step_bytes = step_count * STEP_BYTES;
    if (n > bytes || step_bytes > bytes - n || bytes - n - step_bytes < 1u) return 0;
    unsigned lock_count_at = n + step_bytes;
    unsigned lock_count = data[lock_count_at];
    if (lock_count > BB_LOCKS) return 0;
    unsigned lock_offset = lock_count_at + 1u;
    if (lock_count > (bytes - lock_offset) / LOCK_RECORD_BYTES ||
        lock_offset + lock_count * LOCK_RECORD_BYTES != bytes) return 0;

    uint8_t seen[BB_LOCKS / 8] = {0};
    unsigned previous = BB_LOCKS;
    for (unsigned i = 0; i < lock_count; i++) {
        unsigned id = data[lock_offset + i * LOCK_RECORD_BYTES];
        if (id >= BB_LOCKS || (i && id <= previous) || bit(seen, id)) return 0;
        seen[id >> 3] |= (uint8_t)(1u << (id & 7u));
        previous = id;
    }

    unsigned record = n;
    for (unsigned i = 0; i < BB_LANES * BB_STEPS; i++) if (bit(bitmap, i)) {
        unsigned lock = data[record + 3u];
        if (lock > BB_LOCKS || (lock && !bit(seen, lock - 1u))) return 0;
        record += STEP_BYTES;
    }

    next.sparse = 1;
    next.step_offset = (uint16_t)(next.base + n);

    next.lock_offset = (uint16_t)(next.base + lock_offset);
    next.seed_offset = (uint16_t)(next.base + 1u + BB_LANES * LANE_HEADER_BYTES);
    next.lock_count = (uint8_t)lock_count;
    next.unused_fill = fill;
    unsigned base = 0;
    for (unsigned lane = 0; lane < BB_LANES; lane++) {
        next.lane_step_rank[lane] = (uint16_t)base;
        unsigned first_bit = lane * BB_STEPS;
        for (unsigned b = 0; b < BB_STEPS / 8; b++) base += popcount8(bitmap[(first_bit >> 3) + b]);
    }
    *view = next;
    return 1;
}

int bb_pattern_compact_view_lane(const bb_pattern_compact_view *view, unsigned lane,
                                 bb_pattern_lane_header *header)
{
    if (!view || !view->data || !header || lane >= BB_LANES) return 0;
    const uint8_t *p = view->data + view->base + 1u + lane * LANE_HEADER_BYTES;
    header->length = p[0];
    header->rate = p[1];
    header->mute = p[2];
    header->pad = p[3];
    return 1;
}

int bb_pattern_compact_view_may_have_step(const bb_pattern_compact_view *view, unsigned lane, unsigned step)
{
    if (!view || !view->data || lane >= BB_LANES || step >= BB_STEPS) return 0;
    unsigned linear = lane * BB_STEPS + step;
    if (!view->sparse) return !!(view->data[view->step_offset + linear * STEP_BYTES] & BB_STEP_ON);
    const uint8_t *bitmap = view->data + view->base + BB_PATTERN_COMPACT_BITMAP_OFFSET;
    return bit(bitmap, linear) != 0;
}

int bb_pattern_compact_view_step_value(const bb_pattern_compact_view *view, unsigned lane, unsigned step, bb_step *out, uint8_t *velocity)
{
    if (!view || !view->data || !out || lane >= BB_LANES || step >= BB_STEPS) return 0;
    if (!view->sparse) {
        unsigned linear = lane * BB_STEPS + step;
        read_step(view->data + view->step_offset + linear * STEP_BYTES, out, velocity);
        return 1;
    }

    const uint8_t *bitmap = view->data + view->base + BB_PATTERN_COMPACT_BITMAP_OFFSET;
    unsigned first_bit = lane * BB_STEPS;
    unsigned byte_in_lane = step >> 3;
    const uint8_t *lane_bits = bitmap + (first_bit >> 3);
    unsigned rank = view->lane_step_rank[lane];
    for (unsigned b = 0; b < byte_in_lane; b++) rank += popcount8(lane_bits[b]);
    unsigned bit_in_byte = step & 7u;
    uint8_t prefix_mask = (uint8_t)((1u << bit_in_byte) - 1u);
    rank += popcount8((uint8_t)(lane_bits[byte_in_lane] & prefix_mask));
    if (!bit(lane_bits, step)) {
        *out = (bb_step){0};
        if (velocity) *velocity = 0;
        return 1;
    }
    read_step(view->data + view->step_offset + rank * STEP_BYTES, out, velocity);
    return 1;
}

int bb_pattern_compact_view_step(const bb_pattern_compact_view *view, unsigned lane, unsigned step, bb_step *out)
{
    return bb_pattern_compact_view_step_value(view, lane, step, out, NULL);
}

int bb_pattern_compact_view_lock(const bb_pattern_compact_view *view, unsigned lock_index,
                                 uint8_t out[BB_LOCK_PARAMS])
{
    if (!view || !view->data || !out || !lock_index || lock_index > BB_LOCKS) return 0;
    if (!view->sparse) {
        const uint8_t *p = view->data + view->lock_offset + (lock_index - 1u) * BB_LOCK_PARAMS;
        memcpy(out, p, BB_LOCK_PARAMS);
        return 1;
    }

    unsigned target = lock_index - 1u;
    unsigned low = 0, high = view->lock_count;
    while (low < high) {
        unsigned mid = low + (high - low) / 2u;
        unsigned id = view->data[view->lock_offset + mid * LOCK_RECORD_BYTES];
        if (id < target) low = mid + 1u;
        else high = mid;
    }
    if (low >= view->lock_count || view->data[view->lock_offset + low * LOCK_RECORD_BYTES] != target) {
        memset(out, view->unused_fill, BB_LOCK_PARAMS);
        return 1;
    }
    memcpy(out, view->data + view->lock_offset + low * LOCK_RECORD_BYTES + 1u, BB_LOCK_PARAMS);
    return 1;
}

int bb_pattern_compact_view_lock_used(const bb_pattern_compact_view *view, unsigned lock_index)
{
    if (!view || !view->data || !lock_index || lock_index > BB_LOCKS) return 0;
    unsigned id = lock_index - 1u;
    if (!view->sparse) return bit(view->data + view->lock_used_offset, id) != 0;
    unsigned low = 0, high = view->lock_count;
    while (low < high) {
        unsigned mid = low + (high - low) / 2u;
        unsigned found = view->data[view->lock_offset + mid * LOCK_RECORD_BYTES];
        if (found < id) low = mid + 1u;
        else high = mid;
    }
    return low < view->lock_count && view->data[view->lock_offset + low * LOCK_RECORD_BYTES] == id;
}

int bb_pattern_compact_view_seed(const bb_pattern_compact_view *view, uint16_t *seed)
{
    if (!view || !view->data || !seed) return 0;
    *seed = (uint16_t)view->data[view->seed_offset] | (uint16_t)view->data[view->seed_offset + 1u] << 8;
    return 1;
}

int bb_pattern_compact_view_euclid(const bb_pattern_compact_view *view, unsigned lane, uint8_t out[BB_EUCLID])
{
    if (!view || !view->data || !out || lane >= BB_LANES) return 0;
    memset(out, 0, BB_EUCLID);
    if (view->data[0] == BB_PATTERN_PACK_DENSE_EUCLID) {
        memcpy(out, view->data + 1u + lane * BB_EUCLID, BB_EUCLID);
    } else if (view->data[0] == BB_PATTERN_PACK_SPARSE_EUCLID) {
        unsigned count = view->data[1];
        for (unsigned k = 0; k < count; k++) {
            const uint8_t *record = view->data + 2u + k * (1u + BB_EUCLID);
            if (record[0] == lane) {
                memcpy(out, record + 1u, BB_EUCLID);
                break;
            }
        }
    }
    return 1;
}
