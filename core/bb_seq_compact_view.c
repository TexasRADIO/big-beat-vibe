/* SPDX-License-Identifier: GPL-3.0-only */
/* Sequencer tick over a validated compact view; independent of the expanded-pattern hot path. */
#include "bb_pattern_compact_view.h"
#include <string.h>

static unsigned chance_seed(uint16_t seed, unsigned lane, unsigned step, uint32_t pass)
{
    uint32_t x = seed * 0x9E3779B1u ^ (lane * 73u + step) * 0x85EBCA6Bu ^ pass * 0xC2B2AE35u;
    x ^= x >> 15; x *= 0x2C1B3C6Du; x ^= x >> 12; x *= 0x297A2D39u; x ^= x >> 15;
    return x & 31u;
}

static int step_plays(uint16_t seed, const bb_step *s, unsigned lane, unsigned step,
                      uint32_t pass, const bb_live *live)
{
    if (!(s->flags & BB_STEP_ON)) return 0;
    unsigned arg = s->cond & 31u;
    switch (s->cond & 0xE0u) {
    case BB_COND_CHANCE: return chance_seed(seed, lane, step, pass) < arg;
    case BB_COND_CYCLE: return pass % ((arg & 7u) + 2u) == (arg >> 3);
    case 7u << 5: return pass % ((arg & 7u) + 2u) == (arg >> 3) + 4u;
    case BB_COND_FIRST: return pass == 0;
    case BB_COND_FILL: return live && live->fill;
    case BB_COND_NOT_FILL: return !(live && live->fill);
    case BB_COND_LAST: return live && live->last_pass;
    default: return 1;
    }
}

static int heard_nudge(const bb_step *s, const bb_live *live)
{
    if (!(s->flags & BB_STEP_PLAYED) || !live) return s->nudge;
    return s->nudge * (int)live->played / 127;
}

static int euclid_over(const uint8_t euclid[BB_EUCLID], uint32_t index)
{
    unsigned hits = euclid[BB_EUCLID_HITS];
    unsigned steps = euclid[BB_EUCLID_STEPS];
    if (!hits) return 0;
    if (!steps || steps > 16u) steps = 16u; /* match bb_euclid_steps() for unset or out-of-range figure lengths */
    if (hits > steps) hits = steps;
    unsigned at = (unsigned)((index + steps - euclid[BB_EUCLID_TURN] % steps) % steps);
    return at * hits % steps < hits;
}

static unsigned emit(const bb_pattern_compact_view *view, unsigned lane, unsigned at, unsigned length,
                     const bb_step *s, const uint8_t lock[BB_LOCK_PARAMS], unsigned hit, bb_hit *out)
{
    bb_step scratch;
    uint8_t velocity;
    if (!bb_pattern_compact_view_step_value(view, lane, at, &scratch, &velocity)) return 0;
    out->lane = (uint8_t)lane;
    out->accent = (uint8_t)!!(s->flags & BB_STEP_ACCENT);
    out->ratchet_hit = (uint8_t)hit;
    out->strike = (uint8_t)bb_step_strike(s);
    out->velocity = velocity & 127u;
    out->slide = 0;
    out->slide_pitch = BB_LOCK_KEEP;
    if ((velocity & BB_VEL_SLIDE) && at < length) {
        for (unsigned d = 1; d <= length; d++) {
            bb_step next;
            if (!bb_pattern_compact_view_step(view, lane, (at + d) % length, &next)) return 0;
            if (!(next.flags & BB_STEP_ON)) continue;
            out->slide = (uint8_t)d;
            if (next.lock) {
                uint8_t values[BB_LOCK_PARAMS];
                if (!bb_pattern_compact_view_lock(view, next.lock, values)) return 0;
                out->slide_pitch = values[BB_LOCK_TUNE];
            }
            break;
        }
    }
    memcpy(out->lock, lock, BB_LOCK_PARAMS);
    return 1;
}

