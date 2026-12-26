/* SPDX-License-Identifier: GPL-3.0-only */
#include "bb_room.h"
#include "bb_settle.h"
#include "../vendor/x0x/fastmath.h"   /* the firmware has no libm */
#include <string.h>

/* The lines' lengths at 44.1 kHz in the largest room: 25 to 58 ms, no two with a common factor, so their echoes do
 * not fall on one another. The smears are much shorter and likewise unrelated. */
static const uint16_t LINE[BB_ROOM_LINES] = {1087, 1283, 1447, 1663, 1871, 2053, 2281, 2539};
static const uint16_t SMEAR[BB_ROOM_SMEARS] = {113, 163, 241, 347, 509, 677};
/* each line's drift: how fast (a turn takes 1.1 to 3.6 seconds) and how far (up to this many samples longer) */
static const uint32_t DRIFT[BB_ROOM_LINES] = {27053, 88547, 35323, 71129, 43019, 60859, 51407, 79601};   /* phase a sample, of 2^32 */
#define DRIFT_FAR 14.0f
/* The lines are kept as 16-bit numbers: half the memory for the processor to fetch each block. One step is
 * 1/16384 of full level and a line holds up to twice full level (the most seen in one is about a third). What is
 * lost in rounding a sample is carried into the next one on that line, so the tail keeps its length and its
 * level; anything under one step is dropped, so when the sound has gone the line holds nothing: no faint hiss
 * going round for ever. */
#ifdef BB_ROOM_FLOAT_LINES
#define LINE_OUT(q) (q)
#define LINE_IN(r, i, f) (f)
#else
#define LINE_STEP 16384.0f
#define LINE_OUT(q) ((float)(q) * (1.0f / LINE_STEP))
static inline int16_t LINE_IN(bb_room *r, unsigned i, float f)
{
    f = f * LINE_STEP + r->lost[i];
    if (f > 32767.0f) f = 32767.0f; else if (f < -32767.0f) f = -32767.0f;
    if (f > -1.0f && f < 1.0f) { r->lost[i] = 0; return 0; }          /* under one step: let it go */
    int32_t q = (int32_t)(f + (f < 0 ? -0.5f : 0.5f));
    r->lost[i] = f - (float)q;
    return (int16_t)q;
}
#endif
/* the sound enters the lines with mixed signs, so that it does not excite the one pattern in which all eight move
 * together (which would be heard as a single repeat) */
static const float IN[BB_ROOM_LINES] = {0.5f, -0.5f, 0.5f, 0.5f, -0.5f, 0.5f, -0.5f, -0.5f};

static void keeps(bb_room *r)
{
    /* a line of len samples is passed rate / len times a second; to be 60 dB down after `seconds` it keeps
     * 10 ^ (-3 * len / (rate * seconds)) each time */
    for (unsigned i = 0; i < BB_ROOM_LINES; i++) r->keep[i] = fm_powf(10.0f, -3.0f * (float)r->want[i] / (r->rate * r->seconds));
}
void bb_room_set(bb_room *r, float size, float seconds)
{
    if (size < 0) size = 0;
    if (size > 1) size = 1;
    if (seconds < 0.1f) seconds = 0.1f;
    if (size == r->size && seconds == r->seconds) return;
    r->size = size; r->seconds = seconds;
    float k = (0.42f + 0.58f * size) * r->rate * (1.0f / 44100.0f);
    for (unsigned i = 0; i < BB_ROOM_LINES; i++) {
        unsigned n = (unsigned)((float)LINE[i] * k + 0.5f);
        r->want[i] = (uint16_t)(n < 64u ? 64u : n > BB_ROOM_LINE_MAX - 20u ? BB_ROOM_LINE_MAX - 20u : n);   /* room for the drift */
    }
    keeps(r);
}
void bb_room_init(bb_room *r, float sample_rate)
{
    memset(r, 0, sizeof *r);
#ifdef BB_ROOM_HALF
    sample_rate *= 0.5f;                       /* the room runs at half rate: lines, smears and the decay are worked out at it */
#endif
    r->rate = sample_rate; r->size = -1.0f;
    for (unsigned i = 0; i < BB_ROOM_SMEARS; i++) {
        unsigned n = (unsigned)((float)SMEAR[i] * sample_rate * (1.0f / 44100.0f) + 0.5f);
        r->smear_len[i] = (uint16_t)(n < 8u ? 8u : n > BB_ROOM_SMEAR_MAX ? BB_ROOM_SMEAR_MAX : n);
    }
    bb_room_set(r, 0.5f, 1.2f);
    for (unsigned i = 0; i < BB_ROOM_LINES; i++) r->len[i] = r->want[i];
}

