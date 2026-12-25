/* SPDX-License-Identifier: GPL-3.0-only */
/* A bounded, lossless RAM slot codec. Sparse form stores a bitmap and only non-default steps; default lock
 * records are represented by one fill byte. If that cannot preserve the exact pattern or would not save space,
 * the codec uses an explicit dense form. This is intentionally not a persistent save format. */
#include "bb_pattern_compact.h"
#include <string.h>

enum {
    PACK_DENSE = BB_PATTERN_PACK_DENSE,
    PACK_SPARSE = BB_PATTERN_PACK_SPARSE,
    LANE_HEADER_BYTES = 4,
    STEP_BYTES = 5,
    SEED_BYTES = 2,
    STEP_BITMAP_BYTES = (BB_LANES * BB_STEPS + 7) / 8,
    SPARSE_FIXED_BYTES = 1 + BB_LANES * LANE_HEADER_BYTES + SEED_BYTES + STEP_BITMAP_BYTES + 1,
    LOCK_COUNT_BYTES = 1,
    LOCK_RECORD_BYTES = 1 + BB_LOCK_PARAMS
};

_Static_assert(sizeof(bb_step) == 4, "compact step fields changed");
_Static_assert(sizeof(bb_pattern) == BB_PATTERN_RAW_BYTES + BB_LANES * BB_EUCLID + 1, "compact raw pattern size changed");
enum { EUCLID_RECORD = 1 + BB_EUCLID };
static unsigned figures(const bb_pattern *p)
{
    unsigned n = 0;
    for (unsigned l = 0; l < BB_LANES; l++) n += p->euclid[l][BB_EUCLID_HITS] != 0;
    return n;
}
static unsigned figures_size(const bb_pattern *p) { unsigned n = figures(p); return n ? 1u + n * EUCLID_RECORD : 0u; }
/* a figure the sparse form can hold: hits 1..16, steps 1..16, turn below steps (anything else goes dense, exact) */
static int figures_plain(const bb_pattern *p)
{
    for (unsigned l = 0; l < BB_LANES; l++) {
        const uint8_t *e = p->euclid[l];
        if (e[BB_EUCLID_HITS] && (e[BB_EUCLID_HITS] > 16u || !e[BB_EUCLID_STEPS] || e[BB_EUCLID_STEPS] > 16u || e[BB_EUCLID_TURN] >= e[BB_EUCLID_STEPS])) return 0;
    }
    return 1;
}
unsigned bb_pattern_compact_euclid(const uint8_t *src, unsigned bytes, unsigned *lanes)
{
    if (!src || bytes < 2u || src[0] != BB_PATTERN_PACK_SPARSE_EUCLID) return 0;
    unsigned n = src[1], last = 0;
    if (!n || n > BB_LANES || 2u + n * EUCLID_RECORD >= bytes) return 0;
    for (unsigned k = 0; k < n; k++) {
        const uint8_t *r = src + 2u + k * EUCLID_RECORD;
        if (r[0] >= BB_LANES || (k && r[0] <= last) || !r[1] || r[1] > 16u || !r[2] || r[2] > 16u || r[3] >= r[2]) return 0;
        last = r[0];
    }
    if (lanes) *lanes = n;
    return 2u + n * EUCLID_RECORD;
}

static unsigned bit(const uint8_t *bits, unsigned n)
{
    return (bits[n >> 3] >> (n & 7u)) & 1u;
}

static void set_bit(uint8_t *bits, unsigned n)
{
    bits[n >> 3] |= (uint8_t)(1u << (n & 7u));
}

static int lock_is_used(const bb_pattern *p, unsigned i)
{
    return bit(p->lock_used, i) != 0;
}

static int step_is_default(const bb_step *s)
{
    return s->flags == 0 && s->nudge == 0 && s->cond == 0 && s->lock == 0;
}

/* The sparse image records only used locks. Preserve exact bytes only when every unused record shares the
 * canonical all-zero or all-KEEP fill used by current and legacy patterns. Otherwise choose dense mode. */