unsigned bb_seq_tick_compact(const bb_pattern_compact_view *view, uint32_t tick, const bb_live *live,
                             bb_hit out[BB_LANES * 2])
{
    if (!view || !view->data || !out) return 0;
    uint16_t seed;
    if (!bb_pattern_compact_view_seed(view, &seed)) return 0;
    unsigned n = 0;
    /* Sparse bitmap layout is defined by the compact codec: tag, lane
     * headers, seed, then one bit per step. A missing bit is an all-zero step. */
    const uint8_t *bitmap = view->sparse ? view->data + view->base + BB_PATTERN_COMPACT_BITMAP_OFFSET : NULL;
    for (unsigned lane = 0; lane < BB_LANES; lane++) {
        bb_pattern_lane_header l;
        if (!bb_pattern_compact_view_lane(view, lane, &l)) return 0;
        uint8_t euclid[BB_EUCLID];
        if (!bb_pattern_compact_view_euclid(view, lane, euclid)) return 0;
        if (l.mute || (live && live->solo && !(live->solo >> lane & 1u))) continue;
        unsigned rate = l.rate ? l.rate : BB_RATE_X1;
        unsigned length = l.length && l.length <= BB_STEPS ? l.length : 16;
        uint32_t index = tick / rate;
        unsigned offset = tick % rate, step = index % length;
        uint32_t pass = index / length;
        unsigned next = (step + 1u) % length;
        unsigned base = lane * BB_STEPS;
        unsigned a = base + step, b = base + next;
        int have_current = !bitmap || ((bitmap[a >> 3] >> (a & 7u)) & 1u);
        int have_next = !bitmap || ((bitmap[b >> 3] >> (b & 7u)) & 1u);
        if (!have_current && !have_next && !euclid[BB_EUCLID_HITS]) continue;
        bb_step current = {0}, next_step = {0};
        if ((have_current && !bb_pattern_compact_view_step(view, lane, step, &current)) ||
            (have_next && !bb_pattern_compact_view_step(view, lane, next, &next_step))) return 0;
        const bb_step *s = &current;
        uint8_t current_lock[BB_LOCK_PARAMS];
        if ((s->flags & BB_STEP_ON) && s->lock) {
            if (!bb_pattern_compact_view_lock(view, s->lock, current_lock)) return 0;
        } else memset(current_lock, BB_LOCK_KEEP, sizeof current_lock);
        if (s->flags & BB_STEP_ON) {
            int shift = bb_step_late(heard_nudge(s, live), live, step) * (int)rate / BB_STEP_TICKS;
            unsigned ratchet = bb_step_ratchet(s), gap = rate / ratchet, first = shift > 0 ? (unsigned)shift : 0;
            for (unsigned k = 0; k < ratchet; k++) {
                unsigned at = k ? k * gap : first;
                if (k && at <= first) continue;
                if (at == offset && !(k == 0 && shift < 0) && step_plays(seed, s, lane, step, pass, live))
                    n += emit(view, lane, step, length, s, current_lock, k, &out[n]);
            }
        } else if (euclid_over(euclid, index)) {
            unsigned shift = (unsigned)bb_swing_at(live, step) * rate / BB_STEP_TICKS;
            if (offset == shift) {
                bb_hit *o = &out[n++];
                memset(o, 0, sizeof *o);
                o->lane = (uint8_t)lane;
                o->slide_pitch = BB_LOCK_KEEP;
                memset(o->lock, BB_LOCK_KEEP, BB_LOCK_PARAMS);
            }
        }
        unsigned grace = BB_FLAM_TICKS * rate / BB_STEP_TICKS; if (!grace) grace = 1u;
        if ((s->flags & (BB_STEP_ON | BB_STEP_FLAM)) == (BB_STEP_ON | BB_STEP_FLAM)) {
            int shift = bb_step_late(heard_nudge(s, live), live, step) * (int)rate / BB_STEP_TICKS;
            if (shift >= (int)grace && offset == (unsigned)shift - grace && step_plays(seed, s, lane, step, pass, live))
                n += emit(view, lane, step, length, s, current_lock, BB_HIT_GRACE, &out[n]);
        }
        const bb_step *e = &next_step;
        int ahead = bb_step_late(heard_nudge(e, live), live, next);
        uint8_t next_lock[BB_LOCK_PARAMS];
        if ((e->flags & BB_STEP_ON) && e->lock) {
            if (!bb_pattern_compact_view_lock(view, e->lock, next_lock)) return 0;
        } else memset(next_lock, BB_LOCK_KEEP, sizeof next_lock);
        if ((e->flags & BB_STEP_ON) && ahead < 0) {
            unsigned early = (unsigned)(-ahead) * rate / BB_STEP_TICKS;
            if (early && offset == rate - early && step_plays(seed, e, lane, next, (index + 1u) / length, live))
                n += emit(view, lane, next, length, e, next_lock, 0, &out[n]);
        }
        if ((e->flags & (BB_STEP_ON | BB_STEP_FLAM)) == (BB_STEP_ON | BB_STEP_FLAM)) {
            int at = ahead * (int)rate / BB_STEP_TICKS - (int)grace;
            if (at < 0 && -at <= (int)rate && offset == rate - (unsigned)(-at) &&
                step_plays(seed, e, lane, next, (index + 1u) / length, live))
                n += emit(view, lane, next, length, e, next_lock, BB_HIT_GRACE, &out[n]);
        }
    }
    return n;
}
