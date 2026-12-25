/* SPDX-License-Identifier: GPL-3.0-only */
/* Big Beat CPU0 adapter around the pinned BB1 FM6 integer renderer. */
#include "bb_fm6.h"

#include <stddef.h>
#include <string.h>

#include "generated/felucca_tables.h"
#if defined(__clang__) || defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#endif
#include "fm6_core.inc"
#if defined(__clang__) || defined(__GNUC__)
#pragma GCC diagnostic pop
#define BB_FM6_MAY_ALIAS __attribute__((may_alias))   /* the state is read in place from the voice's opaque words */
#else
#define BB_FM6_MAY_ALIAS
#endif

typedef struct BB_FM6_MAY_ALIAS {
    uint8_t patch[FP_SIZE + 1u];
    fm6_note_t note;
    fm6_lfo_t lfo;
    uint8_t lfo_on;            /* drum hits only: a plain note keeps BB1's held LFO, so the pinned BB1 vectors still match */
    int32_t pitch16, pitch16_delta, pitch_log;
    int32_t modlvl;
    uint16_t time_q13;
    uint32_t age_samples, gate_samples;
    int32_t live_pitch16, live_pitch_log, live_modlvl;
    float live_level;
    uint8_t active, gate, released;
    uint8_t emph_on; int8_t emph[6];     /* what EMPHASIS moves in this voice (bb_fm6_set_emphasis_map) */
#ifdef BB_FM6_HALF
    uint8_t half_left, half_sounded;     /* the second 32 samples of the last half-rate block are waiting in half */
    int32_t half_hist[5], half[BB_FM6_BLOCK];
#endif
} bb_fm6_state;

/* The adapter's fixed opaque allocation is checked on every compiler. Host is 296 bytes; keep target layout
 * compiler-verified rather than hard-coding the host ABI here. */
_Static_assert(sizeof(bb_fm6_state) <= sizeof(bb_fm6_voice), "increase BB_FM6_VOICE_WORDS for FM6 state");
_Static_assert(_Alignof(bb_fm6_state) <= _Alignof(bb_fm6_voice), "bb_fm6_render reads the state in place");
_Static_assert(FM6_N == BB_FM6_BLOCK, "FM6 block size must match the adapter API");

void bb_fm6_patch_unpack(const uint8_t b[BB_FM6_PACKED_PATCH_BYTES], uint8_t v[BB_FM6_PATCH_BYTES])
{
    memset(v, 0, BB_FM6_PATCH_BYTES);
    for (uint32_t k = 0; k < 6u; k++) {
        const uint8_t *o = b + k * 17u;
        uint8_t *d = v + k * FP_OP;
        for (uint32_t i = 0; i < 11u; i++) d[i] = o[i] & 0x7fu;
        d[FP_LC] = o[11] & 3u; d[FP_RC] = (o[11] >> 2) & 3u;
        d[FP_RS] = o[12] & 7u; d[FP_DET] = (o[12] >> 3) & 15u;
        d[FP_AMS] = o[13] & 3u; d[FP_KVS] = (o[13] >> 2) & 7u;
        d[FP_OL] = o[14] & 0x7fu; d[FP_MODE] = (o[15] & 1u) | ((o[15] >> 5) & 2u); /* packed bit 6: noise */
        d[FP_FC] = (o[15] >> 1) & 31u; d[FP_FF] = o[16] & 0x7fu;
    }
    for (uint32_t i = 0; i < 9u; i++) v[FP_PR1 + i] = b[102u + i] & 0x7fu;
    v[FP_ALG] &= 31u; v[FP_FB] = b[111] & 7u; v[FP_OKS] = (b[111] >> 3) & 1u;
    for (uint32_t i = 0; i < 4u; i++) v[FP_LFS + i] = b[112u + i] & 0x7fu;
    v[FP_LKS] = b[116] & 1u; v[FP_LFW] = (b[116] >> 1) & 7u;
    v[FP_LPMS] = (b[116] >> 4) & 7u; v[FP_TRNSP] = b[117] & 0x7fu;
    for (uint32_t i = 0; i < 10u; i++) v[FP_NAME + i] = b[118u + i] & 0x7fu;
}

