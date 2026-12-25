/* SPDX-License-Identifier: GPL-3.0-only */
#include "bb_patterns.h"
#include "bb_pattern_compact.h"
#include <string.h>

int bb_bank_valid(const uint8_t *src, unsigned bytes)
{
    enum { HEAD = 1 + BB_LANES * 4 + 2, MAP = (BB_LANES * BB_STEPS + 7) / 8 };
    if (!src || bytes >= BB_PATTERN_COMPACT_MAX) return 0;
    if (src[0] == BB_PATTERN_PACK_SPARSE_EUCLID) {                 /* Build 132: figures first, then the image as before */
        unsigned head = bb_pattern_compact_euclid(src, bytes, 0);
        if (!head) return 0;
        src += head - 1u; bytes -= head - 1u;
    } else if (src[0] != BB_PATTERN_PACK_SPARSE) return 0;
    if (bytes < HEAD + MAP + 2u) return 0;
    for (unsigned i = 0; i < BB_LANES; i++) {
        const uint8_t *l = src + 1 + i * 4u;
        unsigned r = l[1];
        if (!l[0] || l[0] > BB_STEPS || l[2] > 1 || l[3] ||
            (r != BB_RATE_X2 && r != BB_RATE_TRIPLET && r != BB_RATE_X1 && r != BB_RATE_DOTTED && r != BB_RATE_HALF)) return 0;
    }
    const uint8_t *map = src + HEAD;
    unsigned fill = src[HEAD + MAP], steps = 0;
    if (fill != 0 && fill != BB_LOCK_KEEP) return 0;
    for (unsigned i = 0; i < BB_LANES * BB_STEPS; i++) steps += map[i >> 3] >> (i & 7u) & 1u;
    unsigned at = HEAD + MAP + 1u;
    if (at + steps * 5u + 1u > bytes) return 0;
    const uint8_t *step = src + at, *locks = step + steps * 5u;
    if (locks[0] > BB_LOCKS || at + steps * 5u + 1u + locks[0] * (1u + BB_LOCK_PARAMS) != bytes) return 0;
    uint8_t used[BB_LOCKS / 8] = {0};
    for (unsigned k = 0, last = 0; k < locks[0]; k++) {
        const uint8_t *v = locks + 1 + k * (1u + BB_LOCK_PARAMS);
        if (v[0] >= BB_LOCKS || (k && v[0] <= last)) return 0;
        last = v[0]; used[v[0] >> 3] |= (uint8_t)(1u << (v[0] & 7u));
        for (unsigned j = 0; j < BB_LOCK_FX_LO; j++) if (v[1 + j] > 127 && v[1 + j] != BB_LOCK_KEEP) return 0;
    }
    for (unsigned k = 0; k < steps; k++) {
        const uint8_t *x = step + k * 5u;
        int nudge = (int8_t)x[1];
        if (nudge < -BB_NUDGE || nudge > BB_NUDGE || x[3] > BB_LOCKS || (x[3] && !(used[(x[3] - 1u) >> 3] >> ((x[3] - 1u) & 7u) & 1u))) return 0;
        if (x[4] && !(x[0] & BB_STEP_ON)) return 0;
    }
    return 1;
}
#if defined(BB_PATTERN_POOL) && BB_PATTERN_POOL
#include "bb_pattern_pool_bank.inc"
#else
static struct {
    uint16_t at[BB_PATTERNS], len[BB_PATTERNS], used;
    uint8_t loop[BB_PATTERNS];
    uint8_t data[BB_BANK_BYTES];
} bank;
static bb_pattern stage;

bb_pattern *bb_bank_stage(void) { return &stage; }
void bb_bank_clear(void) { memset(bank.at, 0, sizeof bank.at); memset(bank.len, 0, sizeof bank.len); memset(bank.loop, 0, sizeof bank.loop); bank.used = 0; }
int bb_bank_has(unsigned slot) { return slot < BB_PATTERNS && bank.len[slot] != 0; }
unsigned bb_bank_used(void) { return bank.used; }
unsigned bb_bank_bytes(unsigned slot) { return slot < BB_PATTERNS ? bank.len[slot] : 0u; }
const uint8_t *bb_bank_data(unsigned slot, unsigned *loop)
{
    if (!bb_bank_has(slot)) return 0;
    if (loop) *loop = bank.loop[slot];
    return bank.data + bank.at[slot];
}
void bb_bank_drop(unsigned slot)
{
    if (!bb_bank_has(slot)) return;
    unsigned at = bank.at[slot], len = bank.len[slot];
    memmove(bank.data + at, bank.data + at + len, bank.used - at - len);
    for (unsigned i = 0; i < BB_PATTERNS; i++) if (bank.len[i] && bank.at[i] > at) bank.at[i] = (uint16_t)(bank.at[i] - len);
    bank.used = (uint16_t)(bank.used - len); bank.len[slot] = 0; bank.at[slot] = 0; bank.loop[slot] = 0;
}
int bb_bank_put(unsigned slot, const bb_pattern *p, unsigned loop)
{
    if (slot >= BB_PATTERNS || !p) return 0;
    unsigned size = bb_pattern_compact_measure(p);
    if (!size || size >= BB_PATTERN_COMPACT_MAX || bank.used - bank.len[slot] + size > BB_BANK_BYTES) return 0;
    bb_bank_drop(slot);
    if (bb_pattern_compact_pack(p, bank.data + bank.used, BB_BANK_BYTES - bank.used) != size) return 0;   /* cannot be: measured above */
    bank.at[slot] = bank.used; bank.len[slot] = (uint16_t)size; bank.loop[slot] = (uint8_t)loop; bank.used = (uint16_t)(bank.used + size);
    return 1;
}
/* Compact bytes from outside (a saved set, a file): the sparse form only, whole, every step's values within what the
 * instrument and the saved set allow of a pattern of their own (core/bb_store.c, walk_compact), every step's own
 * values there. Read where they lie: nothing is unpacked, so this can be asked at any time. */
int bb_bank_put_bytes(unsigned slot, const uint8_t *src, unsigned bytes, unsigned loop)
{
    if (slot >= BB_PATTERNS || !bb_bank_valid(src, bytes) || bank.used - bank.len[slot] + bytes > BB_BANK_BYTES) return 0;
    bb_bank_drop(slot);
    memcpy(bank.data + bank.used, src, bytes);
    bank.at[slot] = bank.used; bank.len[slot] = (uint16_t)bytes; bank.loop[slot] = (uint8_t)loop; bank.used = (uint16_t)(bank.used + bytes);
    return 1;
}
int bb_bank_get(unsigned slot, bb_pattern *p, unsigned *loop)
{
    if (!bb_bank_has(slot) || !p) return 0;
    if (loop) *loop = bank.loop[slot];
    return bb_pattern_compact_unpack(p, bank.data + bank.at[slot], bank.len[slot]);
}

#endif
