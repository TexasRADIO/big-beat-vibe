/* SPDX-License-Identifier: GPL-3.0-only */
#include "bb_bassgen.h"
#include <string.h>

static const struct { const char *name; uint8_t n, deg[7]; } SCALE[BB_BASS_SCALES] = {
    {"MIN PENTA", 5, {0, 3, 5, 7, 10}}, {"MINOR", 7, {0, 2, 3, 5, 7, 8, 10}}, {"PHRYGIAN", 7, {0, 1, 3, 5, 7, 8, 10}},
    {"DORIAN", 7, {0, 2, 3, 5, 7, 9, 10}}, {"MAJOR", 7, {0, 2, 4, 5, 7, 9, 11}}};

const char *bb_bass_shape_name(unsigned shape) { static const char *const N[BB_BASS_SHAPES] = {"ANSWER", "OCTAVES", "ROLLING", "LONG"}; return shape < BB_BASS_SHAPES ? N[shape] : ""; }
const char *bb_bass_scale_name(unsigned scale) { return scale < BB_BASS_SCALES ? SCALE[scale].name : ""; }
int bb_bass_in_scale(unsigned scale, int semitones)
{
    if (scale >= BB_BASS_SCALES) return 0;
    int s = ((semitones % 12) + 12) % 12;
    for (unsigned i = 0; i < SCALE[scale].n; i++) if (SCALE[scale].deg[i] == s) return 1;
    return 0;
}

static uint32_t next(uint32_t *r) { uint32_t x = *r; x ^= x << 13; x ^= x >> 17; x ^= x << 5; return *r = x; }
static unsigned odds(uint32_t *r, unsigned percent) { return next(r) % 100u < percent; }
/* the scale's degree d (may be below 0 or past the octave) in semitones from the root */
static int degree(unsigned scale, int d)
{
    int n = SCALE[scale].n, o = d >= 0 ? d / n : -((-d + n - 1) / n);
    return o * 12 + SCALE[scale].deg[d - o * n];
}

unsigned bb_bass_gen(bb_pattern *p, unsigned lane, unsigned seed, unsigned shape, unsigned scale, unsigned root, unsigned busy, const bb_lane *kick)
{
    if (lane >= BB_LANES || scale >= BB_BASS_SCALES || shape >= BB_BASS_SHAPES) return 0;
    if (busy > 100) busy = 100;
    bb_lane *l = &p->lane[lane];
    for (unsigned s = 0; s < BB_STEPS; s++) bb_step_unlock(p, lane, s);
    memset(l->step, 0, sizeof l->step); memset(l->velocity, 0, sizeof l->velocity);
    l->length = BB_STEPS; l->mute = 0;

    uint32_t r = seed * 2654435761u + 0x9E3779B9u * (scale + 1u) + busy + shape * 0x85EBCA6Bu; if (!r) r = 1;
    for (unsigned i = 0; i < 4; i++) next(&r);
    const int n = SCALE[scale].n, fifth = scale == BB_BASS_MINOR_PENTA ? 3 : 4;
    /* the figure: for each sixteenth, on or not, its degree, accent, slide */
    uint8_t on[16], accent[16], slide[16]; int deg[16];
    for (unsigned s = 0; s < 16; s++) {
        int kicked = kick && s < kick->length && (kick->step[s].flags & BB_STEP_ON);
        unsigned want, pick = next(&r) % 100u, off = (s & 3u) == 2u;
        if (shape == BB_BASS_OCTAVES) {
            /* the beat and the off eighth, the off eighth an octave up; a sixteenth between only when busy */
            want = s == 0 ? 100u : (s & 1u) ? busy / 4u : off ? 70u + busy * 3u / 10u : 55u + busy * 4u / 10u;
            deg[s] = s == 0 ? 0 : off ? n : (s & 1u) ? (pick < 50u ? n : fifth) : pick < 85u ? 0 : fifth;
        } else if (shape == BB_BASS_ROLLING) {
            /* nearly every sixteenth, mostly the root, a neighbour now and then */
            want = s == 0 ? 100u : 60u + busy * 4u / 10u;
            deg[s] = s == 0 || pick < 62u ? 0 : pick < 74u ? n : pick < 84u ? fifth : pick < 92u ? n - 1 : 2;
        } else if (shape == BB_BASS_LONG) {
            /* few notes, on the beats and their off eighths, wider steps between them */
            want = s == 0 ? 100u : (s & 1u) ? busy / 10u : off ? 12u + busy * 3u / 10u : 25u + busy * 4u / 10u;
            deg[s] = s == 0 ? 0 : pick < 30u ? 0 : pick < 50u ? fifth : pick < 65u ? n - 1 : pick < 80u ? 2 : pick < 90u ? n : -1;
        } else {
            /* the downbeat always; with the bass drum often; the off eighths (the "and") more than the sixteenths between */
            want = s == 0 ? 100u : kicked ? 35u + busy / 2u : off ? 30u + busy * 6u / 10u : (s & 1u) ? 6u + busy * 5u / 10u : 12u + busy * 4u / 10u;
            /* where the bass drum is, the root; elsewhere mostly root, octave and fifth, sometimes a neighbour */
            deg[s] = s == 0 || (kicked && pick < 80u) ? 0 : pick < 38u ? 0 : pick < 56u ? n : pick < 70u ? fifth : pick < 80u ? n - 1 : pick < 88u ? 2 : pick < 94u ? -1 : 1 + (int)(next(&r) % (unsigned)(n - 1));
        }
        on[s] = (uint8_t)odds(&r, want);
        accent[s] = (uint8_t)(s == 0 || (on[s] && odds(&r, shape == BB_BASS_ROLLING ? 28u : off ? 30u : 12u)));
        slide[s] = 0;
    }
    for (unsigned s = 0; s < 15; s++) slide[s] = (uint8_t)(on[s] && on[s + 1] && deg[s] != deg[s + 1] && odds(&r, shape == BB_BASS_OCTAVES ? 10u : 35u));
    if (shape == BB_BASS_LONG)                       /* a long note is held into the next, however far off it is */
        for (unsigned s = 0; s < 16; s++) if (on[s] && odds(&r, 70u)) slide[s] = 1;
    unsigned change = 1u + next(&r) % 15u; while (!on[change]) change = (change + 1u) % 16u;
    int changed = change ? deg[change] + ((next(&r) & 1u) ? 1 : -1) : 0;

    unsigned notes = 0;
    for (unsigned bar = 0; bar < 4; bar++) for (unsigned s = 0; s < 16; s++) {
        unsigned at = bar * 16u + s, is = on[s], acc = accent[s], sl = slide[s]; int d = deg[s];
        if (bar == 2 && s == change && change) d = changed;
        if (bar == 3 && s >= 12) {                   /* the way home: three steps down the scale to the root of bar one */
            is = s != 12 || on[s]; d = s == 12 ? deg[s] : (int)(16 - s); acc = s == 15; sl = s >= 13;
            if (s == 12) sl = 0;
        }
        if (!is) continue;
        int pitch = (int)root + degree(scale, d);
        while (pitch > 127) pitch -= 12;
        while (pitch < 0) pitch += 12;
        l->step[at].flags = (uint8_t)(BB_STEP_ON | (acc ? BB_STEP_ACCENT : 0));
        if (pitch != (int)root && !bb_step_lock(p, lane, at, BB_LOCK_TUNE, (unsigned)pitch)) sl = 0;   /* no step values left: the root */
        bb_lane_set_slide(l, at, sl);
        notes++;
    }
    return notes;
}
