/* SPDX-License-Identifier: GPL-3.0-only */
/* Big Beat: the drum sequencer. Twenty-seven lanes (one for each key's sound), up to 64 steps each (the sixteen
 * white keys, four bars). Every lane has its own length and rate. Nothing here allocates, reads a clock or
 * touches hardware: the position of every lane is a function of one tick count, so an external clock, a restart
 * or a song position can set the tick and every lane is where it should be. */
#ifndef BB_SEQ_H
#define BB_SEQ_H
#include <stdint.h>

enum {
    BB_LANES = 27,               /* one for every key: each key is a sound (Will, 23 November) */
    BB_STEPS = 64,
    BB_SWING = 12,               /* the most swing: the off-beat sixteenth half a step late */
    BB_STEP_TICKS = 24,          /* a sixteenth at rate x1; 2, 3 and 4 ratchets divide it exactly */
    BB_LOCKS = 128,              /* steps in one pattern that carry their own sound */
    BB_NUDGE = 11,               /* ticks early or late: just under half a step */
    BB_EUCLID_HITS = 0, BB_EUCLID_STEPS, BB_EUCLID_TURN, BB_EUCLID,   /* a lane's figure (Build 132) */
};

/* A lane's rate, in ticks per step. */
enum { BB_RATE_X2 = 12, BB_RATE_TRIPLET = 16, BB_RATE_X1 = 24, BB_RATE_DOTTED = 36, BB_RATE_HALF = 48 };

/* What a step can carry of its own. BB_LOCK_KEEP leaves the lane's value. */
/* The first four are the held step's KNOB 1-4, in knob order; PAN and SEND are its second page. */
/* Six bytes a step, and the kept set has room for no more. The last two, never used until Build 28, now hold how much
 * of the hit goes to each of the four effects, in fifteen levels: delay and reverb in one byte, distortion and phaser
 * in the other, four bits each, 15 for "as its sound". Ask for them as BB_LOCK_FX + effect, 0..127 like the rest. */
enum { BB_LOCK_LEVEL, BB_LOCK_TUNE, BB_LOCK_DECAY, BB_LOCK_TONE, BB_LOCK_FX_LO, BB_LOCK_FX_HI, BB_LOCK_PARAMS,
       BB_LOCK_FX = BB_LOCK_PARAMS, BB_LOCK_FX_LEVELS = 15, BB_LOCK_KEEP = 0xFF };

/* When a step plays. One byte: kind in the top three bits, argument in the low five. */
enum {
    BB_COND_ALWAYS = 0,
    BB_COND_CHANCE = 1 << 5,     /* arg 1..31: plays arg/32 of the passes; the same passes every time */
    BB_COND_CYCLE = 2 << 5,      /* pass a of every b, b 2..8: build it with bb_cond_cycle() */
    BB_COND_FIRST = 3 << 5,      /* the first pass only */
    BB_COND_FILL = 4 << 5,       /* only while the fill is held */
    BB_COND_NOT_FILL = 5 << 5,
    BB_COND_LAST = 6 << 5,       /* only on the last pass before the section changes */
};

typedef struct {
    uint8_t flags;               /* BB_STEP_ON, BB_STEP_ACCENT, ratchet-1 in bits 2-3 */
    int8_t nudge;                /* -BB_NUDGE..BB_NUDGE ticks */
    uint8_t cond;
    uint8_t lock;                /* 0 none, else 1 + index into the pattern's locks */
} bb_step;
enum { BB_STEP_ON = 1, BB_STEP_ACCENT = 2, BB_STEP_FLAM = 16,   /* FLAM (Build 100): a grace stroke just before the hit */
       BB_STEP_PLAYED = 32,      /* (Build 100) the nudge is where it was played (REC); QUANTIZE pulls it to the grid */
       /* Build 117 (Joe, 8 December): how hard the step is struck, in the two bits a step had spare, so the kept set
        * is as it was and a build before 117 reads the same file and plays every step at full strength. SOFT alone:
        * a soft stroke; SOFT and GHOST: a ghost note. GHOST alone means nothing and plays as normal. An accent is
        * still BB_STEP_ACCENT, and where a step has both the accent is heard. */
       BB_STEP_SOFT = 64, BB_STEP_GHOST = 128 };
/* A step's strength: 0 normal, 1 soft, 2 ghost. Heard, and sent as a MIDI note, at BB_STRIKE_VELOCITY[]: a soft step
 * is a MIDI note of 72 and a ghost one of 40, as if played in at that velocity (the sound rounder and darker as well
 * as quieter); a normal step is the sound as written and goes out as 100, an accent as 127. */
enum { BB_STRIKE_NORMAL, BB_STRIKE_SOFT, BB_STRIKE_GHOST, BB_STRIKES, BB_VELOCITY_SOFT = 72, BB_VELOCITY_GHOST = 40 };
enum { BB_HIT_GRACE = 255,       /* bb_hit.ratchet_hit of a flam's grace stroke */
       BB_FLAM_TICKS = 4 };      /* how far before its hit, in sixteenth-ticks: ~21 ms at 120 BPM */