static int sparse_shape(const bb_pattern *p, unsigned *steps, unsigned *locks, uint8_t *unused_fill)
{
    unsigned nondefault = 0, used = 0;
    int saw_zero = 0, saw_keep = 0;
    for (unsigned l = 0; l < BB_LANES; l++) {
        for (unsigned s = 0; s < BB_STEPS; s++) {
            const bb_step *step = &p->lane[l].step[s];
            if (!step_is_default(step) || p->lane[l].velocity[s]) {
                nondefault++;
                if (step->lock > BB_LOCKS) return 0;
                if (step->lock && !lock_is_used(p, step->lock - 1u)) return 0;
            }
        }
    }
    for (unsigned i = 0; i < BB_LOCKS; i++) {
        if (lock_is_used(p, i)) {
            used++;
            continue;
        }
        for (unsigned k = 0; k < BB_LOCK_PARAMS; k++) {
            if (p->lock[i][k] == 0) saw_zero = 1;
            else if (p->lock[i][k] == BB_LOCK_KEEP) saw_keep = 1;
            else return 0;
        }
    }
    if (saw_zero && saw_keep) return 0;
    *steps = nondefault;
    *locks = used;
    *unused_fill = saw_zero ? 0 : BB_LOCK_KEEP;
    return 1;
}

static unsigned sparse_size(unsigned steps, unsigned locks)
{
    return SPARSE_FIXED_BYTES + steps * STEP_BYTES + LOCK_COUNT_BYTES + locks * LOCK_RECORD_BYTES;
}

/* the image's length and form: sparse while that is shorter than the dense image was before Build 132 */
static unsigned shape(const bb_pattern *p, unsigned *steps, unsigned *locks, uint8_t *fill, int *sparse)
{
    unsigned n = sparse_shape(p, steps, locks, fill) && figures_plain(p) ? sparse_size(*steps, *locks) + figures_size(p) : BB_PATTERN_COMPACT_MAX;
    *sparse = n < BB_PATTERN_COMPACT_MAX;
    return *sparse ? n : BB_PATTERN_COMPACT_MAX + (figures(p) ? BB_LANES * BB_EUCLID : 0u);
}
unsigned bb_pattern_compact_measure(const bb_pattern *p)
{
    if (!p) return 0;
    unsigned steps, locks;
    uint8_t fill;
    int sparse;
    return shape(p, &steps, &locks, &fill, &sparse);
}

static unsigned raw_write(const bb_pattern *p, uint8_t *d)
{
    unsigned n = 0;
    for (unsigned l = 0; l < BB_LANES; l++) {
        d[n++] = p->lane[l].length;
        d[n++] = p->lane[l].rate;
        d[n++] = p->lane[l].mute;
        d[n++] = p->lane[l].pad;
    }
    for (unsigned l = 0; l < BB_LANES; l++) for (unsigned s = 0; s < BB_STEPS; s++) {
        const bb_step *x = &p->lane[l].step[s];
        d[n++] = x->flags;
        d[n++] = (uint8_t)x->nudge;
        d[n++] = x->cond;
        d[n++] = x->lock;
        d[n++] = p->lane[l].velocity[s];
    }
    for (unsigned i = 0; i < BB_LOCKS; i++) for (unsigned k = 0; k < BB_LOCK_PARAMS; k++) d[n++] = p->lock[i][k];
    for (unsigned i = 0; i < BB_LOCKS / 8; i++) d[n++] = p->lock_used[i];
    d[n++] = (uint8_t)p->seed;
    d[n++] = (uint8_t)(p->seed >> 8);
    return n;
}