#ifdef BB_ROOM_HALF
#define DRIFT_STEP 2u                             /* called half as often: each step twice as far, so a turn takes as long */
#define DULL_K 0.741f                             /* fitted so a trip (this lowpass and the read between samples) loses what it did at the full rate with 0.46: within 0.05 dB from 500 Hz to 4 kHz */
#define DRIFT_SPAN (DRIFT_FAR * 0.5f)             /* the same 14 samples of the full rate */
#else
#define DRIFT_STEP 1u
#define DULL_K 0.46f
#define DRIFT_SPAN DRIFT_FAR
#endif
/* one sample of the room's own rate: x in (already without its bottom), the two sides out */
static void room_step(bb_room *r, float x, float *out_l, float *out_r)
{
    for (unsigned i = 0; i < BB_ROOM_SMEARS; i++) {
        float *b = r->smear[i]; unsigned a = r->smear_at[i];
        float was = b[a], in = x + 0.6f * was;
        b[a] = in; x = was - 0.6f * in;
        r->smear_at[i] = (uint16_t)(a + 1u >= r->smear_len[i] ? 0u : a + 1u);
    }
    /* what comes off the eight lines, each a little duller and quieter than it went in */
    float v[BB_ROOM_LINES];
    const unsigned a = r->at[0];                 /* every line writes at the same place: they start together and wrap at one length */
    for (unsigned i = 0; i < BB_ROOM_LINES; i++) {
        /* the line is read a little further back as its drift swings out and in (a triangle), between samples */
        r->drift[i] += DRIFT[i] * DRIFT_STEP;
        uint32_t ph = r->drift[i]; if (ph & 0x80000000u) ph = ~ph;                    /* up, then down */
        float far = (float)(ph >> 8) * (DRIFT_SPAN / 8388608.0f); unsigned whole = (unsigned)far; float part = far - (float)whole;
        unsigned back = r->len[i] + whole, from = a >= back ? a - back : a + BB_ROOM_LINE_MAX - back;
        unsigned older = from ? from - 1u : BB_ROOM_LINE_MAX - 1u;
        float t0 = LINE_OUT(r->line[i][from]), tap = t0 + (LINE_OUT(r->line[i][older]) - t0) * part;
        r->dull[i] += DULL_K * (tap - r->dull[i]);                   /* the top goes first: about 4 kHz, a dark tail */
        v[i] = r->dull[i] * r->keep[i];
    }
    *out_l = 0.5f * (v[0] + v[2] - v[4] - v[6]); *out_r = 0.5f * (v[1] - v[3] + v[5] - v[7]);
    /* every line feeds every other, equally and with signs that cancel in the sum (Hadamard): the energy is
     * kept, the echoes multiply */
    /* written out, in the order the three passes always took (h 1, 2, 4): the same sums, without the loops' cost */
#define BFLY(j, k) do { float a_ = v[j], b_ = v[k]; v[j] = a_ + b_; v[k] = a_ - b_; } while (0)
    BFLY(0, 1); BFLY(2, 3); BFLY(4, 5); BFLY(6, 7);
    BFLY(0, 2); BFLY(1, 3); BFLY(4, 6); BFLY(5, 7);
    BFLY(0, 4); BFLY(1, 5); BFLY(2, 6); BFLY(3, 7);
#undef BFLY
    _Static_assert(BB_ROOM_LINES == 8, "the mix above is written for eight lines");
    for (unsigned i = 0; i < BB_ROOM_LINES; i++) r->line[i][a] = LINE_IN(r, i, x * IN[i] + v[i] * 0.35355339f);   /* 1 / sqrt(8) */
    r->at[0] = (uint16_t)(a + 1u >= BB_ROOM_LINE_MAX ? 0u : a + 1u);   /* at[1..7] are no longer used */
}

void bb_room_process(bb_room *r, const float *send, float *left, float *right, unsigned frames)
{
#ifdef BB_ROOM_FRAME_GLIDE
    /* VIBE hosts may split a render at any sample. Count room samples
     * on the circular write index, advancing once per complete group. */
    _Static_assert(BB_ROOM_LINE_MAX % 64 == 0, "room glide alignment");
    for (unsigned n = 0; n < frames; n++) {
        if ((r->at[0] & 63u) == 63u) {
            for (unsigned i = 0; i < BB_ROOM_LINES; i++) {
                if (r->len[i] < r->want[i]) r->len[i]++;
                else if (r->len[i] > r->want[i]) r->len[i]--;
            }
        }
#else
    /* a room's size knob glides: each line moves a sample towards its length each block (heard as a slight bend
     * while the knob turns, never as a click) */
    for (unsigned i = 0; i < BB_ROOM_LINES; i++) { if (r->len[i] < r->want[i]) r->len[i]++; else if (r->len[i] > r->want[i]) r->len[i]--; }
    for (unsigned n = 0; n < frames; n++) {
#endif
        /* into the room: without the bottom (a kick's boom going round eight lines is mud) */
        r->low += 0.021f * (send[n] - r->low);                           /* about 150 Hz, at the full rate */
        float x = send[n] - r->low + 1e-18f;                             /* the smallest push: no denormals in a dying tail */
#ifdef BB_ROOM_HALF
        /* Build 91 trial: the room at half the rate. Each pair of samples goes in as their mean (a gentle lowpass
         * before the halving: the tail above 4 kHz is gone anyway); between the room's samples the output is the
         * straight line from one to the next, a sample and a half late. */
        if (!r->half_odd) { r->half_x = x; left[n] = 0.5f * (r->was_l + r->y_l); right[n] = 0.5f * (r->was_r + r->y_r); }
        else {
            r->was_l = r->y_l; r->was_r = r->y_r;
            room_step(r, 0.5f * (r->half_x + x), &r->y_l, &r->y_r);
            left[n] = r->was_l; right[n] = r->was_r;
        }
        r->half_odd ^= 1u;
#else
        room_step(r, x, &left[n], &right[n]);
#endif
    }
    /* the input's filter and the lines' own die away into the smallest floats when nothing comes in (see settle in
     * voice/bb_fx.c): set to nothing once under 1e-20 */
    r->low = bb_settle(r->low);
    for (unsigned i = 0; i < BB_ROOM_LINES; i++) r->dull[i] = bb_settle(r->dull[i]);
}