unsigned bb_fm6_patch_more_has(const uint8_t v[BB_FM6_PATCH_BYTES])
{
    unsigned has = 0, carriers = fm6_carriers(v[FP_ALG]);
    for (unsigned i = 0; i < 4u; i++) if (v[FP_PL1 + i] != 50u) has |= 1u << BB_FM6_MORE_BEND;
    for (unsigned k = 0; k < 6u; k++) {
        const uint8_t *o = v + k * FP_OP;
        if (!o[FP_OL]) continue;                                   /* a silent operator: nothing of it is heard */
        if ((FM6_ALG[v[FP_ALG] & 31u][k] & 0xc0u) == 0xc0u) has |= 1u << BB_FM6_MORE_GRIT;       /* the one that feeds itself */
        if (!(carriers >> k & 1u) && (o[FP_L1] != o[FP_L1 + 1] || o[FP_L1 + 1] != o[FP_L1 + 2])) has |= 1u << BB_FM6_MORE_BITE;   /* a modulator that falls */
    }
    return has;
}

void bb_fm6_patch_more(uint8_t v[BB_FM6_PATCH_BYTES], unsigned which, unsigned value)
{
    if (value > 127u) value = 127u;
    int by = (int)value - 64;
    if (!by) return;
    if (which == BB_FM6_MORE_BEND) {
        for (unsigned i = 0; i < 4u; i++) {
            int l = 50 + ((int)v[FP_PL1 + i] - 50) * (int)value / 64;
            v[FP_PL1 + i] = (uint8_t)(l < 0 ? 0 : l > 99 ? 99 : l);
        }
    } else if (which == BB_FM6_MORE_GRIT) {
        int fb = (int)v[FP_FB] + (by * 4 + (by < 0 ? -31 : 31)) / 63;
        v[FP_FB] = (uint8_t)(fb < 0 ? 0 : fb > 7 ? 7 : fb);
    } else if (which == BB_FM6_MORE_BITE) {
        unsigned carriers = fm6_carriers(v[FP_ALG]);
        for (unsigned k = 0; k < 6u; k++) if (!(carriers >> k & 1u))
            for (unsigned r = 1; r < 3u; r++) {                    /* the two decay rates; the attack and the release stay */
                int rate = (int)v[k * FP_OP + FP_R1 + r] - by * 24 / 64;
                v[k * FP_OP + FP_R1 + r] = (uint8_t)(rate < 0 ? 0 : rate > 99 ? 99 : rate);
            }
    }
}

/* MIDI and patch transpose together must stay inside the core's 0..127 note domain. Clamp the
 * unsigned MIDI input before converting to int32_t so malformed callers cannot wrap it negative. */
static int32_t bb_fm6_note_number(unsigned midi_note, const uint8_t *patch)
{
    int32_t note = (int32_t)(midi_note > 127u ? 127u : midi_note) + (int32_t)patch[FP_TRNSP] - 24;
    return note < 0 ? 0 : note > 127 ? 127 : note;
}

void bb_fm6_note_on(bb_fm6_voice *voice, const uint8_t patch[BB_FM6_PATCH_BYTES], unsigned midi_note, unsigned velocity)
{
    if (!voice || !patch) return;
    fm6_sine_load();
    bb_fm6_state s;
    memset(&s, 0, sizeof s);
    memcpy(s.patch, patch, FP_SIZE);
    fm6_lfo_reset(&s.lfo, s.patch);
    fm6_lfo_key(&s.lfo);
    s.time_q13 = 8192u;
    s.gate_samples = 1323u; s.live_level = 1.0f;
    int32_t note = bb_fm6_note_number(midi_note, s.patch);
    s.pitch16 = note * 16;
    fm6_note_init(&s.note, s.patch, note, (int32_t)velocity, 1, 8192u);
    s.active = 1;
    memset(voice, 0, sizeof *voice);
    memcpy(voice->opaque, &s, sizeof s);
}

static uint32_t bb_fm6_rand(uint32_t *state)
{
    uint32_t x = *state ? *state : 0x9E3779B9u;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    *state = x;
    return x;
}

static int32_t bb_fm6_random_signed(uint32_t *state)
{
    return (int32_t)(bb_fm6_rand(state) >> 1) - 0x3FFFFFFF;
}

/* Exact truncation of pitch16 * 2^24 / 192 without a 64-bit divide helper. */
static int32_t bb_fm6_pitch_log(int32_t pitch16)
{
    return pitch16 * 87381 + pitch16 / 3;
}