static void raw_read(bb_pattern *p, const uint8_t *d)
{
    unsigned n = 0;
    for (unsigned l = 0; l < BB_LANES; l++) {
        p->lane[l].length = d[n++];
        p->lane[l].rate = d[n++];
        p->lane[l].mute = d[n++];
        p->lane[l].pad = d[n++];
    }
    for (unsigned l = 0; l < BB_LANES; l++) for (unsigned s = 0; s < BB_STEPS; s++) {
        bb_step *x = &p->lane[l].step[s];
        x->flags = d[n++];
        x->nudge = (int8_t)d[n++];
        x->cond = d[n++];
        x->lock = d[n++];
        p->lane[l].velocity[s] = d[n++];
    }
    for (unsigned i = 0; i < BB_LOCKS; i++) for (unsigned k = 0; k < BB_LOCK_PARAMS; k++) p->lock[i][k] = d[n++];
    for (unsigned i = 0; i < BB_LOCKS / 8; i++) p->lock_used[i] = d[n++];
    p->seed = (uint16_t)d[n++];
    p->seed |= (uint16_t)d[n++] << 8;
}

unsigned bb_pattern_compact_pack(const bb_pattern *p, uint8_t *dst, unsigned capacity)
{
    if (!p || !dst) return 0;
    unsigned steps, locks;
    uint8_t fill;
    int sparse;
    unsigned needed = shape(p, &steps, &locks, &fill, &sparse), figs = figures(p);
    if (capacity < needed) return 0;

    if (!sparse) {
        dst[0] = figs ? BB_PATTERN_PACK_DENSE_EUCLID : PACK_DENSE;
        unsigned n = 1;
        if (figs) { memcpy(dst + n, p->euclid, BB_LANES * BB_EUCLID); n += BB_LANES * BB_EUCLID; }
        raw_write(p, dst + n);
        return needed;
    }

    unsigned n = 0;
    dst[n++] = figs ? BB_PATTERN_PACK_SPARSE_EUCLID : PACK_SPARSE;
    if (figs) {
        dst[n++] = (uint8_t)figs;
        for (unsigned l = 0; l < BB_LANES; l++) if (p->euclid[l][BB_EUCLID_HITS]) { dst[n++] = (uint8_t)l; memcpy(dst + n, p->euclid[l], BB_EUCLID); n += BB_EUCLID; }
    }
    for (unsigned l = 0; l < BB_LANES; l++) {
        dst[n++] = p->lane[l].length;
        dst[n++] = p->lane[l].rate;
        dst[n++] = p->lane[l].mute;
        dst[n++] = p->lane[l].pad;
    }
    dst[n++] = (uint8_t)p->seed;
    dst[n++] = (uint8_t)(p->seed >> 8);

    memset(dst + n, 0, STEP_BITMAP_BYTES);
    unsigned bitmap_at = n;
    n += STEP_BITMAP_BYTES;
    dst[n++] = fill;
    for (unsigned l = 0; l < BB_LANES; l++) for (unsigned s = 0; s < BB_STEPS; s++) {
        const bb_step *x = &p->lane[l].step[s];
        unsigned linear = l * BB_STEPS + s;
        if (step_is_default(x) && !p->lane[l].velocity[s]) continue;
        set_bit(dst + bitmap_at, linear);
        dst[n++] = x->flags;
        dst[n++] = (uint8_t)x->nudge;
        dst[n++] = x->cond;
        dst[n++] = x->lock;
        dst[n++] = p->lane[l].velocity[s];
    }
    dst[n++] = (uint8_t)locks;
    for (unsigned i = 0; i < BB_LOCKS; i++) if (lock_is_used(p, i)) {
        dst[n++] = (uint8_t)i;
        for (unsigned k = 0; k < BB_LOCK_PARAMS; k++) dst[n++] = p->lock[i][k];
    }
    return n;
}

