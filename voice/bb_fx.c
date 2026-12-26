/* SPDX-License-Identifier: GPL-3.0-only */
#include "bb_fx.h"
#include "bb_settle.h"
#include "../vendor/x0x/fastmath.h"   /* the firmware has no libm */
#include <string.h>

#define ROOM_GAIN 2.0f                          /* set by measurement against the spring it replaces (tools/measure_fx.c) */
static int silent(const float *a, unsigned n) { for (unsigned i = 0; i < n; i++) if (a[i] != 0.0f) return 0; return 1; }

void bb_fx_init(bb_fx *f, float sample_rate)
{
    memset(f, 0, sizeof *f);
    f->rate = sample_rate; f->glide = 1.0f / (0.2f * sample_rate);
    bb_room_init(&f->room, sample_rate);
    { bb_fx_settings x = {0.375f, 0.44f, 0.3f, 0.5f, 0.5f, 0.5f, 0.5f, 0.8f, 0.5f}; bb_fx_set(f, &x); }
    f->time = f->time_to;
}

static float unit(float x) { return x < 0 ? 0.0f : x > 1 ? 1.0f : x; }
void bb_fx_set(bb_fx *f, const bb_fx_settings *x)
{
    float frames = x->delay_seconds * f->rate, most = (float)(BB_FX_RING - 2 * BB_FX_BLOCK - 600);   /* 600: the right side's later head */
    if (frames > most) frames = most;              /* as long as the tape is */
    if (frames < 32.0f) frames = 32.0f;
    f->time_to = frames;
    f->age = unit(x->age);
    /* Will, 25 November: "delay should feedback more"; 26 November: "delay feedback should be more durastic". The knob
     * is a curve now, 1.9 * u^1.6: gentle at the bottom, each echo as loud as the last at about two thirds (85 of
     * 127), and above that each echo LOUDER than the last, up to nearly twice, until the tape's own curve holds it.
     * An old tape loses more each time round, so near and past the howl it is given that back: Age changes the
     * howl's colour, not whether it howls. */
    {
        float u = unit(x->repeat), g = 1.9f * fm_powf(u, 1.6f), near = (g - 0.8f) * 2.5f;
        near = near < 0.0f ? 0.0f : near > 1.0f ? 1.0f : near;
        f->repeat = g * (1.0f + 0.38f * f->age * near);
    }
    bb_room_set(&f->room, unit(x->size), 0.4f * fm_powf(25.0f, unit(x->depth)));        /* DEPTH: it rings from 0.4 to 10 seconds */
    f->space = unit(x->space);
    f->sweep_hz = x->sweep_hz; f->sweep_depth = unit(x->sweep_depth); f->feedback = unit(x->feedback) * 0.93f;       /* "phaser should be more extreme": near to ringing; what comes back is rounded off (tape) so it cannot run away */
}

/* A state left to die away with nothing coming in falls through the smallest floats ("denormals"), which some
 * processors take many times longer to work with: on the computer a block with the phaser, the tape and the room's
 * filter dying away took 9.6 times the usual (tools/measure_blocks, 4 December). Each such state is set to nothing
 * at the end of a block once it is under 1e-20, 400 dB down. */
static float tape(float x)                         /* what a hot recording does: straight when quiet, rounded when loud */
{
    if (x > 1.5f) return 1.0f;
    if (x < -1.5f) return -1.0f;
    return x - x * x * x * (4.0f / 27.0f);
}