typedef struct {
    uint8_t length;              /* 1..BB_STEPS */
    uint8_t rate;                /* ticks per step */
    uint8_t mute, pad;
    bb_step step[BB_STEPS];
    /* Build 121: how hard each step was played, exactly: a MIDI velocity 1..127, or 0 for none (the step's strength
     * stands, as before). Only a step that is on has one. Beside the steps, not in them: a step is four full bytes
     * and the sets of Builds 10 to 120 hold them as they are. A lane copied whole takes them with it. */
    uint8_t velocity[BB_STEPS];
} bb_lane;

typedef struct {
    bb_lane lane[BB_LANES];
    uint8_t lock[BB_LOCKS][BB_LOCK_PARAMS];
    uint8_t lock_used[BB_LOCKS / 8];
    uint16_t seed;               /* which passes a CHANCE step plays; part of the pattern, so it is repeatable */
    /* Build 132: a Euclidean figure laid over a lane as it plays (after LOOM's overlay, Codex's audits of 16 December).
     * HITS spread over STEPS, turned by TURN; it goes round on its own length against the lane's, from the pattern's
     * start. Nothing is written to the steps: a step that is on is played as it is and the figure adds plain hits
     * where there is none. HITS 0: no figure. */
    uint8_t euclid[BB_LANES][BB_EUCLID];
    uint8_t spare;
} bb_pattern;
static inline unsigned bb_euclid_steps(const bb_pattern *p, unsigned lane) { unsigned n = p->euclid[lane][BB_EUCLID_STEPS]; return n && n <= 16u ? n : 16u; }
/* does the lane's figure play at this step of its count (tick / rate, not the place in the lane)? */
static inline int bb_euclid_over(const bb_pattern *p, unsigned lane, uint32_t index)
{
    unsigned hits = p->euclid[lane][BB_EUCLID_HITS], steps = bb_euclid_steps(p, lane);
    if (!hits) return 0;
    if (hits > steps) hits = steps;
    unsigned at = (unsigned)((index + steps - p->euclid[lane][BB_EUCLID_TURN] % steps) % steps);
    return at * hits % steps < hits;
}

typedef struct {
    uint8_t lane, accent, ratchet_hit;   /* ratchet_hit: 0 the step itself, 1.. its repeats */
    uint8_t lock[BB_LOCK_PARAMS];        /* BB_LOCK_KEEP where the lane's own value stands */
    uint8_t strike;                      /* (Build 117) BB_STRIKE_NORMAL, SOFT or GHOST; an accent is heard over it */
    uint8_t velocity;                    /* (Build 121) the step's exact velocity 1..127, or 0: its strength stands */
    uint8_t slide;                       /* (Build 124) 0, or how many steps on the lane's next step that is on is struck */
    uint8_t slide_pitch;                 /* that step's own pitch, or BB_LOCK_KEEP: the sound's */
} bb_hit;

typedef struct {
    uint8_t fill;                /* the fill is held */
    uint8_t last_pass;           /* the section changes at the end of this pass */
    uint32_t solo;               /* lanes soloed (bit per lane); 0 = none */
    uint8_t swing;               /* every second step of a lane is this many sixteenth-ticks late (0..BB_SWING) */
    uint8_t played;              /* Build 100: how much of a played step's own timing is heard, 0 (on the grid) .. 127 (as played) */
    uint8_t swing_eighths;       /* Build 137: the swing is of the eighths: a lane's third step of every four is twice `swing` late */
} bb_live;
/* How late a step is by the swing, in sixteenth-ticks. Sixteenths: every second step, 0..BB_SWING. Eighths (Build 137,
 * after Matryoshka's eighth swing, Codex's audits of 16 December): the off-beat eighth, 0..23: 16 is a triplet. */
static inline int bb_swing_at(const bb_live *live, unsigned step)
{
    if (!live) return 0;
    if (!live->swing_eighths) return (step & 1u) ? (int)live->swing : 0;
    return (step & 3u) == 2u ? (live->swing * 2 > 23 ? 23 : live->swing * 2) : 0;
}
/* a step's place against its grid line: its own nudge and the swing, never a whole step late */
static inline int bb_step_late(int nudge, const bb_live *live, unsigned step) { int at = nudge + bb_swing_at(live, step); return at > BB_STEP_TICKS - 1 ? BB_STEP_TICKS - 1 : at; }