int bb_pattern_compact_unpack(bb_pattern *p, const uint8_t *src, unsigned bytes)
{
    if (!p || !src || bytes < 1) return 0;
    if (src[0] == PACK_DENSE || src[0] == BB_PATTERN_PACK_DENSE_EUCLID) {
        unsigned figs = src[0] == BB_PATTERN_PACK_DENSE_EUCLID ? BB_LANES * BB_EUCLID : 0u;
        if (bytes != BB_PATTERN_COMPACT_MAX + figs) return 0;
        memset(p->euclid, 0, sizeof p->euclid); p->spare = 0;
        if (figs) memcpy(p->euclid, src + 1, figs);
        raw_read(p, src + 1 + figs);
        return 1;
    }
    unsigned head = 1, figs = 0;                                   /* where the 0xA3 body begins, after the figures if any */
    if (src[0] == BB_PATTERN_PACK_SPARSE_EUCLID) { head = bb_pattern_compact_euclid(src, bytes, &figs); if (!head) return 0; }
    else if (src[0] != PACK_SPARSE) return 0;
    const uint8_t *whole = src;
    src += head - 1u; bytes -= head - 1u;                          /* as a 0xA3 image, its tag's place taken by what came before */
    if (bytes < SPARSE_FIXED_BYTES + LOCK_COUNT_BYTES) return 0;

    unsigned n = 1;
    const uint8_t *lane_header = src + n;
    n += BB_LANES * LANE_HEADER_BYTES + SEED_BYTES;
    const uint8_t *bitmap = src + n;
    n += STEP_BITMAP_BYTES;
    uint8_t fill = src[n++];
    if (fill != 0 && fill != BB_LOCK_KEEP) return 0;

    unsigned steps = 0;
    for (unsigned i = 0; i < BB_LANES * BB_STEPS; i++) steps += bit(bitmap, i);
    if (n + steps * STEP_BYTES + LOCK_COUNT_BYTES > bytes) return 0;
    unsigned step_at = n;
    n += steps * STEP_BYTES;
    unsigned locks = src[n++];
    if (locks > BB_LOCKS || n + locks * LOCK_RECORD_BYTES != bytes) return 0;

    uint8_t seen[BB_LOCKS / 8] = {0};
    unsigned prev = BB_LOCKS;
    for (unsigned i = 0; i < locks; i++) {
        unsigned index = src[n + i * LOCK_RECORD_BYTES];
        if (index >= BB_LOCKS || (i && index <= prev) || bit(seen, index)) return 0;
        set_bit(seen, index);
        prev = index;
    }
    unsigned record = step_at;
    for (unsigned i = 0; i < BB_LANES * BB_STEPS; i++) if (bit(bitmap, i)) {
        unsigned lock = src[record + 3];
        if (lock > BB_LOCKS || (lock && !bit(seen, lock - 1u))) return 0;
        record += STEP_BYTES;
    }

    memset(p, 0, sizeof *p);
    memset(p->lock, fill, sizeof p->lock);
    unsigned h = 0;
    for (unsigned l = 0; l < BB_LANES; l++) {
        p->lane[l].length = lane_header[h++];
        p->lane[l].rate = lane_header[h++];
        p->lane[l].mute = lane_header[h++];
        p->lane[l].pad = lane_header[h++];
    }
    p->seed = (uint16_t)lane_header[h++];
    p->seed |= (uint16_t)lane_header[h++] << 8;

    record = step_at;
    for (unsigned i = 0; i < BB_LANES * BB_STEPS; i++) if (bit(bitmap, i)) {
        bb_step *x = &p->lane[i / BB_STEPS].step[i % BB_STEPS];
        x->flags = src[record++];
        x->nudge = (int8_t)src[record++];
        x->cond = src[record++];
        x->lock = src[record++];
        p->lane[i / BB_STEPS].velocity[i % BB_STEPS] = src[record++];
    }
    for (unsigned i = 0; i < locks; i++) {
        unsigned index = src[n + i * LOCK_RECORD_BYTES];
        set_bit(p->lock_used, index);
        for (unsigned k = 0; k < BB_LOCK_PARAMS; k++)
            p->lock[index][k] = src[n + i * LOCK_RECORD_BYTES + 1u + k];
    }
    for (unsigned k = 0; k < figs; k++) { const uint8_t *r = whole + 2u + k * EUCLID_RECORD; memcpy(p->euclid[r[0]], r + 1, BB_EUCLID); }
    return 1;
}
