/* SPDX-License-Identifier: GPL-3.0-only */
/* Prototype-only lossless RAM representation for a saved pattern slot.
 * This is not a persistent/on-flash format and does not allocate memory. */
#ifndef BB_PATTERN_COMPACT_H
#define BB_PATTERN_COMPACT_H
#include "bb_seq.h"

enum {
    BB_PATTERN_RAW_BYTES = BB_LANES * 4 + BB_LANES * BB_STEPS * 5 +
                           BB_LOCKS * BB_LOCK_PARAMS + BB_LOCKS / 8 + 2,
    BB_PATTERN_COMPACT_BITMAP_OFFSET = 1 + BB_LANES * 4 + 2,
    BB_PATTERN_COMPACT_MAX = BB_PATTERN_RAW_BYTES + 1,   /* an image this long or longer is the dense form */
    BB_PATTERN_PACK_DENSE = 0xA2, BB_PATTERN_PACK_SPARSE = 0xA3,
    /* Build 132: a pattern with a Euclid figure on some lane. 0xA4: the dense image, then every lane's three bytes
     * (hits, steps, turn). 0xA5: the sparse image, then a count and that many of (lane, hits, steps, turn), lanes
     * rising, hits 1..16. A pattern with no figure is written 0xA2 or 0xA3, byte for byte as before Build 132. */
    BB_PATTERN_PACK_DENSE_EUCLID = 0xA4, BB_PATTERN_PACK_SPARSE_EUCLID = 0xA5,
    BB_PATTERN_COMPACT_ROOM = BB_PATTERN_COMPACT_MAX + BB_LANES * BB_EUCLID   /* the longest image there is */
};
/* The figures at the end of a sparse image of `bytes` whose tag is 0xA5: where they start (the 0xA3 body is the
 * bytes before), or 0 if they are not well formed. *lanes: how many. */
unsigned bb_pattern_compact_euclid(const uint8_t *src, unsigned bytes, unsigned *lanes);

/* Return the exact encoded size, or 0 for a null pattern. No memory is allocated. */
unsigned bb_pattern_compact_measure(const bb_pattern *pattern);
/* Encode into caller-owned RAM. dst must not overlap pattern. Returns bytes written, or 0 without writing
 * if capacity is short. */
unsigned bb_pattern_compact_pack(const bb_pattern *pattern, uint8_t *dst, unsigned capacity);
/* Decode one complete slot image. Rejects malformed, truncated, oversized or trailing data. */
int bb_pattern_compact_unpack(bb_pattern *pattern, const uint8_t *src, unsigned bytes);
#endif
