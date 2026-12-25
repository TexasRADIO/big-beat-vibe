/* SPDX-License-Identifier: GPL-3.0-only */
#include "bb_seq.h"
#include <string.h>

void bb_pattern_clear(bb_pattern *p)
{
    memset(p, 0, sizeof *p);
    for (unsigned l = 0; l < BB_LANES; l++) { p->lane[l].length = 16; p->lane[l].rate = BB_RATE_X1; }
    memset(p->lock, BB_LOCK_KEEP, sizeof p->lock);
    p->seed = 0x1D11u;
}

/* Pass a of every b. The argument holds b-2 in three bits and (a-1)&3 in two; a second kind carries a 5..8. */
enum { BB_COND_CYCLE_HI = 7 << 5 };   /* a 5..8 */
uint8_t bb_cond_cycle(unsigned a, unsigned b)
{
    if (b < 2 || b > 8 || a < 1 || a > b) return BB_COND_ALWAYS;
    return (uint8_t)((a <= 4 ? BB_COND_CYCLE : BB_COND_CYCLE_HI) | ((a - 1u) & 3u) << 3 | (b - 2u));
}

static int lock_free(const bb_pattern *p, unsigned i) { return !(p->lock_used[i >> 3] >> (i & 7) & 1u); }

unsigned bb_lock_fx_level(const uint8_t *lock, unsigned effect) { return effect < 4u ? lock[BB_LOCK_FX_LO + (effect >> 1)] >> ((effect & 1u) * 4u) & 15u : 15u; }
unsigned bb_lock_fx(const uint8_t *lock, unsigned effect) { unsigned l = bb_lock_fx_level(lock, effect); return l == 15u ? BB_LOCK_KEEP : (l * 127u + 7u) / 14u; }

int bb_step_lock(bb_pattern *p, unsigned lane, unsigned step, unsigned param, unsigned value)
{
    if (lane >= BB_LANES || step >= BB_STEPS || param >= BB_LOCK_FX + 4u) return 0;
    bb_step *s = &p->lane[lane].step[step];
    if (!s->lock) {
        if (value == BB_LOCK_KEEP) return 1;
        unsigned i = 0;
        while (i < BB_LOCKS && !lock_free(p, i)) i++;
        if (i == BB_LOCKS) return 0;
        p->lock_used[i >> 3] |= (uint8_t)(1u << (i & 7));
        memset(p->lock[i], BB_LOCK_KEEP, BB_LOCK_PARAMS);
        s->lock = (uint8_t)(i + 1u);
    }
    uint8_t *v = p->lock[s->lock - 1u];
    if (param >= BB_LOCK_FX) {                                   /* one of fifteen levels, in its four bits */
        unsigned e = param - BB_LOCK_FX, shift = (e & 1u) * 4u, level = value == BB_LOCK_KEEP ? 15u : ((value > 127 ? 127 : value) * 14u + 63u) / 127u;
        uint8_t *b = &v[BB_LOCK_FX_LO + (e >> 1)];
        *b = (uint8_t)((*b & ~(15u << shift)) | level << shift);
    } else v[param] = (uint8_t)(value == BB_LOCK_KEEP ? BB_LOCK_KEEP : value > 127 ? 127 : value);
    for (unsigned k = 0; k < BB_LOCK_PARAMS; k++) if (v[k] != BB_LOCK_KEEP) return 1;
    bb_step_unlock(p, lane, step);
    return 1;
}

void bb_step_unlock(bb_pattern *p, unsigned lane, unsigned step)
{
    if (lane >= BB_LANES || step >= BB_STEPS) return;
    bb_step *s = &p->lane[lane].step[step];
    if (!s->lock) return;
    unsigned i = s->lock - 1u;
    p->lock_used[i >> 3] &= (uint8_t)~(1u << (i & 7));
    s->lock = 0;
}

static unsigned lane_rate(const bb_lane *l) { return l->rate ? l->rate : BB_RATE_X1; }
static unsigned lane_length(const bb_lane *l) { return l->length && l->length <= BB_STEPS ? l->length : 16; }

unsigned bb_lane_step(const bb_lane *l, uint32_t tick) { return tick / lane_rate(l) % lane_length(l); }
uint32_t bb_lane_pass(const bb_lane *l, uint32_t tick) { return tick / lane_rate(l) / lane_length(l); }

/* A small mixing hash: the same pattern, lane, step and pass always give the same number. */
static unsigned chance(const bb_pattern *p, unsigned lane, unsigned step, uint32_t pass)
{
    uint32_t x = p->seed * 0x9E3779B1u ^ (lane * 73u + step) * 0x85EBCA6Bu ^ pass * 0xC2B2AE35u;
    x ^= x >> 15; x *= 0x2C1B3C6Du; x ^= x >> 12; x *= 0x297A2D39u; x ^= x >> 15;
    return x & 31u;
}

int bb_step_plays(const bb_pattern *p, unsigned lane, unsigned step, uint32_t pass, const bb_live *live)
{
    const bb_step *s = &p->lane[lane].step[step];
    if (!(s->flags & BB_STEP_ON)) return 0;
    unsigned arg = s->cond & 31u;
    switch (s->cond & 0xE0u) {
    case BB_COND_CHANCE: return chance(p, lane, step, pass) < arg;
    case BB_COND_CYCLE: return pass % ((arg & 7u) + 2u) == (arg >> 3);
    case BB_COND_CYCLE_HI: return pass % ((arg & 7u) + 2u) == (arg >> 3) + 4u;
    case BB_COND_FIRST: return pass == 0;
    case BB_COND_FILL: return live && live->fill;
    case BB_COND_NOT_FILL: return !(live && live->fill);
    case BB_COND_LAST: return live && live->last_pass;
    default: return 1;
    }
}