/* Match arithmetic (x * 24000) >> 26 exactly without a 64-bit multiply or conversion helper. */
static int32_t bb_fm6_output_scale(int32_t x)
{
    /* Build 95: under 2^22 either way, x * 375 (24000 = 375 * 64) fits 32 bits, and the arithmetic shift floors as
     * the long way below does: the same result in three operations (tests/test_fm6_carriers.c checks it) */
    if ((uint32_t)x + (1u << 22) < (1u << 23)) return (x * 375) >> 20;
    uint32_t magnitude = x < 0 ? 0u - (uint32_t)x : (uint32_t)x;
    uint32_t low_product = (magnitude & 0xffffu) * 24000u;
    uint32_t high_product = (magnitude >> 16) * 24000u + (low_product >> 16);
    uint32_t quotient = high_product >> 10;
    uint32_t remainder = (high_product & 0x3ffu) | (low_product & 0xffffu);
    if (x < 0) return -(int32_t)(quotient + (remainder != 0u));
    return (int32_t)quotient;
}

/* One control unit is a 1/32-octave change in envelope duration. 64 is exact-neutral;
 * the endpoints are about 1/4x and 4x. Compute once per hit, not in the sample loop. */
static uint16_t bb_fm6_decay_time(unsigned decay)
{
    uint32_t q = 8192u;
    if (decay < 64u) {
        /* Invert the upward ratio for shorter durations. */
        for (unsigned i = decay; i < 64u; i++) q = (q * 8192u + 4185u) / 8371u;
    } else for (unsigned i = 64u; i < decay; i++) q = (q * 8371u + 4096u) >> 13;
    return (uint16_t)q;
}

void bb_fm6_drum_hit_scaled(bb_fm6_voice *voice, const uint8_t patch[BB_FM6_PATCH_BYTES], unsigned midi_note,
                            unsigned velocity, const uint8_t params[4], uint32_t *random_state, float decay_scale)
{
    if (!voice || !patch || !params || !random_state) return;
    uint8_t control[4];
    for (unsigned i = 0; i < 4u; i++) control[i] = params[i] > 127u ? 127u : params[i];
    uint8_t shaped[BB_FM6_PATCH_BYTES];
    memcpy(shaped, patch, BB_FM6_PATCH_BYTES);

    /* PITCH: +/- one octave around the source note, in sixteenths of a semitone. */
    int32_t semitone16 = ((int32_t)control[0] - 64) * 3;
    unsigned decay = control[1];

    int32_t note = bb_fm6_note_number(midi_note, shaped);
    int32_t pitch_delta = semitone16;
    int32_t emphasis = ((int32_t)control[2] - 64) * (1 << 18);  /* +/- one octave of modulator level */
    if (control[3]) {
        int32_t depth = control[3];
        pitch_delta += (int32_t)(((int64_t)bb_fm6_random_signed(random_state) * (depth * 32)) >> 37); /* +/- 2 semitones */
        int32_t decay_delta = (int32_t)(((int64_t)bb_fm6_random_signed(random_state) * depth * 64) >> 37);
        decay = (unsigned)(decay_delta + (int32_t)decay < 0 ? 0 : decay_delta + (int32_t)decay > 127 ? 127 : decay_delta + (int32_t)decay);
        emphasis += (int32_t)(((int64_t)bb_fm6_random_signed(random_state) * depth * (1 << 24)) >> 37);
    }

    int32_t base_note = note;
    bb_fm6_note_on(voice, shaped, midi_note, velocity);
    bb_fm6_state *const s = (bb_fm6_state *)(void *)voice->opaque;   /* in place (as bb_fm6_modulate since Build 97): the state was copied out and back */
    s->pitch16 = (base_note * 16) + pitch_delta;
    /* Fixed-frequency operators are transposed too, so the PITCH macro moves the whole instrument. */
    int32_t pitch_log = bb_fm6_pitch_log(pitch_delta);
    for (unsigned op = 0; op < 6u; op++) if ((s->note.fixed >> op) & 1u) s->note.base[op] += pitch_log;
    s->pitch16_delta = pitch_delta;
    s->pitch_log = pitch_log;
    s->modlvl = emphasis;
    float scaled_time = (float)bb_fm6_decay_time(decay) * decay_scale;
    if (scaled_time < 256.0f) scaled_time = 256.0f;
    if (scaled_time > 65535.0f) scaled_time = 65535.0f;
    s->time_q13 = (uint16_t)(scaled_time + 0.5f);
    fm6_note_init(&s->note, s->patch, base_note, (int32_t)velocity, 1, s->time_q13);
    for (unsigned op = 0; op < 6u; op++) if ((s->note.fixed >> op) & 1u) s->note.base[op] += s->pitch_log;
    if (control[3]) for (unsigned op = 0; op < 6u; op++) if ((s->note.noise >> op) & 1u) {
        uint32_t draw = bb_fm6_rand(random_state);
        uint32_t phase = ((draw >> 16) * control[3]) / 127u;
        s->note.op[op].phase = (int32_t)(phase << 16);
    }
    s->gate = 1;
    s->gate_samples = 1323u; s->live_level = 1.0f;
    s->lfo_on = 1;
    s->released = 0;
    s->age_samples = 0;
}