#ifdef BB_FX_FRAME_CLOCK
static void phase_piece(bb_fx *f, const float *in_l, const float *in_r, float *dry_l, float *dry_r, unsigned n);
void bb_fx_phaser(bb_fx *f, const float *in_l, const float *in_r, float *dry_l, float *dry_r, unsigned n)
{
    /* Keep the sweep on a fixed clock. A host may split any interval,
     * including its first nonzero sample, into separate callbacks. */
    while (n) {
        while (!f->phase_left && n && *in_l == 0.0f && *in_r == 0.0f) {
            in_l++; in_r++; dry_l++; dry_r++; n--;
        }
        if (!n) return;
        unsigned part = BB_FX_BLOCK - f->phase_pos;
        if (part > n) part = n;
        for (unsigned k = part; k; k--) {
            if (in_l[k-1] != 0.0f || in_r[k-1] != 0.0f) {
                f->phase_left = (uint32_t)(0.25f * f->rate) + k;
                break;
            }
        }
        if (part > f->phase_left) part = f->phase_left;
        f->phase_left -= part;
        phase_piece(f, in_l, in_r, dry_l, dry_r, part);
        f->phase_pos = (f->phase_pos + part) % BB_FX_BLOCK;
        n -= part;
        in_l += part; in_r += part; dry_l += part; dry_r += part;
    }
}
static void phase_piece(bb_fx *f, const float *in_l, const float *in_r, float *dry_l, float *dry_r, unsigned n)
{
#else
void bb_fx_phaser(bb_fx *f, const float *in_l, const float *in_r, float *dry_l, float *dry_r, unsigned n)
{
    if (!silent(in_l, n) || !silent(in_r, n)) f->phase_left = (uint32_t)(0.25f * f->rate);
    if (!f->phase_left) return;
    f->phase_left = f->phase_left > n ? f->phase_left - n : 0u;
    /* The sweep is worked out once a block: a triangle, bent so it spends as long in each octave. 300 Hz .. 4.8 kHz. */
    uint32_t step = (uint32_t)(f->sweep_hz * (float)n / f->rate * 4294967296.0f);
#endif
    const float *in[2] = {in_l, in_r}; float *out[2] = {dry_l, dry_r};
    float low_k = 1.0f - fm_expf(-6.2831853f * 180.0f / f->rate);
#ifdef BB_FX_FRAME_CLOCK
    if (!f->phase_pos) {
#endif
    const float span = 1.0f + 63.0f * f->sweep_depth;                                  /* at full depth six octaves, 150 Hz .. 9.6 kHz; at none 1.2 kHz */
    /* span is positive; reuse exactly fm_powf's log2/exp2 operations for all three powers. */
    const float octaves = fm_log2f(span);
    const float centre = 1200.0f / fm_exp2f(0.5f * octaves);
    for (unsigned side = 0; side < 2; side++) {
        uint32_t ph = f->sweep + (side ? 0x40000000u : 0u);
        float tri = (float)(ph >> 31 ? ~ph : ph) * (1.0f / 2147483648.0f);          /* 0..1..0 */
        float hz = centre * fm_exp2f(tri * octaves);
        float t = 3.14159265f * hz / f->rate; t = t > 1.2f ? 1.2f : t;
        float a = (1.0f - t) / (1.0f + t);                                           /* first-order all-pass, tan(x) ~ x this low */
#ifdef BB_FX_FRAME_CLOCK
        f->phase_a[side] = a;
    }
    f->sweep += (uint32_t)(f->sweep_hz * (float)BB_FX_BLOCK / f->rate * 4294967296.0f);
    }
    for (unsigned side = 0; side < 2; side++) {
        float a = f->phase_a[side];
#endif
        float *z = f->stage[side];
        for (unsigned i = 0; i < n; i++) {
            float x = in[side][i];
            f->split[side] += low_k * (x - f->split[side]);
            float low = f->split[side], high = x - low;
            float y = high + tape(f->back[side]) * f->feedback;
            for (unsigned k = 0; k < BB_FX_STAGES; k++) { float o = z[k] - a * y; z[k] = y + a * o; y = o; }
            f->back[side] = y;
            out[side][i] += low + (high + y) * 0.5f;                                 /* the notches: straight and shifted in equal parts */
        }
        f->split[side] = bb_settle(f->split[side]); f->back[side] = bb_settle(f->back[side]);
        for (unsigned k = 0; k < BB_FX_STAGES; k++) z[k] = bb_settle(z[k]);
    }
#ifndef BB_FX_FRAME_CLOCK
    f->sweep += step;
#endif
}


void bb_fx_returns(bb_fx *f, const float *delay_in, const float *spring_in, float *wet_l, float *wet_r, unsigned n)
{
    for (unsigned i = 0; i < n; i++) wet_l[i] = wet_r[i] = 0.0f;
    /* DELAY. Rings on until the last echo is under hearing. */
#ifdef BB_FX_FRAME_CLOCK
    /* A silent prefix must not accelerate the tape glide on wake-up. */
    unsigned begin = 0;
    if (!f->delay_left && !f->flush_left)
        while (begin < n && delay_in[begin] == 0.0f) begin++;
#else
    const unsigned begin = 0;
#endif
    if (!silent(delay_in + begin, n - begin)) {
        /* as many times round as it takes the echo to fall 60 dB (one, if nothing is fed back), and never over 30 s */
        float rounds = f->repeat >= 0.98f ? 1.0e6f : f->repeat > 0.01f ? fm_logf(0.001f) / fm_logf(f->repeat) : 1.0f, most = 30.0f * f->rate;   /* feeding itself: the full thirty seconds */
        float frames = f->time_to * ((rounds < 1.0f ? 1.0f : rounds) + 1.0f);
        f->delay_left = (uint32_t)(frames > most ? most : frames);
    }
    /* When the echoes have run out the tape is not wiped in one go (64 KB inside the audio path): it runs once
     * more round with nothing fed back, which leaves it blank. */
    if (f->delay_left || f->flush_left) {
        float repeat = f->delay_left ? f->repeat : 0.0f;
        if (f->delay_left) { f->delay_left = f->delay_left > (n - begin) ? f->delay_left - (n - begin) : 0u; f->flush_left = f->delay_left ? 0u : BB_FX_RING; }
        else f->flush_left = f->flush_left > n ? f->flush_left - n : 0u;
        /* a new tape passes 60 Hz .. 6.5 kHz; an old one 320 Hz .. 1.4 kHz, and is driven harder into its curve */
        float low_k = 1.0f - fm_expf(-6.2831853f * (6500.0f * fm_powf(0.215f, f->age)) / f->rate), high_k = 1.0f - fm_expf(-6.2831853f * (60.0f * fm_powf(5.3f, f->age)) / f->rate);
        float hot = 1.0f + 1.5f * f->age;
        float right = 0.011f * f->rate;                                              /* the right side hears it 11 ms later: width without a second tape */
        for (unsigned i = begin; i < n; i++) {
            /* a new TIME is reached as a tape machine reaches a new speed: most of the way in a fifth of a second,
             * the echoes bending in pitch as it goes, and never so fast that the tape would run backwards */
            float move = (f->time_to - f->time) * f->glide;
            f->time += move > 0.5f ? 0.5f : move < -0.5f ? -0.5f : move;
            unsigned whole = (unsigned)f->time; float part = f->time - (float)whole;
            unsigned at = (f->write - whole) & (BB_FX_RING - 1u);
            float a = (float)f->ring[at], b = (float)f->ring[(at - 1u) & (BB_FX_RING - 1u)];
            float echo = (a + (b - a) * part) * (1.0f / 20000.0f);
            float late = (float)f->ring[(at - (unsigned)right) & (BB_FX_RING - 1u)] * (1.0f / 20000.0f);
            f->tape_low += low_k * (echo - f->tape_low);                              /* each time round: less top */
            f->tape_high += high_k * (f->tape_low - f->tape_high);                    /* and less bottom */
            float record = tape((delay_in[i] + (f->tape_low - f->tape_high) * repeat) * hot) / hot;
            f->ring[f->write] = (int16_t)(record * 20000.0f);
            f->write = (f->write + 1u) & (BB_FX_RING - 1u);
            wet_l[i] += echo; wet_r[i] += late;
        }
        if (!f->delay_left && !f->flush_left) f->tape_low = f->tape_high = 0;
        f->tape_low = bb_settle(f->tape_low); f->tape_high = bb_settle(f->tape_high);
    }
    /* the room */
#ifdef BB_ROOM_FRAME_GLIDE
    /* Wake on the first excited sample, even when the host splits the
     * leading silence into a separate callback. Delay has already run. */
    if (!f->spring_left) {
        while (n && *spring_in == 0.0f) { spring_in++; wet_l++; wet_r++; n--; }
        if (!n) return;
    }
#endif
    if (!silent(spring_in, n)) f->spring_left = (uint32_t)(12.0f * f->rate);
    if (f->spring_left) {
        f->spring_left = f->spring_left > n ? f->spring_left - n : 0u;
        float l[BB_FX_BLOCK], r[BB_FX_BLOCK];
        bb_room_process(&f->room, spring_in, l, r, n);
        /* SPACE: at none both sides hear the same room; at its top each hears its own half of the lines */
        float own = 0.5f + 0.5f * f->space, other = 1.0f - own;
        for (unsigned i = 0; i < n; i++) { wet_l[i] += (l[i] * own + r[i] * other) * ROOM_GAIN; wet_r[i] += (r[i] * own + l[i] * other) * ROOM_GAIN; }
    }
}