/* a step's nudge as heard: a played one (REC, Build 100) pulled toward the grid by QUANTIZE; one set by hand as set */
static int heard_nudge(const bb_step *s, const bb_live *live)
{
    if (!(s->flags & BB_STEP_PLAYED) || !live) return s->nudge;
    return s->nudge * (int)live->played / 127;
}

static unsigned emit(const bb_pattern *p, unsigned lane, const bb_step *s, unsigned hit, bb_hit *out)
{
    out->lane = (uint8_t)lane;
    out->accent = (uint8_t)!!(s->flags & BB_STEP_ACCENT);
    out->ratchet_hit = (uint8_t)hit;
    out->strike = (uint8_t)bb_step_strike(s);
    const bb_lane *l = &p->lane[lane];
    unsigned at = (unsigned)(s - l->step), length = l->length ? l->length : 1u;
    out->velocity = l->velocity[at] & 127u;
    out->slide = 0; out->slide_pitch = BB_LOCK_KEEP;
    if ((l->velocity[at] & BB_VEL_SLIDE) && at < length) {
        for (unsigned d = 1; d <= length; d++) {                  /* the next step that is on, round the lane; itself if it is the only one */
            const bb_step *n = &l->step[(at + d) % length];
            if (!(n->flags & BB_STEP_ON)) continue;
            out->slide = (uint8_t)d;
            if (n->lock) out->slide_pitch = p->lock[n->lock - 1u][BB_LOCK_TUNE];
            break;
        }
    }
    if (s->lock) memcpy(out->lock, p->lock[s->lock - 1u], BB_LOCK_PARAMS);
    else memset(out->lock, BB_LOCK_KEEP, BB_LOCK_PARAMS);
    return 1;
}

unsigned bb_seq_tick(const bb_pattern *p, uint32_t tick, const bb_live *live, bb_hit out[BB_LANES * 2])
{
    unsigned n = 0;
    for (unsigned lane = 0; lane < BB_LANES; lane++) {
        const bb_lane *l = &p->lane[lane];
        if (l->mute || (live && live->solo && !(live->solo >> lane & 1u))) continue;
        unsigned rate = lane_rate(l), length = lane_length(l);
        uint32_t index = tick / rate;
        unsigned offset = tick % rate, step = index % length;
        uint32_t pass = index / length;
        /* A nudge is in sixteenth-ticks; a faster lane scales it. One that scales to nothing is on time. */
        const bb_step *s = &l->step[step];
        if (s->flags & BB_STEP_ON) {
            int shift = bb_step_late(heard_nudge(s, live), live, step) * (int)rate / BB_STEP_TICKS;
            unsigned ratchet = bb_step_ratchet(s), gap = rate / ratchet, first = shift > 0 ? (unsigned)shift : 0;
            for (unsigned k = 0; k < ratchet; k++) {
                unsigned at = k ? k * gap : first;
                if (k && at <= first) continue;                 /* a late first hit swallows a repeat it passed */
                if (at == offset && !(k == 0 && shift < 0) && bb_step_plays(p, lane, step, pass, live))
                    n += emit(p, lane, s, k, &out[n]);
            }
        }
        else if (bb_euclid_over(p, lane, index)) {                /* Build 132: the lane's figure, where no step is on: a plain hit */
            unsigned shift = (unsigned)bb_swing_at(live, step) * rate / BB_STEP_TICKS;
            if (offset == shift) {
                bb_hit *o = &out[n++];
                memset(o, 0, sizeof *o); o->lane = (uint8_t)lane; o->slide_pitch = BB_LOCK_KEEP;
                memset(o->lock, BB_LOCK_KEEP, BB_LOCK_PARAMS);
            }
        }
        /* a flam's grace stroke, BB_FLAM_TICKS (scaled with the lane's rate) before its hit, inside this step */
        unsigned grace = BB_FLAM_TICKS * rate / BB_STEP_TICKS; if (!grace) grace = 1u;
        if ((s->flags & (BB_STEP_ON | BB_STEP_FLAM)) == (BB_STEP_ON | BB_STEP_FLAM)) {
            int shift = bb_step_late(heard_nudge(s, live), live, step) * (int)rate / BB_STEP_TICKS;
            if (shift >= (int)grace && offset == (unsigned)shift - grace && bb_step_plays(p, lane, step, pass, live))
                n += emit(p, lane, s, BB_HIT_GRACE, &out[n]);
        }
        /* the next step, played early */
        unsigned next = (step + 1u) % length;
        const bb_step *e = &l->step[next];
        int ahead = bb_step_late(heard_nudge(e, live), live, next);        /* swing can cancel an early nudge */
        if ((e->flags & BB_STEP_ON) && ahead < 0) {
            unsigned early = (unsigned)(-ahead) * rate / BB_STEP_TICKS;
            if (early && offset == rate - early && bb_step_plays(p, lane, next, (index + 1u) / length, live))
                n += emit(p, lane, e, 0, &out[n]);
        }
        /* the next step's grace stroke, when it falls before that step begins (the hit on time, early, or not late enough) */
        if ((e->flags & (BB_STEP_ON | BB_STEP_FLAM)) == (BB_STEP_ON | BB_STEP_FLAM)) {
            int at = ahead * (int)rate / BB_STEP_TICKS - (int)grace;               /* the grace's place against the next step's start */
            if (at < 0 && -at <= (int)rate && offset == rate - (unsigned)(-at) && bb_step_plays(p, lane, next, (index + 1u) / length, live))
                n += emit(p, lane, e, BB_HIT_GRACE, &out[n]);
        }
    }
    return n;
}