void bb_fm6_drum_hit(bb_fm6_voice *voice, const uint8_t patch[BB_FM6_PATCH_BYTES], unsigned midi_note,
                     unsigned velocity, const uint8_t params[4], uint32_t *random_state)
{
    bb_fm6_drum_hit_scaled(voice, patch, midi_note, velocity, params, random_state, 1.0f);
}

/* Say which operators EMPHASIS moves, and how far, for the voice just hit: six weights in quarters, in the
 * patch's own order (operator 6 first). 0 puts back the rule BB1 has: every operator that is not a carrier. */
void bb_fm6_set_emphasis_map(bb_fm6_voice *voice, const int8_t *map)
{
    if (!voice) return;
    bb_fm6_state *const s = (bb_fm6_state *)(void *)voice->opaque;   /* in place (as bb_fm6_modulate since Build 97): the state was copied out and back */
    s->emph_on = map != 0;
    if (map) memcpy(s->emph, map, sizeof s->emph);
}

void bb_fm6_set_gate_samples(bb_fm6_voice *voice, uint32_t frames)
{
    if (!voice) return;
    bb_fm6_state *const s = (bb_fm6_state *)(void *)voice->opaque;   /* in place (as bb_fm6_modulate since Build 97): the state was copied out and back */
    s->gate_samples = frames;
}

void bb_fm6_modulate(bb_fm6_voice *voice, int32_t pitch16, int32_t emphasis, float level)
{
    if (!voice) return;
    /* Build 97: in place; called for every sounding FM voice every stretch, it copied the state in and out */
    bb_fm6_state *const s = (bb_fm6_state *)(void *)voice->opaque;
    s->live_pitch16 = pitch16; s->live_modlvl = emphasis;
    s->live_level = level < 0.0f ? 0.0f : level > 2.0f ? 2.0f : level;
}

void bb_fm6_note_off(bb_fm6_voice *voice)
{
    if (!voice) return;
    bb_fm6_state *const s = (bb_fm6_state *)(void *)voice->opaque;   /* in place (as bb_fm6_modulate since Build 97): the state was copied out and back */
    if (s->active && !s->released) { fm6_note_key(&s->note, s->patch, 0); s->released = 1; }
}

void bb_fm6_stop(bb_fm6_voice *voice)
{
    if (!voice) return;
    bb_fm6_state *const s = (bb_fm6_state *)(void *)voice->opaque;   /* in place (as bb_fm6_modulate since Build 97): the state was copied out and back */
    s->active = 0;
}

void bb_fm6_retrigger(bb_fm6_voice *voice, unsigned midi_note, unsigned velocity)
{
    if (!voice) return;
    bb_fm6_state *const s = (bb_fm6_state *)(void *)voice->opaque;   /* in place (as bb_fm6_modulate since Build 97): the state was copied out and back */
    if (!s->active) return;
    int32_t note = bb_fm6_note_number(midi_note, s->patch);
    s->pitch16 = note * 16 + s->pitch16_delta;
    fm6_note_init(&s->note, s->patch, note, (int32_t)velocity, 0, s->time_q13);
    fm6_lfo_key(&s->lfo);
    for (unsigned op = 0; op < 6u; op++) if ((s->note.fixed >> op) & 1u) s->note.base[op] += s->pitch_log;
    s->age_samples = 0;
    s->released = 0;
#ifdef BB_FM6_HALF
    s->half_left = 0;
#endif
}