void bb_pattern_clear(bb_pattern *p);
static inline uint8_t bb_cond_chance(unsigned thirtyseconds) { return (uint8_t)(BB_COND_CHANCE | (thirtyseconds & 31u)); }
uint8_t bb_cond_cycle(unsigned a, unsigned b);            /* pass a of every b: 1 <= a <= b, 2 <= b <= 8 */
static inline unsigned bb_step_ratchet(const bb_step *s) { return 1u + (s->flags >> 2 & 3u); }
/* Ratchets are 1..4; ignore invalid values and leave the current flags unchanged. */
static inline unsigned bb_step_strike(const bb_step *s) { return !(s->flags & BB_STEP_SOFT) ? BB_STRIKE_NORMAL : (s->flags & BB_STEP_GHOST) ? BB_STRIKE_GHOST : BB_STRIKE_SOFT; }
static inline void bb_step_set_strike(bb_step *s, unsigned n) { if (n >= BB_STRIKES) return; s->flags = (uint8_t)((s->flags & ~(BB_STEP_SOFT | BB_STEP_GHOST)) | (n ? BB_STEP_SOFT : 0) | (n == BB_STRIKE_GHOST ? BB_STEP_GHOST : 0)); }
/* the strength a MIDI note of this velocity is recorded at: the nearer of 40, 72 and 100 */
static inline unsigned bb_strike_of(unsigned velocity) { return !velocity || velocity >= 86u ? BB_STRIKE_NORMAL : velocity >= 56u ? BB_STRIKE_SOFT : BB_STRIKE_GHOST; }
/* A step's exact velocity (Build 121). Setting one also gives the step the nearest of the three strengths, so a set
 * kept without velocities, and a build before 121, plays the nearest thing. 0 takes it away and leaves the strength.
 * Choosing a strength by hand takes the velocity away: bb_lane_set_strike. */
static inline unsigned bb_lane_velocity(const bb_lane *l, unsigned s) { return s < BB_STEPS && (l->step[s].flags & BB_STEP_ON) ? l->velocity[s] & 127u : 0u; }
/* Build 124: a step that slides. Its sound's pitch, while it rings, moves from the step's own pitch to the pitch of
 * the lane's next step that is on, arriving as that step is struck (Codex's audits of 15 December, after FREITAKT's
 * parameter slides: "a parameter trajectory, not just an amplifier fade"). Pitch only: it is the one value every
 * engine here moves while a sound rings; decay and the third knob are how a hit is struck. The top bit of the
 * step's velocity byte, so everything that clears a step clears it, and a lane copied whole takes it along. */
enum { BB_VEL_SLIDE = 0x80 };
static inline unsigned bb_lane_slide(const bb_lane *l, unsigned s) { return s < BB_STEPS && (l->step[s].flags & BB_STEP_ON) ? (unsigned)(l->velocity[s] >> 7) : 0u; }
static inline void bb_lane_set_slide(bb_lane *l, unsigned s, unsigned on) { if (s >= BB_STEPS || !(l->step[s].flags & BB_STEP_ON)) return; l->velocity[s] = (uint8_t)((l->velocity[s] & 127u) | (on ? BB_VEL_SLIDE : 0u)); }
static inline void bb_lane_set_velocity(bb_lane *l, unsigned s, unsigned v) { if (s >= BB_STEPS || v > 127u) return; l->velocity[s] = (uint8_t)((l->velocity[s] & BB_VEL_SLIDE) | v); if (v) bb_step_set_strike(&l->step[s], bb_strike_of(v)); }
static inline void bb_lane_set_strike(bb_lane *l, unsigned s, unsigned n) { if (s >= BB_STEPS || n >= BB_STRIKES) return; l->velocity[s] &= BB_VEL_SLIDE; bb_step_set_strike(&l->step[s], n); }
static inline void bb_step_set_ratchet(bb_step *s, unsigned n) { if (n < 1u || n > 4u) return; s->flags = (uint8_t)((s->flags & ~0x0Cu) | (n - 1u) << 2); }

/* A step's own sound. Returns 0 when the pattern has no lock left. Clearing every value frees the lock. */
int bb_step_lock(bb_pattern *p, unsigned lane, unsigned step, unsigned param, unsigned value);
/* A set of six such bytes: the level, 0..14, a hit has of its own for an effect, or 15 for none; and that as 0..127 or BB_LOCK_KEEP. */
unsigned bb_lock_fx_level(const uint8_t *lock, unsigned effect);
unsigned bb_lock_fx(const uint8_t *lock, unsigned effect);
void bb_step_unlock(bb_pattern *p, unsigned lane, unsigned step);

/* Where a lane is at a tick, and which pass of its own length it is on. */
unsigned bb_lane_step(const bb_lane *l, uint32_t tick);
uint32_t bb_lane_pass(const bb_lane *l, uint32_t tick);

/* Would this step play on this pass? Pure: the same answer for the same pattern, lane, step and pass. */
int bb_step_plays(const bb_pattern *p, unsigned lane, unsigned step, uint32_t pass, const bb_live *live);

/* Every hit that falls on this tick, in lane order. Returns the count (at most BB_LANES * 2). */
unsigned bb_seq_tick(const bb_pattern *p, uint32_t tick, const bb_live *live, bb_hit out[BB_LANES * 2]);
#endif
