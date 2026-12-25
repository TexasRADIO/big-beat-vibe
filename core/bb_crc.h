/* SPDX-License-Identifier: GPL-3.0-only */
/* The one CRC-32 (IEEE, reflected, 0xEDB88320) and the little-endian words of everything that is saved or sent:
 * the saved set (bb_store.c), its slots (bb_slots.c), the editor's snapshot (bb_edit.c) and the tests. Until
 * 7 December 2026 each had a copy of its own (the firmware audit). In a header, so no build list changes. */
#ifndef BB_CRC_H
#define BB_CRC_H
#include <stdint.h>
/* Goes on from `c` (begin with 0xFFFFFFFF; the CRC is the complement of the last value). */
static inline uint32_t bb_crc32_more(uint32_t c, const uint8_t *p, uint32_t n)
{
    while (n--) { c ^= *p++; for (unsigned b = 0; b < 8; b++) c = c >> 1 ^ (0xEDB88320u & (0u - (c & 1u))); }
    return c;
}
static inline uint32_t bb_crc32(const uint8_t *p, uint32_t n) { return ~bb_crc32_more(0xFFFFFFFFu, p, n); }
/* The same over p[0..n) but for the bytes from `lo` up to `hi` (a header's own CRC and what follows it). */
static inline uint32_t bb_crc32_but(const uint8_t *p, uint32_t n, uint32_t lo, uint32_t hi)
{
    uint32_t c = bb_crc32_more(0xFFFFFFFFu, p, n < lo ? n : lo);
    return ~(n > hi ? bb_crc32_more(c, p + hi, n - hi) : c);
}
static inline uint32_t bb_get32(const uint8_t *p) { return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static inline void bb_put32(uint8_t *p, uint32_t n) { p[0] = (uint8_t)n; p[1] = (uint8_t)(n >> 8); p[2] = (uint8_t)(n >> 16); p[3] = (uint8_t)(n >> 24); }
#endif