int bb_fm6_render(bb_fm6_voice *voice, int32_t out[BB_FM6_BLOCK])
{
    if (!voice || !out) return 0;
    /* Build 96: in place (bb_fm6_state may alias the opaque words), not copied in and out every 32 samples */
    bb_fm6_state *const s = (bb_fm6_state *)(void *)voice->opaque;
    memset(out, 0, sizeof(int32_t) * BB_FM6_BLOCK);
#ifdef BB_FM6_HALF
    if (s->half_left) {                   /* the waiting half: no FM work in this call */
        s->half_left = 0;
        if (s->half_sounded) {
            int32_t dc = s->note.dc; const float lv = s->live_level;
            for (uint32_t i = 0; i < BB_FM6_BLOCK; i++) { int32_t x = s->half[i] - dc; dc += x >> 10; out[i] = (int32_t)(bb_fm6_output_scale(x) * lv); }
            s->note.dc = dc;
        }
        s->age_samples += BB_FM6_BLOCK;
        return s->half_sounded;
    }
#endif
    if (!s->active) return 0;

    if (s->gate && !s->released && s->age_samples >= s->gate_samples) { fm6_note_key(&s->note, s->patch, 0); s->released = 1; }

    int32_t live_log = bb_fm6_pitch_log(s->live_pitch16);
    if (live_log != s->live_pitch_log)
        for (unsigned op = 0; op < 6u; op++) if ((s->note.fixed >> op) & 1u) s->note.base[op] += live_log - s->live_pitch_log;
    s->live_pitch_log = live_log;

    int32_t bus[BB_FM6_BLOCK] = {0};
    /* Keep the shipped bank's zero-depth path byte-for-byte identical; advance the patch LFO only when it can
     * affect pitch or amplitude. The core samples and delay are block-rate, matching the original msfa adapter. */
    int32_t lfo_value = 0, lfo_delay = 0;
    if (s->lfo_on && (s->patch[FP_LPMD] || s->patch[FP_LAMD])) {
#ifdef BB_FM6_HALF
        (void)fm6_lfo_sample(&s->lfo); (void)fm6_lfo_delay(&s->lfo);   /* a half-rate block is two blocks of time */
#endif
        lfo_value = fm6_lfo_sample(&s->lfo);
        lfo_delay = fm6_lfo_delay(&s->lfo);
    }
    int sounded = fm6_note_compute(&s->note, s->patch, bus, lfo_value, lfo_delay,
                                   fm6_note_logfreq(s->pitch16 + s->live_pitch16, 0), s->patch[FP_ALG],
                                   s->patch[FP_FB], (int32_t[6]){0}, s->modlvl + s->live_modlvl,
                                   s->emph_on ? s->emph : 0);
#ifdef BB_FM6_HALF
    /* 32 samples at 22.05 kHz to 64 at 44.1 kHz: each sample, then the point halfway to the next by a 6-point Lagrange
     * curve (3, -25, 150, 150, -25, 3)/256 (flat to about 8 kHz; linear was 3 dB down at 7.5 kHz), 2.5 samples late;
     * the first 32 now, the rest next call. In 1/256ths of the Q24 bus so the sums fit 32 bits. */
    {
        int32_t up[2 * BB_FM6_BLOCK], *h = s->half_hist, any = 0;
        if (!sounded) memset(bus, 0, sizeof bus);
        for (uint32_t i = 0; i < BB_FM6_BLOCK; i++) {
            int32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = bus[i] >> 8;
            up[2 * i] = c * 256;
            up[2 * i + 1] = 3 * (a + f) - 25 * (b + e) + 150 * (c + d);
            h[0] = b; h[1] = c; h[2] = d; h[3] = e; h[4] = f;
            any |= a | b | c | d | e | f;
        }
        sounded = any != 0;
        memcpy(bus, up, sizeof bus);
        memcpy(s->half, up + BB_FM6_BLOCK, sizeof s->half);
        s->half_left = 1; s->half_sounded = (uint8_t)sounded;
    }
#endif
    if (sounded) {                       /* dc and the level in locals: out could alias the state for the compiler */
        int32_t dc = s->note.dc; const float lv = s->live_level;
        for (uint32_t i = 0; i < BB_FM6_BLOCK; i++) {
            int32_t x = bus[i] - dc;
            dc += x >> 10;
            out[i] = (int32_t)(bb_fm6_output_scale(x) * lv);
        }
        s->note.dc = dc;
    }
    if (fm6_note_done(&s->note, s->patch, s->patch[FP_ALG])) s->active = 0;
    s->age_samples += BB_FM6_BLOCK;
    return sounded;
}

int bb_fm6_done(const bb_fm6_voice *voice)
{
    if (!voice) return 1;
    /* Build 97: the one flag read in place; this copied the whole state (544 bytes) every 32 samples a voice */
    return !((const bb_fm6_state *)(const void *)voice->opaque)->active;
}
