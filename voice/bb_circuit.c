/* SPDX-License-Identifier: GPL-3.0-only */
#include "bb_circuit.h"
#include "../vendor/x0x/fastmath.h"   /* the firmware has no libm */
#include <string.h>

/* e^(ln(0.01) / n): the per-sample factor that falls 40 dB in n samples */
static float ring_factor(float ms, float rate) { return ms > 0 ? fm_expf(-4.60517f / (ms * 0.001f * rate)) : 0.0f; }
static float turn_of(float hz, float rate) { return 2.0f * fm_sinf(3.14159265f * hz / rate); }

/* Build 147: the first resonator's level; 0 for a voice with none */
static float res0_level(const bb_circuit_patch *p) { return p->nres ? p->res[0].level : 0.0f; }

/* a knob's ratio: 64 is 1, 0 is `low`, 127 is `high`, smooth in between */
static float knob_ratio(const bb_circuit_voice *v, unsigned moves)
{
    const bb_circuit_patch *p = v->patch;
    for (unsigned k = 0; p->knob && k < BB_CIRCUIT_KNOBS; k++) {
        if (p->knob[k].moves != moves) continue;
        /* There are 64 intervals below centre and 63 above it (0..64..127).
         * Keep the centre at 1 and make both physical endpoints reach their table limits. */
        unsigned value = v->knob[k];
        float t = ((float)value - 64.0f) / (value > 64u ? 63.0f : 64.0f);
        return t < 0 ? fm_powf(p->knob[k].low, -t) : fm_powf(p->knob[k].high, t);
    }
    return 1.0f;
}

void bb_circuit_init(bb_circuit *c, const bb_circuit_machine *machine, float sample_rate)
{
    memset(c, 0, sizeof *c);
    c->machine = machine; c->rate = sample_rate; c->noise = 0x2545F491u;
    /* The rate stays fixed until reinitialization; the 90 ms release is not a control. */
    c->dist_let_go = 1.0f - fm_expf(-1.0f / (0.09f * c->rate));
    bb_circuit_dist(c, 0.5f, 0.5f, 0.0f);
    for (unsigned v = 0; v < BB_CIRCUIT_VOICES; v++) {
        c->voice[v].patch = machine && v < machine->voices ? &machine->voice[v] : 0;
        c->voice[v].metal_hz = machine ? machine->metal_hz : 0;
        c->voice[v].gate = 1.0f; c->voice[v].rise = 1.0f;
        memset(c->voice[v].knob, 64, BB_CIRCUIT_KNOBS);
        c->voice[v].pan_l = c->voice[v].pan_r = 0.70710678f;
    }
}

void bb_circuit_pan(bb_circuit *c, unsigned voice, unsigned pan)
{
    if (voice >= BB_CIRCUIT_VOICES) return;
    unsigned p = pan > 127 ? 127 : pan;
    /* The panel's integer midpoint is 64; keep it exactly centred while still reaching both endpoints. */
    float t = p <= 64u ? (float)p * (0.5f / 64.0f) : 0.5f + (float)(p - 64u) * (0.5f / 63.0f);
    c->voice[voice].pan_l = fm_sinf((1.0f - t) * 1.5707963f);
    c->voice[voice].pan_r = fm_sinf(t * 1.5707963f);
}

void bb_circuit_knob(bb_circuit *c, unsigned voice, unsigned knob, unsigned value)
{
    if (voice < BB_CIRCUIT_VOICES && knob < BB_CIRCUIT_KNOBS) c->voice[voice].knob[knob] = (uint8_t)(value > 127 ? 127 : value);
}

void bb_circuit_assign(bb_circuit *c, unsigned voice, const bb_circuit_patch *patch, const float *metal_hz)
{
    if (voice >= BB_CIRCUIT_VOICES) return;
    bb_circuit_voice *v = &c->voice[voice];
    uint8_t knob[BB_CIRCUIT_KNOBS];
    float pan_l = v->pan_l, pan_r = v->pan_r;
    memcpy(knob, v->knob, sizeof knob);
    memset(v, 0, sizeof *v);
    memcpy(v->knob, knob, sizeof knob);
    v->pan_l = pan_l; v->pan_r = pan_r;
    v->patch = patch; v->metal_hz = metal_hz; v->gate = 1.0f; v->rise = 1.0f;
}
void bb_circuit_mod(bb_circuit *c, unsigned voice, float pitch_ratio, float gain)
{
    if (voice >= BB_CIRCUIT_VOICES) return;
    bb_circuit_voice *v = &c->voice[voice];
    v->mod_turn = pitch_ratio; v->mod_gain = gain;
    for (unsigned m = 0; m < BB_METAL; m++) v->metal_live[m] = (uint32_t)((float)v->metal_step[m] * pitch_ratio);
}
void bb_circuit_cut(bb_circuit *c, unsigned voice, float fade_ms)
{
    if (voice >= BB_CIRCUIT_VOICES || !c->voice[voice].active) return;
    c->voice[voice].gate_k = fade_ms > 0 ? ring_factor(fade_ms, c->rate) : 0.0f;
    if (fade_ms <= 0) { c->voice[voice].gate = 0.0f; }
    else if (c->voice[voice].gate_k >= 1.0f) c->voice[voice].gate_k = 0.9999f;
    c->voice[voice].gate = c->voice[voice].gate > 0.99999f ? 0.99999f : c->voice[voice].gate;   /* below 1 = letting go */
}
int bb_circuit_sounding(const bb_circuit *c, unsigned voice) { return voice < BB_CIRCUIT_VOICES && c->voice[voice].active; }

void bb_circuit_hit(bb_circuit *c, unsigned voice, float velocity)
{
    if (voice >= BB_CIRCUIT_VOICES || !c->voice[voice].patch) return;
    float k[BB_K_COUNT];
    for (unsigned m = 0; m < BB_K_COUNT; m++) k[m] = knob_ratio(&c->voice[voice], m);
    bb_circuit_hit_with(c, voice, velocity, k, 0.0f);
}

/* Everything a knob changes is worked out here, once per hit, so the per-sample loop has no pow or sin in it. */
void bb_circuit_hit_with(bb_circuit *c, unsigned voice, float velocity, const float k[BB_K_COUNT], float rise_ms)
{
    if (voice >= BB_CIRCUIT_VOICES) return;
    bb_circuit_voice *v = &c->voice[voice];
    const bb_circuit_patch *p = v->patch;
    if (!p || !p->gain) return;
    v->gate = 1.0f; v->gate_k = 1.0f;
    v->rise = rise_ms > 0 ? 0.0f : 1.0f; v->rise_step = rise_ms > 0 ? 1.0f / (rise_ms * 0.001f * c->rate) : 0.0f;
    float force = k[BB_K_FORCE] < 0.1f ? 0.1f : k[BB_K_FORCE];
    v->level = p->gain * velocity * k[BB_K_LEVEL]; v->res_back = 1.0f / force;
    v->pulse_len = v->pulse_left = p->pulse_ms > 0 ? (uint16_t)(p->pulse_ms * k[BB_K_SOFT] * 0.001f * c->rate) : 0u;
    if (v->pulse_len > 400u) v->pulse_len = v->pulse_left = 400u;
    v->fm = p->fm * k[BB_K_FM];
    v->couple = p->couple * k[BB_K_FM]; if (v->couple > 0.6f) v->couple = 0.6f;   /* Build 138; past this the pair's turn nears 2 */
    for (unsigned r = 0; r < p->nres; r++) {
        if (!p->res[r].level) continue;
        float hz = p->res[r].hz * k[BB_K_TUNE] * (r ? k[BB_K_DETUNE] : 1.0f);
        if (hz > c->rate * 0.3f) hz = c->rate * 0.3f;
        v->turn[r] = turn_of(hz, c->rate);
        if (p->excite > 0) v->strike[r] = 0;      /* Build 107: struck only by the exciter (render) */
        else if (v->pulse_len) v->strike[r] = p->res[r].level * force;  /* delivered over the pulse, in render */
        else {
            /* the pulse lands on a circuit that may still be ringing: it adds to it, as on the real board */
            v->y[r] += p->res[r].level * force;
            /* ...but only so far: the real circuit's amplifier runs out of supply, and so does this one */
            float top = p->res[r].level * force * 1.6f; if (v->y[r] > top) v->y[r] = top; if (v->x[r] > top) v->x[r] = top; else if (v->x[r] < -top) v->x[r] = -top;
        }
        v->settle[r] = (p->res[r].start_ratio - 1.0f) * k[BB_K_SWEEP];
        v->settle_k[r] = ring_factor(p->res[r].settle_ms * 2.0f, c->rate);
        v->ring_k[r] = ring_factor(p->res[r].ring_ms * k[BB_K_DECAY], c->rate);
    }
    if (p->metal_level) {
        v->metal_env = 1.0f; v->metal_k = ring_factor(p->metal_ring_ms * k[BB_K_DECAY], c->rate);
        for (unsigned m = 0; m < BB_METAL; m++)
            v->metal_step[m] = (uint32_t)((v->metal_hz ? v->metal_hz[m] : 0.0f) * k[BB_K_TUNE] * (m & 1u ? k[BB_K_DETUNE] : 1.0f) / c->rate * 4294967296.0f);
        float band = p->metal_band_hz * k[BB_K_TONE] * k[BB_K_TUNE];
        if (band > c->rate * 0.3f) band = c->rate * 0.3f;
        v->band_f = turn_of(band, c->rate);
        v->high_g = fm_expf(-6.2831853f * p->metal_high_hz * k[BB_K_TUNE] / c->rate);
    }
    v->wash_env = 0; v->hold_step = 0;
    if (p->wash_level) {
        v->wash_env = 1.0f; v->wash_k = ring_factor(p->wash_ring_ms * k[BB_K_DECAY], c->rate);
        float whz = p->wash_hz * k[BB_K_TONE] * k[BB_K_TUNE]; if (whz > c->rate * 0.24f) whz = c->rate * 0.24f;
        v->wash_f = turn_of(whz, c->rate); v->w_lo = v->w_bp = 0;
    }
    if (p->grain_hz) { float g = p->grain_hz * k[BB_K_TUNE]; if (g > c->rate * 0.5f) g = c->rate * 0.5f; v->hold_step = (uint32_t)(g / c->rate * 4294967296.0f); v->hold_phase = 0; v->hold = 0; }
    if (p->noise_level) {
        v->noise_k = ring_factor(p->noise_ring_ms * (res0_level(p) ? 1.0f : k[BB_K_DECAY]), c->rate);
        v->noise_env = 1.0f; v->excite_z = 0;
        /* Build 107: a harder mallet (TONE up) puts its band above the body's modes; brought up so it is brighter, not quieter */
        /* Build 114: and as hard as the strike. The body's output is brought back by 1 / force like every struck resonator
         * (res_back), so an exciter that ignored the force made a soft MIDI note 17 dB too loud and an accent quieter. */
        v->excite = p->excite * force * (k[BB_K_TONE] > 1.0f ? fm_powf(k[BB_K_TONE], 0.75f) : 1.0f);
        v->noise_in = p->noise_rise_ms > 0 ? 0.0f : 1.0f; v->noise_in_step = p->noise_rise_ms > 0 ? 1.0f / (p->noise_rise_ms * k[BB_K_SOFT] * 0.001f * c->rate) : 0.0f;
        v->noise_gain = p->noise_level * k[BB_K_SNAPPY] * k[BB_K_COLOR];
        float nhz = p->noise_hz * (p->excite > 0 ? k[BB_K_TONE] : res0_level(p) || p->tone_hz ? 1.0f : k[BB_K_TONE]) * (res0_level(p) ? 1.0f : k[BB_K_TUNE]);
        /* The noise SVF has damping 0.7: stability requires f*f + 1.4*f < 4.
         * A 0.24-rate ceiling keeps f = 2*sin(pi*hz/rate) below 1.38. */
        if (nhz > c->rate * 0.24f) nhz = c->rate * 0.24f;
        v->noise_f = turn_of(nhz, c->rate);
        float gap = p->burst_ms * k[BB_K_SIZE];
        v->burst_count = p->bursts; v->burst_gap = (uint32_t)(gap * 0.001f * c->rate); v->burst_left = v->burst_gap;
        if (!v->burst_gap) v->burst_count = 0;
        v->burst_k = ring_factor(gap * 1.5f, c->rate);
        v->tail = k[BB_K_TAIL];
    }
    v->shake_energy = 0;
    if (p->shake > 0 && p->noise_level) {           /* Build 100: shaken, not struck: the noise waits for the first collision */
        /* Build 115: shaken as hard as it is struck: a soft strike moves fewer beads for less time, not only quieter */
        float beads = p->shake * k[BB_K_SIZE] * force, chance = beads / 2048.0f;    /* STK: nObjects in 1024 a sample at 22 kHz */
        if (chance > 0.9f) chance = 0.9f;
        v->noise_env = 0; v->shake_energy = 1.0f;
        v->shake_k = ring_factor(p->shake_ms * k[BB_K_DECAY] * (0.5f + 0.5f * force), c->rate);
        v->shake_p = (uint32_t)(chance * 4294967295.0f);
        v->shake_rng = 0x9E3779B9u ^ (uint32_t)voice * 0x85EBCA6Bu ^ c->noise;
        if (!v->shake_rng) v->shake_rng = 1u;
    }
    if (p->lfsr && !v->lfsr) v->lfsr = 1;           /* Build 115: the register runs on from hit to hit, as a chip's does */
    if (p->wire_hz > 0) {                           /* Build 115: pluck the string */
        unsigned line = BB_WIRES;
        for (unsigned w = 0; w < BB_WIRES; w++) if (c->wire_owner[w] == voice + 1u) line = w;
        if (line == BB_WIRES) {                     /* none yet: one nobody holds, or the next in turn (its holder falls silent) */
            for (unsigned w = 0; w < BB_WIRES && line == BB_WIRES; w++) if (!c->wire_owner[w] || !c->voice[c->wire_owner[w] - 1u].active) line = w;
            if (line == BB_WIRES) { line = c->wire_turn; c->wire_turn = (uint8_t)((c->wire_turn + 1u) % BB_WIRES); }
            if (c->wire_owner[line]) c->voice[c->wire_owner[line] - 1u].wire = 0;
            c->wire_owner[line] = (uint8_t)(voice + 1u);
            for (unsigned i = 0; i < BB_WIRE_LEN; i++) c->wire_line[line][i] = 0;
            v->wire_pos = 0; v->wire_z = 0;
        }
        float hz = p->wire_hz * k[BB_K_TUNE], len = c->rate / (hz > 20.0f ? hz : 20.0f);
        v->wire = c->wire_line[line];
        v->wire_len = (uint16_t)(len > (float)BB_WIRE_LEN ? (float)BB_WIRE_LEN : len < 8.0f ? 8.0f : len + 0.5f);
        if (v->wire_pos >= v->wire_len) v->wire_pos = 0;
        v->wire_g = fm_expf(-4.6052f * ((float)v->wire_len / c->rate) / (p->wire_ring_ms * k[BB_K_DECAY] * 0.001f));
        v->wire_d = p->wire_damp * 0.5f; v->wire_env = 1.0f;
        /* the pick: noise laid along the string, on top of what still rings, with its top taken off above about four
         * times the string's pitch; a soft pick (TONE down, as a soft strike is) is rounder. The level follows the
         * strike through the voice's own level, so the force is not applied a second time here. */
        uint32_t dice = 0x9E3779B9u ^ (uint32_t)voice * 0x85EBCA6Bu ^ c->noise; if (!dice) dice = 1u;
        float pick = k[BB_K_TONE] * 4.0f * 6.2831853f * hz / c->rate; if (pick > 1.0f) pick = 1.0f; else if (pick < 0.01f) pick = 0.01f;
        float z = 0, mean = 0;
        for (unsigned i = 0; i < v->wire_len; i++) { dice ^= dice << 13; dice ^= dice >> 17; dice ^= dice << 5; z += pick * ((float)(int32_t)dice * (1.0f / 2147483648.0f) - z); mean += z; }
        mean /= (float)v->wire_len; z = 0; dice = 0x9E3779B9u ^ (uint32_t)voice * 0x85EBCA6Bu ^ c->noise; if (!dice) dice = 1u;
        const float pick_gain = 0.3f / (pick < 0.09f ? 0.3f : fm_powf(pick, 0.5f));
        for (unsigned i = 0; i < v->wire_len; i++) { dice ^= dice << 13; dice ^= dice >> 17; dice ^= dice << 5; z += pick * ((float)(int32_t)dice * (1.0f / 2147483648.0f) - z); v->wire[i] += (z - mean) * pick_gain * 3.0f; }
    } else v->wire = 0;
    v->click_env = p->click * k[BB_K_ATTACK];
    v->tone_k = p->tone_hz ? 1.0f - fm_expf(-6.2831853f * p->tone_hz * k[BB_K_TONE] / c->rate) : 1.0f;
    if (v->tone_k > 1.0f) v->tone_k = 1.0f;
    v->noise_tone_k = p->noise_tone_hz ? 1.0f - fm_expf(-6.2831853f * p->noise_tone_hz * k[BB_K_TONE] / c->rate) : 1.0f;
    if (v->noise_tone_k > 1.0f) v->noise_tone_k = 1.0f;
    v->mod_turn = 1.0f; v->mod_gain = 1.0f;
    v->drive = p->drive * k[BB_K_DRIVE]; if (v->drive > 3.0f) v->drive = 3.0f;
    if (v->drive > 0.3f) v->drive_back = (27.0f + 9.0f * v->drive * v->drive) / (v->drive * (27.0f + v->drive * v->drive)); else v->drive = 0.0f;   /* a soft hit stays clean */
    for (unsigned m = 0; m < BB_METAL; m++) v->metal_live[m] = v->metal_step[m];
    v->active = 1;
    if (p->choke)
        for (unsigned o = 0; o < BB_CIRCUIT_VOICES; o++)
            if (o != voice && c->voice[o].patch && c->voice[o].patch->choke == p->choke) { c->voice[o].metal_env = 0; c->voice[o].noise_env = 0; c->voice[o].wash_env = 0; c->voice[o].shake_energy = 0; }
}

void bb_circuit_dist(bb_circuit *c, float clip, float sat, float age)
{
    /* up to 26 times the level into a soft clip, brought back so a hit of ordinary size (0.55) is as loud as it was */
    c->dist_gain = 2.0f + 24.0f * clip * clip; c->dist_lop = 0.4f * sat;
    { float x = 0.55f * c->dist_gain; x = x > 3.0f ? 3.0f : x; c->dist_back = 0.55f / bb_soft(x); }
    c->dist_back *= 1.0f - 0.3f * clip;            /* a squashed sound is louder for the same peak: taken back a little */
    /* AGE (Will, 25 November: "distortion age doesn't seem to do much and could be pushed much more, maybe it should
     * have a compressor added to its chain"). An older box: much duller, 12 kHz down to 420 Hz (it stopped at 1.2 kHz),
     * and squashed: a compressor after the clip, which holds the hit down and brings its tail up by as much as 10 dB. */
    /* The amount already kept for the compressor also identifies this fixed-rate filter.
     * Leave AGE0 on its original path; only a positive, unchanged AGE skips the expensive setup. */
    if (age > 0.01f) {
        if (age != c->dist_squash)
            c->dist_k = 1.0f - fm_expf(-6.2831853f * (12000.0f * fm_powf(0.035f, age)) / c->rate);
    } else c->dist_k = 1.0f;
    c->dist_squash = age;
}
void bb_circuit_fx(bb_circuit *c, unsigned voice, float delay, float spring, float dist, float phase)
{
    if (voice >= BB_CIRCUIT_VOICES) return;
    bb_circuit_voice *v = &c->voice[voice];
    v->fx_delay = delay; v->fx_spring = spring; v->fx_phase = phase;
    v->dist_mix = dist < 0 ? 0.0f : dist > 1 ? 1.0f : dist;
}

enum { BB_CIRCUIT_PIECE = 64 };
_Static_assert(BB_CIRCUIT_PIECE == 64, "render workspace must match the piece size");
/* One voice through one piece (Build 108). Its own function, every pointer restrict: a store to the sums, the buses or
 * the workspace can then never be the voice's own state, so that state stays in registers through the piece. Inside
 * render, with the workspace in the instance (PR 211, Build 107), each such store could have been the voice, and its
 * fields were fetched again after every one: on the unit, 107's sound code peaked about 2 points above 106's (Codex,
 * 5 December). Not inlined, so the restrict holds whatever the compiler. The same arithmetic in the same order. */
static __attribute__((noinline)) void render_voice(const bb_circuit *restrict c, bb_circuit_voice *restrict v,
    const float *restrict wa, float *restrict acc, float *restrict acc_l, float *restrict acc_r, float *restrict delay,
    float *restrict spring, float *restrict phase_l, float *restrict phase_r, unsigned piece)
{
    const bb_circuit_patch *const p = v->patch;
    const int excited = p->excite > 0;            /* Build 107's exciter: only the BODY patches */
    float excite_z = v->excite_z;
    for (unsigned i = 0; i < piece && v->active; i++) {
        const float white = wa[i];
                float s = 0, noise_s = 0, alive = 0;
        float land = 0;
        if (v->pulse_left) {                          /* a rounded pulse: a triangle whose area is 1 */
            float at = (float)(v->pulse_len - v->pulse_left) + 0.5f, half = (float)v->pulse_len * 0.5f;
            land = (at < half ? at : (float)v->pulse_len - at) / (half * half);
            v->pulse_left--;
        }
        float bender = v->x[1];                       /* last sample's second resonator, for fm */
        float driven = excite_z; excite_z = 0;        /* Build 107: last sample's struck noise (0 once it is gone) */
        const float joined = v->couple, other[2] = {v->y[1], v->y[0]};   /* Build 138: where each of the two bodies was */
        for (unsigned r = 0; r < p->nres; r++) {
            if (!p->res[r].level) continue;
            float turn = v->turn[r] * (1.0f + v->settle[r]) * v->mod_turn;
            if (p->pull > 0) turn *= 1.0f + p->pull * (v->x[r] * v->x[r] + v->y[r] * v->y[r]);
            if (v->fm > 0 && r == 0) turn *= 1.0f + v->fm * bender;
            if (turn > 1.2f) turn = 1.2f; else if (turn < 0.0f) turn = 0.0f;       /* the rotating pair stays stable */
            v->settle[r] *= v->settle_k[r];
            if (land > 0) v->y[r] += v->strike[r] * land;
            if (excited) v->y[r] += v->excite * p->res[r].level * driven;   /* Build 107: driven by the struck noise */
            if (joined > 0 && r < 2) v->x[r] += turn * joined * other[r];
            v->x[r] -= turn * v->y[r]; v->y[r] += turn * v->x[r];
            v->x[r] *= v->ring_k[r]; v->y[r] *= v->ring_k[r];
            /* The pair's turn is moved by its own swing (pull, fm) while it rings; at the top of its range that can
             * feed it, and it grew without end until the sum was no longer a number (found by Codex's monkey test
             * on Build 53: NORTH at a pitch of 127). No sound here swings past 8 in earnest, so past that it is
             * pulled straight back. */
            if (v->x[r] * v->x[r] + v->y[r] * v->y[r] > 64.0f) { v->x[r] *= 0.25f; v->y[r] *= 0.25f; }
            if (!(p->quiet >> r & 1u)) s += v->x[r];
            alive += v->x[r] * v->x[r] + v->y[r] * v->y[r];
        }
        if (v->pulse_left) alive += 1.0f;
        s = (s + p->bend * s * s) * v->res_back;
        if (p->fold > 0) {                            /* past full scale it comes back: a triangle fold, twice at most */
            s *= 1.0f + p->fold;
            if (s > 1.0f) s = 2.0f - s; else if (s < -1.0f) s = -2.0f - s;
            if (s > 1.0f) s = 2.0f - s; else if (s < -1.0f) s = -2.0f - s;
        }
        float hiss = white;
        if (v->hold_step) { uint32_t was = v->hold_phase; v->hold_phase += v->hold_step;
            if (v->hold_phase < was) {
                if (p->lfsr) { unsigned l = v->lfsr, bit = (l ^ (l >> (p->lfsr == 2 ? 6 : 1))) & 1u; l = (l >> 1) | (bit << 14); v->lfsr = (uint16_t)l; v->hold = l & 1u ? 0.6f : -0.6f; }   /* Build 115 */
                else v->hold = white;
            }
            hiss = v->hold; }
        if (v->wire) {                                /* Build 115: the string goes round once more */
            float out = v->wire[v->wire_pos], round = out + v->wire_d * (v->wire_z - out);
            v->wire_z = out; v->wire[v->wire_pos] = round * v->wire_g;
            if (++v->wire_pos >= v->wire_len) v->wire_pos = 0;
            float size = out < 0 ? -out : out; v->wire_env = size > v->wire_env ? size : v->wire_env * 0.9995f;
            s += out; alive += v->wire_env * v->wire_env;
        }
        if (p->metal_level && v->metal_env > 1e-4f) {
            float bank = 0;
            if (p->metal_ring) {                      /* pairs multiplied: two squares' product is their exclusive-or */
                for (unsigned m = 0; m < BB_METAL; m += 2) {
                    v->metal_phase[m] += v->metal_live[m]; v->metal_phase[m + 1] += v->metal_live[m + 1];
                    bank += (v->metal_phase[m] ^ v->metal_phase[m + 1]) >> 31 ? 2.0f : -2.0f;
                }
            } else
            for (unsigned m = 0; m < BB_METAL; m++)
                if (p->metal >> m & 1u) { v->metal_phase[m] += v->metal_live[m]; bank += v->metal_phase[m] >> 31 ? 1.0f : -1.0f; }
            v->band_lo += v->band_f * v->band_bp; float hp = bank - v->band_lo - 0.4f * v->band_bp; v->band_bp += v->band_f * hp;
            float band = v->band_bp;
            v->high_z = v->high_g * v->high_z + (1.0f - v->high_g) * band;
            s += (band - v->high_z) * v->metal_env * p->metal_level;
            v->metal_env *= v->metal_k; alive += v->metal_env;
        }
        if (p->noise_level && (v->noise_env > 1e-4f || v->shake_energy > 1e-4f)) {
            if (v->shake_energy > 1e-4f) {             /* Build 100: a collision now and then, as hard as the shaking still is */
                uint32_t r = v->shake_rng; r ^= r << 13; r ^= r >> 17; r ^= r << 5; v->shake_rng = r;
                if (r < v->shake_p) v->noise_env += v->shake_energy;
                v->shake_energy *= v->shake_k; alive += v->shake_energy;
            }
            v->n_lo += v->noise_f * v->n_bp; float hp = hiss - v->n_lo - 0.7f * v->n_bp; v->n_bp += v->noise_f * hp;
            float shaped = p->noise_filter == BB_NOISE_LOW ? v->n_lo : p->noise_filter == BB_NOISE_BAND ? v->n_bp : hp;
            if (v->noise_in < 1.0f) { shaped *= v->noise_in; v->noise_in += v->noise_in_step; }
            if (p->rattle > 0) { float swing = v->x[0] < 0 ? -v->x[0] : v->x[0]; swing = swing * 3.0f > 1.0f ? 1.0f : swing * 3.0f; shaped *= 1.0f - p->rattle + p->rattle * swing; }
            float noise_voice = shaped * v->noise_env * v->noise_gain;
            if (excited) excite_z = shaped * v->noise_env;
            if (p->noise_tone_hz) noise_s += noise_voice; else s += noise_voice;
            v->noise_env *= v->burst_count ? v->burst_k : v->noise_k; alive += v->noise_env;
            if (v->burst_count && !--v->burst_left) {
                v->burst_left = v->burst_gap; v->noise_env = --v->burst_count ? 1.0f : v->tail;
                if (p->burst_jitter > 0) { int32_t j = (int32_t)((float)v->burst_gap * p->burst_jitter * white); v->burst_left = (uint32_t)((int32_t)v->burst_gap + j < 8 ? 8 : (int32_t)v->burst_gap + j); }
            }
        }
        if (v->wash_env > 1e-4f) {                    /* the second band: its own filter, its own decay */
            v->w_lo += v->wash_f * v->w_bp; float hp = hiss - v->w_lo - 0.35f * v->w_bp; v->w_bp += v->wash_f * hp;
            float wash_voice = v->w_bp * v->wash_env * p->wash_level;
            if (p->noise_tone_hz) noise_s += wash_voice; else s += wash_voice;
            v->wash_env *= v->wash_k; alive += v->wash_env;
        }
        if (v->click_env > 1e-4f) { s += v->click_env; v->click_env *= 0.6f; alive += v->click_env; }
        v->tone_z += v->tone_k * (s - v->tone_z);
        float shaped = v->tone_z;
        if (p->noise_tone_hz) {
            v->noise_tone_z += v->noise_tone_k * (noise_s - v->noise_tone_z);
            shaped += v->noise_tone_z;
        }
        if (v->drive > 0) {                           /* its own soft clip: x(27+x^2)/(27+9x^2), brought back to the level it had */
            float x = shaped * v->drive; x = x > 3.0f ? 3.0f : x < -3.0f ? -3.0f : x;
            shaped = bb_soft(x) * v->drive_back;
        }
        float voiced = shaped * v->level * v->mod_gain;
        if (v->rise < 1.0f) { voiced *= v->rise; v->rise += v->rise_step; }
        if (v->gate < 1.0f) { voiced *= v->gate; v->gate *= v->gate_k; if (v->gate < 1e-4f) alive = 0; }
        if (v->dist_mix > 0) {
            float x = voiced * c->dist_gain; x += c->dist_lop * x * x;               /* lopsided: the octave comes up with the odd harmonics */
            x = x > 3.0f ? 3.0f : x < -3.0f ? -3.0f : x;
            x = bb_soft(x) * c->dist_back;
            v->dist_z += c->dist_k * (x - v->dist_z);
            if (c->dist_squash > 0.01f) {
                float size = v->dist_z < 0 ? -v->dist_z : v->dist_z;
                if (size > v->dist_env) v->dist_env = size; else v->dist_env += c->dist_let_go * (size - v->dist_env);
                v->dist_z2 = v->dist_z * (1.0f + 2.5f * c->dist_squash) / (1.0f + 6.0f * c->dist_squash * v->dist_env);
            } else v->dist_z2 = v->dist_z;
            voiced += (v->dist_z2 - voiced) * v->dist_mix;
        }
        if (delay) {
            delay[i] += voiced * v->fx_delay; spring[i] += voiced * v->fx_spring;
            if (v->fx_phase > 0) { float ph = voiced * v->fx_phase; phase_l[i] += ph * v->pan_l; phase_r[i] += ph * v->pan_r; voiced -= ph; }
        }
        acc[i] += voiced;
        acc_l[i] += voiced * v->pan_l;
        acc_r[i] += voiced * v->pan_r;
        if (alive < 1e-7f) { v->active = 0; break; }
    }
    v->excite_z = excite_z;
}
#ifdef BB_STEMS
float *bb_circuit_stem[BB_CIRCUIT_VOICES];
#endif
static void render(bb_circuit *c, float *out, float *left, float *right, const bb_circuit_bus *bus, unsigned frames)
{
    /* Build 71: only the voices sounding when the block starts are visited (a voice can stop inside a block but never
     * start: hits come between blocks), in the same order, so the sum is the same to the bit. With none sounding, only
     * the noise runs on, so that what follows is the same as before. On a unit the empty visits were a block's cost
     * whether anything played or not (fm1-emu: this function was 7% of all the time at idle). */
    uint8_t live[BB_CIRCUIT_VOICES]; unsigned lives = 0;
    for (unsigned n = 0; n < BB_CIRCUIT_VOICES; n++) if (c->voice[n].active) live[lives++] = (uint8_t)n;
    if (!lives) {
        for (unsigned i = 0; i < frames; i++) { c->noise ^= c->noise << 13; c->noise ^= c->noise >> 17; c->noise ^= c->noise << 5; }
        return;
    }
    /* Build 92: voice by voice, in pieces of 64 samples, rather than sample by sample: each voice's state stays in the
     * processor's registers through the piece. Every sum is made in the same order as before (each sample's voices
     * added in turn, starting from nothing, and only then added to what is in out), so the sound is the same to the bit. */
    uint32_t noise = c->noise;
    const float white_scale = 1.0f / 2147483648.0f;
    for (unsigned at = 0; at < frames; at += BB_CIRCUIT_PIECE) {
        const unsigned piece = frames - at < BB_CIRCUIT_PIECE ? frames - at : BB_CIRCUIT_PIECE;
        for (unsigned i = 0; i < piece; i++) {
            noise ^= noise << 13; noise ^= noise >> 17; noise ^= noise << 5;
            c->render_white_at[i] = (float)(int32_t)noise * white_scale;
            c->render_acc[i] = c->render_acc_l[i] = c->render_acc_r[i] = 0;
        }
        for (unsigned l = 0; l < lives; l++) {
            bb_circuit_voice *v = &c->voice[live[l]];
            float *const d = bus ? bus->delay + at : 0, *const sp = bus ? bus->spring + at : 0;
            float *const pl = bus ? bus->phase_l + at : 0, *const pr = bus ? bus->phase_r + at : 0;
#ifdef BB_STEMS
            if (!bb_circuit_stem[live[l]])   /* nothing taken (the recording is off, or past the block): straight in */
                render_voice(c, v, c->render_white_at, c->render_acc, c->render_acc_l, c->render_acc_r, d, sp, pl, pr, piece);
            else {   /* the voice alone first, then added: 0 + x is x, so the sum is what it was */
                static float tl[BB_CIRCUIT_PIECE], tr[BB_CIRCUIT_PIECE];   /* not on the interrupt stack; one core renders these */
                float *stem = bb_circuit_stem[live[l]];
                for (unsigned i = 0; i < piece; i++) tl[i] = tr[i] = 0;
                render_voice(c, v, c->render_white_at, c->render_acc, tl, tr, d, sp, pl, pr, piece);
                for (unsigned i = 0; i < piece; i++) { c->render_acc_l[i] += tl[i]; c->render_acc_r[i] += tr[i]; }
                if (stem) for (unsigned i = 0; i < piece; i++) stem[at + i] += (tl[i] + tr[i]) * 0.70710678f;
            }
#else
            render_voice(c, v, c->render_white_at, c->render_acc, c->render_acc_l, c->render_acc_r, d, sp, pl, pr, piece);
#endif
        }
        if (out) for (unsigned i = 0; i < piece; i++) out[at + i] += c->render_acc[i];
        if (left) for (unsigned i = 0; i < piece; i++) { left[at + i] += c->render_acc_l[i]; right[at + i] += c->render_acc_r[i]; }
    }
    c->noise = noise;
}
void bb_circuit_render(bb_circuit *c, float *out, unsigned frames) { render(c, out, 0, 0, 0, frames); }
void bb_circuit_render_stereo(bb_circuit *c, float *left, float *right, unsigned frames) { render(c, 0, left, right, 0, frames); }
void bb_circuit_render_buses(bb_circuit *c, float *left, float *right, const bb_circuit_bus *bus, unsigned frames) { render(c, 0, left, right, bus, frames); }

#define KNOB_LEVEL {BB_K_LEVEL, 0.05f, 2.0f, "LEVEL"}
#define KNOB_OFF {BB_K_NONE, 1, 1, ""}
/* the expanded page's usual members */
#define X_TUNE {BB_K_TUNE, 0.5f, 2.0f, "TUNE"}
#define X_DECAY {BB_K_DECAY, 0.3f, 3.0f, "DECAY"}
#define X_SWEEP {BB_K_SWEEP, 0.05f, 3.0f, "SWEEP"}
#define X_ATTACK {BB_K_ATTACK, 0.05f, 4.0f, "ATTACK"}
#define X_COLOR {BB_K_COLOR, 0.05f, 8.0f, "COLOR"}
#define X_DETUNE {BB_K_DETUNE, 0.75f, 1.3333f, "DETUNE"}
#define X_TONE {BB_K_TONE, 0.4f, 2.0f, "TONE"}
/* The TR-808. Pitches and ring times MEASURED from reference/808 (Alex Ball Patreon pack, medians of 8 takes):
 * BD starts near 70 Hz and settles to 48-50, ringing 235 / 412 / 1076 ms at short / medium / long decay;
 * SD bodies at 176 and 324 Hz; toms settle at 88 / 137 / 188 Hz; cowbell partials at 524 and 798 Hz;
 * the hats and cymbal are led by a partial near 6.98 kHz. Knobs 0-3 are the real panel: BD has TONE and DECAY,
 * SD has TONE and SNAPPY, the toms have TUNING, CY has TONE and DECAY, OH has DECAY; the rest have LEVEL only.
 * Knobs 4-7 are the expanded page (after the TR-1000's analogue 808: BD TUNE; tom COLOR; clap SIZE and TAIL;
 * cowbell TUNE and DETUNE; OH and CY DECAY), plus TUNE and DECAY wherever the panel lacked them.
 * The bank's six frequencies are from published circuit analysis, to be confirmed by Codex's report. */
/* Build 147: the resonator settings, each written once and only as many as the voice has. A voice held room for
 * four (80 bytes) and most have one or none. A voice now points at its own, with their number (nres). */
static const bb_circuit_res RES_1[] = {{49.0f, 1.7f, 50.0f, 495.0f, 1.0f}};
static const bb_circuit_res RES_2[] = {{176.0f, 1.0f, 0, 150.0f, 0.16f}, {324.0f, 1.0f, 0, 90.0f, 0.10f}};
static const bb_circuit_res RES_3[] = {{88.2f, 1.32f, 25.0f, 371.0f, 1.0f}};
static const bb_circuit_res RES_4[] = {{137.3f, 1.24f, 25.0f, 225.0f, 1.0f}};
static const bb_circuit_res RES_5[] = {{188.4f, 1.30f, 25.0f, 168.0f, 1.0f}};
static const bb_circuit_res RES_6[] = {{1659.0f, 1.0f, 0, 22.0f, 0.3f}, {444.0f, 1.0f, 0, 26.0f, 1.0f}};
static const bb_circuit_res RES_7[] = {{176.0f, 1.0f, 0, 150.0f, 0.10f}, {324.0f, 1.0f, 0, 90.0f, 0.06f}};
static const bb_circuit_res RES_8[] = {{65.0f, 1.0f, 0, 100.0f, 0.14f}, {120.0f, 1.0f, 0, 120.0f, 0.12f}};
static const bb_circuit_res RES_9[] = {{540.0f, 1.0f, 0, 400.0f, 0.2f}, {2400.0f, 1.0f, 0, 300.0f, 0.2f}, {4000.0f, 1.0f, 0, 220.0f, 0.2f}};
static const bb_circuit_res RES_10[] = {{2300.0f, 1.0f, 0, 30.0f, 0.15f}};
static const bb_circuit_res RES_11[] = {{52.0f, 4.0f, 28.0f, 240.0f, 1.0f}};
static const bb_circuit_res RES_12[] = {{185.0f, 1.5f, 12.0f, 70.0f, 0.5f}};
static const bb_circuit_res RES_13[] = {{196.0f, 1.0f, 0, 240.0f, 1.0f}, {220.0f, 1.0f, 0, 150.0f, 0.02f}, {540.0f, 1.0f, 0, 40.0f, 0.3f}};
static const bb_circuit_res RES_14[] = {{110.0f, 1.08f, 20.0f, 450.0f, 1.0f}, {118.0f, 1.0f, 0, 180.0f, 0.02f}, {175.0f, 1.0f, 0, 120.0f, 0.3f}};
static const bb_circuit_res RES_15[] = {{294.0f, 1.0f, 0, 1600.0f, 1.0f}, {296.0f, 1.0f, 0, 1400.0f, 0.02f}, {590.0f, 1.0f, 0, 500.0f, 0.25f}, {882.0f, 1.0f, 0, 300.0f, 0.1f}};
static const bb_circuit_res RES_16[] = {{412.0f, 1.0f, 0, 1100.0f, 1.0f}, {431.0f, 1.0f, 0, 900.0f, 0.05f}, {1117.0f, 1.0f, 0, 400.0f, 0.4f}, {2190.0f, 1.0f, 0, 220.0f, 0.25f}};
static const bb_circuit_res RES_17[] = {{82.0f, 1.25f, 30.0f, 300.0f, 1.0f}, {98.0f, 1.0f, 0, 140.0f, 0.02f}, {640.0f, 1.0f, 0, 50.0f, 0.15f}};
static const bb_circuit_res RES_18[] = {{180.0f, 1.06f, 15.0f, 260.0f, 1.0f}, {287.0f, 1.0f, 0, 150.0f, 0.6f}, {385.0f, 1.0f, 0, 110.0f, 0.4f}, {413.0f, 1.0f, 0, 120.0f, 0.3f}};
static const bb_circuit_res RES_19[] = {{92.0f, 1.04f, 25.0f, 480.0f, 1.0f}, {146.0f, 1.0f, 0, 300.0f, 0.7f}, {197.0f, 1.0f, 0, 220.0f, 0.5f}, {211.0f, 1.0f, 0, 240.0f, 0.4f}};
static const bb_circuit_res RES_20[] = {{620.0f, 1.0f, 0, 90.0f, 1.0f}, {1711.0f, 1.0f, 0, 40.0f, 0.5f}, {3348.0f, 1.0f, 0, 22.0f, 0.3f}, {5538.0f, 1.0f, 0, 14.0f, 0.2f}};
static const bb_circuit_res RES_21[] = {{440.0f, 1.0f, 0, 600.0f, 1.0f}, {1760.0f, 1.0f, 0, 180.0f, 0.4f}, {4400.0f, 1.0f, 0, 60.0f, 0.15f}};
static const bb_circuit_res RES_22[] = {{330.0f, 1.0f, 0, 1800.0f, 1.0f}, {894.0f, 1.0f, 0, 1200.0f, 0.6f}, {1700.0f, 1.0f, 0, 700.0f, 0.35f}, {2696.0f, 1.0f, 0, 450.0f, 0.2f}};
static const bb_circuit_res RES_23[] = {{300.0f, 1.03f, 10.0f, 500.0f, 1.0f}, {600.0f, 1.0f, 0, 300.0f, 0.5f}, {905.0f, 1.0f, 0, 200.0f, 0.35f}, {1210.0f, 1.0f, 0, 150.0f, 0.25f}};
static const bb_circuit_res RES_24[] = {{88.2f, 1.32f, 25.0f, 371.0f, 1.0f}, {410.0f, 1.0f, 0, 70.0f, 0.15f}};
static const bb_circuit_res RES_25[] = {{137.3f, 1.24f, 25.0f, 225.0f, 1.0f}, {410.0f, 1.0f, 0, 70.0f, 0.15f}};
static const bb_circuit_res RES_26[] = {{53.0f, 4.0f, 9.0f, 262.0f, 1.0f}};
static const bb_circuit_res RES_27[] = {{229.0f, 1.25f, 8.0f, 120.0f, 0.7f}, {306.0f, 1.25f, 8.0f, 80.0f, 0.4f}};
static const bb_circuit_res RES_28[] = {{119.0f, 1.25f, 20.0f, 285.0f, 1.0f}};
static const bb_circuit_res RES_29[] = {{131.0f, 1.25f, 20.0f, 272.0f, 1.0f}};
static const bb_circuit_res RES_30[] = {{168.0f, 1.15f, 20.0f, 265.0f, 1.0f}};
static const bb_circuit_res RES_31[] = {{212.0f, 1.0f, 0, 36.0f, 0.8f}, {505.0f, 1.0f, 0, 30.0f, 0.5f}};
static const bb_circuit_res RES_32[] = {{71.0f, 1.45f, 8.0f, 194.0f, 1.0f}};
static const bb_circuit_res RES_33[] = {{292.0f, 1.0f, 0, 51.0f, 0.8f}};
static const bb_circuit_res RES_34[] = {{139.0f, 1.0f, 0, 87.0f, 1.0f}};
static const bb_circuit_res RES_35[] = {{211.0f, 1.0f, 0, 43.0f, 1.0f}};
static const bb_circuit_res RES_36[] = {{2069.0f, 1.0f, 0, 19.0f, 1.0f}};
static const bb_circuit_res RES_37[] = {{52.0f, 5.0f, 14.0f, 380.0f, 1.0f}};
static const bb_circuit_res RES_38[] = {{196.0f, 1.25f, 5.0f, 150.0f, 0.7f}, {331.0f, 1.2f, 4.0f, 95.0f, 0.4f}};
static const bb_circuit_res RES_39[] = {{55.0f, 1.5f, 30.0f, 420.0f, 1.0f}};
static const bb_circuit_res RES_40[] = {{50.0f, 2.6f, 22.0f, 400.0f, 1.0f}, {137.0f, 1.0f, 0, 60.0f, 1.0f}};
static const bb_circuit_res RES_41[] = {{110.0f, 1.08f, 15.0f, 420.0f, 0.8f}, {175.2f, 1.05f, 12.0f, 260.0f, 0.45f}, {235.0f, 1.0f, 0, 180.0f, 0.3f}, {252.6f, 1.0f, 0, 140.0f, 0.2f}};
static const bb_circuit_res RES_42[] = {{440.0f, 1.0f, 0, 900.0f, 0.5f}, {1214.4f, 1.0f, 0, 600.0f, 0.35f}, {2376.0f, 1.0f, 0, 350.0f, 0.2f}, {3929.2f, 1.0f, 0, 200.0f, 0.1f}};
static const bb_circuit_res RES_43[] = {{90.0f, 12.0f, 35.0f, 170.0f, 1.0f}, {180.0f, 8.0f, 35.0f, 90.0f, 1.0f}};
static const bb_circuit_res RES_44[] = {{200.0f, 1.0f, 0, 80.0f, 0.12f}};
static const bb_circuit_res RES_45[] = {{3052,1,0,1440,.45f},{4285,1,0,950,.28f}};
static const bb_circuit_res RES_46[] = {{4737,1,0,129,.55f},{4716,1,0,98,.24f}};
static const bb_circuit_res RES_47[] = {{65.0f, 1.3f, 8.0f, 180.0f, 1.0f}};
static const bb_circuit_res RES_48[] = {{210.0f, 1.0f, 0, 110.0f, 0.5f}};
static const bb_circuit_res RES_49[] = {{200.0f, 1.1f, 10.0f, 200.0f, 1.0f}};
static const bb_circuit_res RES_50[] = {{400.0f, 1.05f, 6.0f, 110.0f, 1.0f}};
static const bb_circuit_res RES_51[] = {{600.0f, 1.05f, 5.0f, 80.0f, 1.0f}};
static const bb_circuit_res RES_52[] = {{2500.0f, 1.0f, 0, 40.0f, 1.0f}};
static const bb_circuit_res RES_53[] = {{60.0f, 3.5f, 40.0f, 300.0f, 1.0f}};
static const bb_circuit_res RES_54[] = {{180.0f, 1.8f, 35.0f, 180.0f, 0.7f}};
static const bb_circuit_res RES_55[] = {{120.0f, 2.2f, 60.0f, 350.0f, 1.0f}};
static const bb_circuit_res RES_56[] = {{38.0f, 1.0f, 0, 900.0f, 1.0f}};
static const bb_circuit_res RES_57[] = {{900.0f, 0.25f, 45.0f, 120.0f, 1.0f}};
static const bb_circuit_res RES_58[] = {{800.0f, 1.0f, 0, 500.0f, 0.8f}, {1127.0f, 1.0f, 0, 350.0f, 1.0f}};
static const bb_circuit_res RES_59[] = {{440.0f, 1.0f, 0, 70.0f, 1.0f}, {1320.0f, 1.0f, 0, 30.0f, 1.0f}};
static const bb_circuit_res RES_60[] = {{62.0f, 1.5f, 7.0f, 150.0f, 1.0f}, {172.0f, 1.0f, 0, 28.0f, 0.35f}};
static const bb_circuit_res RES_61[] = {{208.0f, 1.1f, 6.0f, 70.0f, 0.5f}};
static const bb_circuit_res RES_62[] = {{135.0f, 1.2f, 14.0f, 170.0f, 1.0f}};
static const bb_circuit_res RES_63[] = {{207.0f, 1.05f, 12.0f, 130.0f, 1.0f}};
static const bb_circuit_res RES_64[] = {{54.0f, 1.4f, 5.0f, 120.0f, 1.0f}};
static const bb_circuit_res RES_65[] = {{238.0f, 1.0f, 0, 60.0f, 0.45f}};
static const bb_circuit_res RES_66[] = {{130.0f, 4.0f, 160.0f, 520.0f, 0.7f}, {131.6f, 4.0f, 170.0f, 520.0f, 0.7f}};
static const bb_circuit_res RES_67[] = {{95.0f, 2.0f, 40.0f, 160.0f, 0.5f}};
static const bb_circuit_res RES_68[] = {{520.0f, 1.0f, 0, 420.0f, 0.9f}, {1385.0f, 1.0f, 0, 300.0f, 1.0f}};
static const bb_circuit_res RES_69[] = {{290.0f, 1.12f, 10.0f, 260.0f, 1.0f}, {436.0f, 1.0f, 0, 180.0f, 0.4f}, {812.0f, 1.0f, 0, 120.0f, 0.25f}};
static const bb_circuit_res RES_70[] = {{880.0f, 1.0f, 0, 260.0f, 1.0f}, {2390.0f, 1.0f, 0, 160.0f, 0.5f}};
static const bb_circuit_res RES_71[] = {{420.0f, 1.2f, 4.0f, 45.0f, 0.8f}};
static const bb_circuit_res RES_72[] = {{520.0f, 0.55f, 70.0f, 150.0f, 1.0f}, {1040.0f, 0.55f, 70.0f, 90.0f, 0.3f}};
static const bb_circuit_res RES_73[] = {{640.0f, 1.1f, 3.0f, 55.0f, 1.0f}, {1510.0f, 1.0f, 0, 30.0f, 0.3f}};
static const bb_circuit_res RES_74[] = {{72.0f, 1.25f, 20.0f, 520.0f, 1.0f}, {146.0f, 1.0f, 0, 120.0f, 0.2f}};
static const bb_circuit_res RES_75[] = {{44.0f, 3.0f, 120.0f, 700.0f, 1.0f}};
static const bb_circuit_res RES_76[] = {{31.0f, 1.0f, 0, 1400.0f, 0.6f}};
static const bb_circuit_res RES_77[] = {{460.0f, 1.0f, 0, 520.0f, 0.7f}, {1268.0f, 1.0f, 0, 300.0f, 0.6f}, {2486.0f, 1.0f, 0, 140.0f, 0.5f}, {4108.0f, 1.0f, 0, 60.0f, 0.4f}};
static const bb_circuit_res RES_78[] = {{212.0f, 1.0f, 0, 1300.0f, 0.8f}, {585.0f, 1.0f, 0, 900.0f, 0.6f}, {1146.0f, 1.0f, 0, 500.0f, 0.4f}, {1894.0f, 1.0f, 0, 250.0f, 0.25f}};
static const bb_circuit_res RES_79[] = {{3100.0f, 1.0f, 0, 180.0f, 0.3f}, {4760.0f, 1.0f, 0, 120.0f, 0.3f}};
static const bb_circuit_res RES_80[] = {{88.0f, 1.6f, 8.0f, 90.0f, 1.0f}};
static const bb_circuit_res RES_81[] = {{300.0f, 0.5f, 140.0f, 260.0f, 1.0f}, {450.0f, 0.5f, 140.0f, 260.0f, 1.0f}};
static const bb_circuit_res RES_82[] = {{3800.0f, 1.3f, 2.0f, 14.0f, 0.6f}};
static const bb_circuit_res RES_83[] = {{110.0f, 1.0f, 0, 90.0f, 1.0f}};
static const bb_circuit_res RES_84[] = {{440.0f, 1.0f, 0, 70.0f, 1.0f}};
static const bb_circuit_res RES_85[] = {{1700.0f, 1.0f, 0, 12.0f, 1.0f}};
static const bb_circuit_res RES_86[] = {{1900.0f, 1.0f, 0, 30.0f, 0.3f}};
static const bb_circuit_res RES_87[] = {{56.0f, 1.2f, 8.0f, 260.0f, 1.0f}};
static const bb_circuit_res RES_88[] = {{1650.0f, 1.0f, 0, 10.0f, 1.0f}};
static const bb_circuit_res RES_89[] = {{60.0f, 1.6f, 6.0f, 195.0f, 1.0f}};
static const bb_circuit_res RES_90[] = {{200.0f, 1.0f, 0, 70.0f, 0.4f}, {330.0f, 1.0f, 0, 45.0f, 0.25f}};
static const bb_circuit_res RES_91[] = {{1750.0f, 1.0f, 0, 10.0f, 1.0f}};
static const bb_circuit_res RES_92[] = {{90.0f, 6.0f, 120.0f, 350.0f, 1.0f}};
static const bb_circuit_res RES_93[] = {{700.0f, 0.15f, 150.0f, 300.0f, 1.0f}};
static const bb_circuit_res RES_94[] = {{1200.0f, 3.0f, 100.0f, 200.0f, 0.25f}};
static const bb_circuit_res RES_95[] = {{58.0f, 1.5f, 6.0f, 205.0f, 1.0f}};
static const bb_circuit_res RES_96[] = {{1700.0f, 1.0f, 0, 9.0f, 1.0f}, {470.0f, 1.0f, 0, 14.0f, 0.4f}};
static const bb_circuit_res RES_97[] = {{70.0f, 1.5f, 4.0f, 40.0f, 0.5f}};
static const bb_circuit_res RES_98[] = {{150.0f, 2.2f, 70.0f, 260.0f, 1.0f}};
static const bb_circuit_res RES_99[] = {{110.0f, 7.0f, 160.0f, 420.0f, 1.0f}};
static const bb_circuit_res RES_100[] = {{150.0f, 1.6f, 40.0f, 260.0f, 1.0f}};
static const bb_circuit_res RES_101[] = {{240.0f, 2.0f, 30.0f, 90.0f, 0.3f}};
static const bb_circuit_res RES_102[] = {{250.0f, 1.0f, 0, 30.0f, 1.0f}};
static const bb_circuit_res RES_103[] = {{1000.0f, 1.0f, 0, 20.0f, 1.0f}};
static const bb_circuit_res RES_104[] = {{5200.0f, 1.0f, 0, 60.0f, 0.25f}};
static const bb_circuit_res RES_105[] = {{4300.0f, 1.0f, 0, 160.0f, 0.25f}};
static const bb_circuit_res RES_106[] = {{3600.0f, 1.0f, 0, 180.0f, 0.2f}};
static const bb_circuit_res RES_107[] = {{52.0f, 5.0f, 18.0f, 260.0f, 1.0f}};
static const bb_circuit_res RES_108[] = {{72.0f, 2.5f, 30.0f, 180.0f, 1.0f}};
static const bb_circuit_res RES_109[] = {{190.0f, 1.8f, 12.0f, 90.0f, 0.8f}};
static const bb_circuit_res RES_110[] = {{1200.0f, 0.5f, 20.0f, 45.0f, 1.0f}};
static const bb_circuit_res RES_111[] = {{5200.0f, 1.0f, 0, 26.0f, 0.5f}, {7340.0f, 1.0f, 0, 20.0f, 1.0f}};
static const bb_circuit_res RES_112[] = {{5200.0f, 1.0f, 0, 300.0f, 0.5f}, {7340.0f, 1.0f, 0, 240.0f, 1.0f}};
static const bb_circuit_res RES_113[] = {{120.0f, 2.2f, 60.0f, 280.0f, 1.0f}};
static const bb_circuit_res RES_114[] = {{220.0f, 1.0f, 0, 420.0f, 1.0f}, {18.0f, 1.0f, 0, 500.0f, 1.0f}};
static const bb_circuit_res RES_115[] = {{3100.0f, 1.0f, 0, 500.0f, 0.3f}, {4370.0f, 1.0f, 0, 400.0f, 1.0f}};
static const bb_circuit_res RES_116[] = {{880.0f, 1.0f, 0, 520.0f, 0.8f}, {1245.0f, 1.0f, 0, 300.0f, 1.0f}};
static const bb_circuit_res RES_117[] = {{60.0f, 1.0f, 0, 240.0f, 1.0f}, {120.0f, 1.0f, 0, 160.0f, 0.3f}};
static const bb_circuit_res RES_118[] = {{210.0f, 1.0f, 0, 60.0f, 0.3f}};
static const bb_circuit_res RES_119[] = {{2100.0f, 1.0f, 0, 14.0f, 0.5f}};
static const bb_circuit_res RES_120[] = {{2600.0f, 1.7f, 220.0f, 300.0f, 0.25f}};
static const bb_circuit_res RES_121[] = {{150.0f, 1.0f, 0, 190.0f, 1.0f}};
static const bb_circuit_res RES_122[] = {{1000.0f, 1.0f, 0, 320.0f, 1.0f}};
static const bb_circuit_res RES_123[] = {{660.0f, 1.0f, 0, 700.0f, 0.7f}, {825.0f, 1.0f, 0, 600.0f, 0.6f}, {1830.0f, 1.0f, 0, 200.0f, 0.2f}};
static const bb_circuit_res RES_124[] = {{42.0f, 1.9f, 30.0f, 420.0f, 1.0f}, {84.0f, 1.0f, 0, 180.0f, 0.25f}};
static const bb_circuit_res RES_125[] = {{180.0f, 1.0f, 0, 110.0f, 0.6f}, {300.0f, 1.0f, 0, 70.0f, 0.3f}};
static const bb_circuit_res RES_126[] = {{1500.0f, 1.0f, 0, 18.0f, 0.5f}, {3300.0f, 1.0f, 0, 9.0f, 0.3f}};
static const bb_circuit_res RES_127[] = {{5200.0f, 0.45f, 200.0f, 420.0f, 0.6f}, {7350.0f, 0.45f, 260.0f, 360.0f, 0.4f}};
static const bb_circuit_res RES_128[] = {{160.0f, 0.55f, 120.0f, 260.0f, 1.0f}, {320.0f, 0.55f, 120.0f, 120.0f, 0.2f}};
static const bb_circuit_res RES_129[] = {{600.0f, 1.0f, 0, 90.0f, 0.8f}, {630.0f, 1.0f, 0, 90.0f, 0.8f}};
static const bb_circuit_res RES_130[] = {{480.0f, 1.0f, 0, 900.0f, 0.8f}, {487.0f, 1.0f, 0, 900.0f, 0.8f}, {960.0f, 1.0f, 0, 400.0f, 0.2f}};
static const bb_circuit_res RES_131[] = {{60.0f, 1.0f, 0, 700.0f, 0.5f}};
static const bb_circuit_res RES_132[] = {{2880.0f, 1.0f, 0, 300.0f, 0.2f}};
static const bb_circuit_res RES_133[] = {{58.0f, 1.5f, 22.0f, 300.0f, 1.0f}, {92.0f, 1.2f, 22.0f, 140.0f, 0.4f}, {133.0f, 1.0f, 0, 90.0f, 0.2f}};
static const bb_circuit_res RES_134[] = {{240.0f, 0.55f, 45.0f, 140.0f, 0.9f}, {410.0f, 0.6f, 30.0f, 90.0f, 0.5f}};
static const bb_circuit_res RES_135[] = {{880.0f, 1.0f, 0, 60.0f, 0.8f}, {2420.0f, 1.0f, 0, 20.0f, 0.3f}};
static const bb_circuit_res RES_136[] = {{220.0f, 1.0f, 0, 420.0f, 1.0f}, {1375.0f, 1.0f, 0, 40.0f, 0.15f}};
static const bb_circuit_res RES_137[] = {{330.0f, 0.7f, 60.0f, 110.0f, 1.0f}};
static const bb_circuit_res RES_138[] = {{440.0f, 1.0f, 0, 520.0f, 0.7f}, {550.0f, 1.0f, 0, 480.0f, 0.6f}, {660.0f, 1.0f, 0, 440.0f, 0.6f}, {880.0f, 1.0f, 0, 300.0f, 0.3f}};
static const bb_circuit_res RES_139[] = {{1000.0f, 1.0f, 0, 500.0f, 0.15f}};
static const bb_circuit_res RES_140[] = {{1760.0f, 1.0f, 0, 500.0f, 0.6f}, {2217.0f, 1.0f, 0, 420.0f, 0.5f}, {4250.0f, 1.0f, 0, 160.0f, 0.2f}};

/* Build 146: the knob panels, each written once. 185 written panels were 43 different ones, and each voice
 * carried its own copy (128 bytes). A voice now points at its panel; a voice with none has no knobs. */
static const bb_circuit_panel_knob PANEL_1[BB_CIRCUIT_KNOBS] = {KNOB_LEVEL, {BB_K_TONE, 0.25f, 4.0f, "TONE"}, {BB_K_DECAY, 0.57f, 2.61f, "DECAY"}, KNOB_OFF, X_TUNE, X_SWEEP, X_ATTACK};
static const bb_circuit_panel_knob PANEL_2[BB_CIRCUIT_KNOBS] = {KNOB_LEVEL, {BB_K_TONE, 0.4f, 2.5f, "TONE"}, {BB_K_SNAPPY, 0.05f, 2.2f, "SNAPPY"}, KNOB_OFF, X_TUNE, X_DECAY, X_DETUNE};
static const bb_circuit_panel_knob PANEL_3[BB_CIRCUIT_KNOBS] = {KNOB_LEVEL, {BB_K_TUNE, 0.8f, 1.25f, "TUNING"}, KNOB_OFF, KNOB_OFF, X_DECAY, X_COLOR, X_SWEEP};
static const bb_circuit_panel_knob PANEL_4[BB_CIRCUIT_KNOBS] = {KNOB_LEVEL, KNOB_OFF, KNOB_OFF, KNOB_OFF, X_TUNE, X_DECAY, X_ATTACK};
static const bb_circuit_panel_knob PANEL_5[BB_CIRCUIT_KNOBS] = {KNOB_LEVEL, KNOB_OFF, KNOB_OFF, KNOB_OFF, {BB_K_SIZE, 0.4f, 2.5f, "SIZE"}, {BB_K_TAIL, 0.05f, 2.0f, "TAIL"}, X_DECAY, X_TONE};
static const bb_circuit_panel_knob PANEL_6[BB_CIRCUIT_KNOBS] = {KNOB_LEVEL, KNOB_OFF, KNOB_OFF, KNOB_OFF, X_TUNE, X_DETUNE, X_DECAY};
static const bb_circuit_panel_knob PANEL_7[BB_CIRCUIT_KNOBS] = {KNOB_LEVEL, {BB_K_TONE, 0.5f, 1.4f, "TONE"}, {BB_K_DECAY, 0.4f, 2.5f, "DECAY"}, KNOB_OFF, X_TUNE, X_DETUNE};
static const bb_circuit_panel_knob PANEL_8[BB_CIRCUIT_KNOBS] = {KNOB_LEVEL, {BB_K_DECAY, 0.3f, 1.6f, "DECAY"}, KNOB_OFF, KNOB_OFF, X_TUNE, {BB_K_TONE, 0.5f, 1.4f, "TONE"}, X_DETUNE};
static const bb_circuit_panel_knob PANEL_9[BB_CIRCUIT_KNOBS] = {KNOB_LEVEL, KNOB_OFF, KNOB_OFF, KNOB_OFF, X_TUNE, X_DECAY, {BB_K_TONE, 0.5f, 1.4f, "TONE"}, X_DETUNE};
static const bb_circuit_panel_knob PANEL_10[BB_CIRCUIT_KNOBS] = {KNOB_LEVEL, KNOB_OFF, {BB_K_SIZE, 0.4f, 2.5f, "SIZE"}, {BB_K_TONE, 0.5f, 1.5f, "TONE"}, X_TUNE, X_DECAY, {BB_K_TAIL, 0.05f, 2.0f, "TAIL"}};
static const bb_circuit_panel_knob PANEL_11[BB_CIRCUIT_KNOBS] = {KNOB_LEVEL, {BB_K_TUNE, 0.7f, 1.5f, "TUNE"}, {BB_K_ATTACK, 0.05f, 3.0f, "ATTACK"}, {BB_K_DECAY, 0.3f, 2.5f, "DECAY"}, X_SWEEP, X_TONE};
static const bb_circuit_panel_knob PANEL_12[BB_CIRCUIT_KNOBS] = {KNOB_LEVEL, {BB_K_TUNE, 0.75f, 1.4f, "TUNE"}, {BB_K_TONE, 0.4f, 2.0f, "TONE"}, {BB_K_SNAPPY, 0.05f, 2.0f, "SNAPPY"}, X_DECAY, X_DETUNE, X_SWEEP};
static const bb_circuit_panel_knob PANEL_13[BB_CIRCUIT_KNOBS] = {KNOB_LEVEL, {BB_K_TUNE, 0.5f, 1.4f, "TUNE"}, {BB_K_DECAY, 0.3f, 2.2f, "DECAY"}, KNOB_OFF, X_COLOR, X_SWEEP};
static const bb_circuit_panel_knob PANEL_14[BB_CIRCUIT_KNOBS] = {KNOB_LEVEL, KNOB_OFF, KNOB_OFF, KNOB_OFF, {BB_K_SIZE, 0.4f, 2.5f, "SIZE"}, {BB_K_TAIL, 0.05f, 2.0f, "TAIL"}, X_DECAY};
static const bb_circuit_panel_knob PANEL_15[BB_CIRCUIT_KNOBS] = {KNOB_LEVEL, KNOB_OFF, KNOB_OFF, KNOB_OFF, X_TUNE, X_DECAY, X_SWEEP, X_TONE};
static const bb_circuit_panel_knob PANEL_16[BB_CIRCUIT_KNOBS] = {KNOB_LEVEL, KNOB_OFF, KNOB_OFF, KNOB_OFF, X_TUNE, X_DECAY, {BB_K_SNAPPY, 0.05f, 3.0f, "SNAPPY"}};
static const bb_circuit_panel_knob PANEL_17[BB_CIRCUIT_KNOBS] = {KNOB_LEVEL, KNOB_OFF, KNOB_OFF, KNOB_OFF, X_TUNE, X_DECAY};
static const bb_circuit_panel_knob PANEL_18[BB_CIRCUIT_KNOBS] = {KNOB_LEVEL, KNOB_OFF, KNOB_OFF, KNOB_OFF, X_TONE, X_DECAY};
static const bb_circuit_panel_knob PANEL_19[BB_CIRCUIT_KNOBS] = {KNOB_LEVEL, X_TUNE, X_DECAY, X_SWEEP, X_ATTACK, X_TONE};
static const bb_circuit_panel_knob PANEL_20[BB_CIRCUIT_KNOBS] = {KNOB_LEVEL, X_TUNE, X_DECAY, {BB_K_SNAPPY, 0.05f, 2.0f, "SNAPPY"}, X_SWEEP, X_TONE};
static const bb_circuit_panel_knob PANEL_21[BB_CIRCUIT_KNOBS] = {KNOB_LEVEL, X_TUNE, X_DECAY, X_TONE, X_SWEEP};
static const bb_circuit_panel_knob PANEL_22[BB_CIRCUIT_KNOBS] = {KNOB_LEVEL, X_TUNE, X_DECAY, {BB_K_FM, 0.0f, 3.0f, "KNOCK"}, X_SWEEP};
static const bb_circuit_panel_knob PANEL_23[BB_CIRCUIT_KNOBS] = {KNOB_LEVEL, X_TUNE, X_DECAY, X_DETUNE, X_SWEEP};
static const bb_circuit_panel_knob PANEL_24[BB_CIRCUIT_KNOBS] = {KNOB_LEVEL, X_TUNE, X_DECAY, X_DETUNE};
static const bb_circuit_panel_knob PANEL_25[BB_CIRCUIT_KNOBS] = {KNOB_LEVEL, {BB_K_SIZE, 0.4f, 2.5f, "SIZE"}, {BB_K_TAIL, 0.05f, 2.0f, "TAIL"}, X_DECAY, X_TONE};
static const bb_circuit_panel_knob PANEL_26[BB_CIRCUIT_KNOBS] = {KNOB_LEVEL, X_TUNE, X_DECAY, X_SWEEP, {BB_K_FM, 0.0f, 3.0f, "BITE"}};
static const bb_circuit_panel_knob PANEL_27[BB_CIRCUIT_KNOBS] = {KNOB_LEVEL, X_TUNE, X_DECAY, X_TONE};
static const bb_circuit_panel_knob PANEL_28[BB_CIRCUIT_KNOBS] = {KNOB_LEVEL, X_TUNE, X_DECAY, {BB_K_TONE, 0.5f, 1.4f, "TONE"}, X_DETUNE};
static const bb_circuit_panel_knob PANEL_29[BB_CIRCUIT_KNOBS] = {KNOB_LEVEL, X_TUNE, X_DECAY, {BB_K_SNAPPY, 0.05f, 2.2f, "SNAPPY"}};
static const bb_circuit_panel_knob PANEL_30[BB_CIRCUIT_KNOBS] = {KNOB_LEVEL, X_TUNE, X_DECAY, X_SWEEP};
static const bb_circuit_panel_knob PANEL_31[BB_CIRCUIT_KNOBS] = {KNOB_LEVEL, X_TUNE, X_DECAY, X_ATTACK};
static const bb_circuit_panel_knob PANEL_32[BB_CIRCUIT_KNOBS] = {KNOB_LEVEL, X_TUNE, X_DECAY, X_SWEEP, X_ATTACK};
static const bb_circuit_panel_knob PANEL_33[BB_CIRCUIT_KNOBS] = {KNOB_LEVEL, X_TUNE, X_DECAY, X_SWEEP, {BB_K_SNAPPY, 0.05f, 2.2f, "SNAPPY"}};
static const bb_circuit_panel_knob PANEL_34[BB_CIRCUIT_KNOBS] = {KNOB_LEVEL, X_TUNE, X_DECAY, {BB_K_FM, 0.0f, 3.0f, "BITE"}, X_DETUNE};
static const bb_circuit_panel_knob PANEL_35[BB_CIRCUIT_KNOBS] = {KNOB_LEVEL, X_TUNE, X_DECAY, X_TONE, X_ATTACK};
static const bb_circuit_panel_knob PANEL_36[BB_CIRCUIT_KNOBS] = {KNOB_LEVEL, X_TUNE, X_DECAY, {BB_K_FM, 0.0f, 3.0f, "BITE"}};
static const bb_circuit_panel_knob PANEL_37[BB_CIRCUIT_KNOBS] = {KNOB_LEVEL, X_TUNE, X_DECAY, {BB_K_SIZE, 0.4f, 2.5f, "SIZE"}, {BB_K_TAIL, 0.2f, 2.0f, "TAIL"}};
static const bb_circuit_panel_knob PANEL_38[BB_CIRCUIT_KNOBS] = {KNOB_LEVEL, X_TUNE, X_DECAY, {BB_K_SNAPPY, 0.05f, 2.2f, "SNAPPY"}, X_SWEEP};
static const bb_circuit_panel_knob PANEL_39[BB_CIRCUIT_KNOBS] = {KNOB_LEVEL, X_TUNE, X_DECAY, {BB_K_SIZE, 0.4f, 2.5f, "SIZE"}, X_TONE};
static const bb_circuit_panel_knob PANEL_40[BB_CIRCUIT_KNOBS] = {KNOB_LEVEL, X_TUNE, X_DECAY, X_DETUNE, X_ATTACK};
static const bb_circuit_panel_knob PANEL_41[BB_CIRCUIT_KNOBS] = {KNOB_LEVEL, X_TUNE, X_DECAY, {BB_K_SIZE, 0.4f, 2.5f, "SIZE"}};
static const bb_circuit_panel_knob PANEL_42[BB_CIRCUIT_KNOBS] = {KNOB_LEVEL, X_TUNE, X_DECAY, {BB_K_FM, 0.0f, 3.0f, "BITE"}, X_SWEEP};
static const bb_circuit_panel_knob PANEL_43[BB_CIRCUIT_KNOBS] = {KNOB_LEVEL, X_TUNE, X_DECAY, {BB_K_FM, 0.0f, 3.0f, "WOBBLE"}};

const bb_circuit_machine bb_machine_808 = {
    .voices = 11,
    .name = "TR-808",
    .metal_hz = {205.3f, 304.4f, 369.6f, 522.7f, 540.0f, 800.0f},
    .voice = {
        {.name = "BASS", .res = RES_1, .nres = 1, .bend = 0.28f, .click = 0.25f, .tone_hz = 2500.0f, .gain = 0.9f,
         .knob = PANEL_1},
        {.name = "SNARE DRUM", .res = RES_2, .nres = 2,
         .noise_filter = BB_NOISE_BAND, .noise_hz = 4200.0f, .noise_ring_ms = 205.0f, .noise_level = 0.6f, .tone_hz = 7500.0f, .gain = 1.0f,
         .knob = PANEL_2},
        {.name = "LOW TOM", .res = RES_3, .nres = 1, .noise_filter = BB_NOISE_BAND, .noise_hz = 300.0f,
         .noise_ring_ms = 120.0f, .noise_level = 0.12f, .bend = 0.5f, .gain = 0.7f,
         .knob = PANEL_3},
        {.name = "MID TOM", .res = RES_4, .nres = 1, .noise_filter = BB_NOISE_BAND, .noise_hz = 420.0f,
         .noise_ring_ms = 90.0f, .noise_level = 0.6f, .bend = 0.6f, .gain = 0.7f,
         .knob = PANEL_3},
        {.name = "HI TOM", .res = RES_5, .nres = 1, .noise_filter = BB_NOISE_BAND, .noise_hz = 600.0f,
         .noise_ring_ms = 70.0f, .noise_level = 0.10f, .bend = 0.06f, .gain = 0.7f,
         .knob = PANEL_3},
        {.name = "RIM SHOT", .res = RES_6, .nres = 2, .noise_filter = BB_NOISE_BAND, .noise_hz = 1300.0f,
         .noise_ring_ms = 20.0f, .noise_level = 2.2f, .bend = 0.3f, .click = 1.0f, .gain = 0.4f,
         .knob = PANEL_4},
        {.name = "CLAP", .noise_filter = BB_NOISE_BAND, .bursts = 3, .noise_hz = 1030.0f, .noise_ring_ms = 300.0f,
         .noise_level = 1.0f, .burst_ms = 11.0f, .tone_hz = 4500.0f, .gain = 0.7f,
         .knob = PANEL_5},
        {.name = "COWBELL", .metal = 0x30, .metal_band_hz = 820.0f, .metal_high_hz = 500.0f, .metal_ring_ms = 450.0f, .metal_level = 0.5f,
         .gain = 0.5f, .knob = PANEL_6},
        {.name = "CYMBAL", .metal = 0x3F, .metal_band_hz = 7000.0f, .metal_high_hz = 3000.0f, .metal_ring_ms = 748.0f, .metal_level = 0.35f,
         .gain = 0.5f, .knob = PANEL_7},
        {.name = "OPEN HIHAT", .metal = 0x3F, .metal_band_hz = 7600.0f, .metal_high_hz = 7000.0f, .metal_ring_ms = 699.0f, .metal_level = 0.35f,
         .gain = 0.5f, .choke = 1, .knob = PANEL_8},
        {.name = "CLSD HIHAT", .metal = 0x3F, .metal_band_hz = 9500.0f, .metal_high_hz = 8000.0f, .metal_ring_ms = 86.0f, .metal_level = 0.35f,
         .gain = 0.5f, .choke = 1, .knob = PANEL_9},
    },
};

/* Build 66: alternate 808 paths for a controlled A/B. The two pitched snare-body resonators keep their own
 * settled modes while filtered wire leaves through a separate output filter. The clap separates its three
 * short bursts from a quieter, longer band of room-like noise. Original 808 entries remain unchanged. */
const bb_circuit_patch bb_patch_808_snare_wire = {
    .name = "SNARE WIRE",
    .res = RES_7, .nres = 2,
    .noise_filter = BB_NOISE_BAND, .noise_hz = 4200.0f, .noise_ring_ms = 205.0f, .noise_level = 0.6f,
    .tone_hz = 7500.0f, .noise_tone_hz = 10000.0f, .wash_hz = 1900.0f, .wash_ring_ms = 160.0f, .wash_level = 0.2f, .gain = 1.0f,
    .knob = PANEL_2
};

const bb_circuit_patch bb_patch_808_clap_room = {
    .name = "CLAP ROOM",
    .res = RES_8, .nres = 2,
    .noise_filter = BB_NOISE_BAND, .bursts = 3, .noise_hz = 1030.0f, .noise_ring_ms = 300.0f,
    .noise_level = 1.0f, .burst_ms = 11.0f,
    .noise_tone_hz = 4500.0f, .tone_hz = 4500.0f, .wash_hz = 180.0f, .wash_ring_ms = 200.0f, .wash_level = 0.18f,
    .gain = 0.7f,
    .knob = PANEL_10
};

/* Build 70 (D8, the follow-through of D3): four more 808 alternatives, set against the same untouched recordings
 * (reference/808/BANDS-alex-ball-patreon.json) by octave-band miss, for listening beside the originals; no factory kit
 * uses them and every original entry is unchanged. Mean band miss (bands within 30 dB of the strongest; in brackets,
 * within 40 dB), original -> alternative, measured by tools/measure_circuit.py:
 *   SOFT RIM  2.9 (4.1) -> 1.0 (1.7)  the noise lower (900 Hz, louder) and the whole voice low-passed at 5 kHz
 *   CB RING   3.4 (6.6) -> 1.1 (5.6)  only the 800 Hz square through the band-pass; the 540 Hz note and the squares'
 *                                     upper partials (2.4 and 4 kHz) as struck resonators beside it, so 540 can sit
 *                                     as far under 800 as the recording has it (the band-pass could not do both)
 *   LO SKIN   0.2 (6.2) -> 0.2 (0.2)  the noise beside the skin sixteen times louder (past COLOR's 8x), at 450 Hz,
 *                                     low-passed at 1.2 kHz: the octaves above the note that the original lacked
 *   MID SKIN  4.4 (7.2) -> 0.4 (3.2)  the same at 380 Hz, five times louder, low-passed at 2 kHz
 * Ring times and pitches stay within the measurement's tolerances (see the tool's output). Not listened to. */
const bb_circuit_patch bb_patch_808_rim_soft = {
    .name = "SOFT RIM", .res = RES_6, .nres = 2, .noise_filter = BB_NOISE_BAND,
    .noise_hz = 900.0f, .noise_ring_ms = 20.0f, .noise_level = 3.5f, .bend = 0.3f, .click = 1.0f, .tone_hz = 5000.0f, .gain = 0.4f,
    .knob = PANEL_4
};
const bb_circuit_patch bb_patch_808_cowbell_ring = {
    .name = "CB RING", .res = RES_9, .nres = 3,
    .metal = 0x20, .metal_band_hz = 820.0f, .metal_high_hz = 500.0f, .metal_ring_ms = 450.0f, .metal_level = 0.5f, .gain = 0.5f,
    .knob = PANEL_6
};
/* Build 100: things shaken (Perry Cook's PhISEM models, as STK's Shakers and Percolator 1.0 use them: the numbers of
 * beads, how long the shaking lasts, how fast a collision dies and where the shell resonates are his; the code is
 * ours). EMPHASIS moves the beads (SIZE), DECAY the shaking, TONE and TUNE the resonance. */
/* Build 115: CABASA and SEKERE cut each other (choke 11), as a closed and an open hat do: SHAKEN plays them so */
static const bb_circuit_panel_knob SHAKE_KNOBS[BB_CIRCUIT_KNOBS] = {KNOB_LEVEL, X_TUNE, X_DECAY, X_TONE};
const bb_circuit_patch bb_patch_shake[6] = {
    /* a gourd of seeds: 25 beads, a 3.2 kHz shell, each collision gone in a few ms */
    {.name = "MARACA", .noise_filter = BB_NOISE_BAND, .noise_hz = 3200.0f, .noise_ring_ms = 4.0f, .noise_level = 1.6f,
     .shake = 25.0f, .shake_ms = 70.0f, .gain = 0.5f, .knob = SHAKE_KNOBS},
    /* beads strung round a cylinder: many, small and quick, a wide bright band */
    {.name = "CABASA", .noise_filter = BB_NOISE_HIGH, .noise_hz = 3000.0f, .noise_ring_ms = 2.5f, .noise_level = 0.12f,
     .shake = 400.0f, .shake_ms = 80.0f, .gain = 0.45f, .choke = 11, .knob = SHAKE_KNOBS},
    /* a net of seeds over a big gourd: fewer, heavier, higher */
    {.name = "SEKERE", .noise_filter = BB_NOISE_BAND, .noise_hz = 5500.0f, .noise_ring_ms = 6.0f, .noise_level = 0.6f,
     .shake = 64.0f, .shake_ms = 100.0f, .gain = 0.45f, .choke = 11, .knob = SHAKE_KNOBS},
    /* jingles in a frame: each collision rings a while, at the jingles' 5.6 kHz and their 8.1 kHz shimmer; the skin's thud */
    {.name = "TAMBOURINE", .res = RES_10, .nres = 1, .noise_filter = BB_NOISE_BAND, .noise_hz = 5600.0f,
     .noise_ring_ms = 30.0f, .noise_level = 0.25f, .wash_hz = 8100.0f, .wash_ring_ms = 120.0f, .wash_level = 0.06f,
     .shake = 32.0f, .shake_ms = 90.0f, .gain = 0.45f, .knob = SHAKE_KNOBS},
    /* bells on a strap: longer rings, higher, the shaking lasting */
    {.name = "SLEIGH", .noise_filter = BB_NOISE_BAND, .noise_hz = 6500.0f, .noise_ring_ms = 60.0f, .noise_level = 0.1f,
     .wash_hz = 9800.0f, .wash_ring_ms = 200.0f, .wash_level = 0.03f, .shake = 32.0f, .shake_ms = 160.0f, .gain = 0.45f, .knob = SHAKE_KNOBS},
    /* hollow sticks knocking together: a few knocks, each a wooden 2.8 kHz tock */
    {.name = "BAMBOO", .noise_filter = BB_NOISE_BAND, .noise_hz = 2800.0f, .noise_ring_ms = 14.0f, .noise_level = 1.4f,
     .shake = 3.0f, .shake_ms = 260.0f, .gain = 0.55f, .knob = SHAKE_KNOBS},
};
/* Build 115: shift-register noise (see lfsr in bb_circuit.h). The clocks are the kind those chips ran their noise at;
 * nothing here is copied from one or measured from one. TUNE moves the clock, DECAY the length, TONE the filter.
 * KICK is not noise: a sine falling two octaves, as a chip's triangle channel was made to do for a drum. */
static const bb_circuit_panel_knob CHIP_KNOBS[BB_CIRCUIT_KNOBS] = {KNOB_LEVEL, X_TUNE, X_DECAY, X_TONE};
const bb_circuit_patch bb_patch_chip[6] = {
    {.name = "CHIP KICK", .res = RES_11, .nres = 1, .gain = 0.7f, .knob = CHIP_KNOBS},
    {.name = "CHIP SNARE", .res = RES_12, .nres = 1, .noise_filter = BB_NOISE_HIGH, .noise_hz = 300.0f, .noise_ring_ms = 150.0f, .noise_level = 0.8f,
     .grain_hz = 3400.0f, .lfsr = 1, .gain = 0.5f, .knob = CHIP_KNOBS},
    {.name = "CHIP HAT", .noise_filter = BB_NOISE_HIGH, .noise_hz = 5000.0f, .noise_ring_ms = 40.0f, .noise_level = 0.9f, .grain_hz = 15000.0f, .lfsr = 1, .gain = 0.4f, .choke = 12, .knob = CHIP_KNOBS},
    {.name = "CHIP OPEN", .noise_filter = BB_NOISE_HIGH, .noise_hz = 5000.0f, .noise_ring_ms = 320.0f, .noise_level = 0.9f, .grain_hz = 15000.0f, .lfsr = 1, .gain = 0.4f, .choke = 12, .knob = CHIP_KNOBS},
    {.name = "CHIP CRASH", .noise_filter = BB_NOISE_HIGH, .noise_hz = 1500.0f, .noise_ring_ms = 900.0f, .noise_level = 0.8f, .grain_hz = 7800.0f, .lfsr = 1, .gain = 0.4f, .knob = CHIP_KNOBS},
    {.name = "CHIP TIN", .noise_filter = BB_NOISE_HIGH, .noise_hz = 400.0f, .noise_ring_ms = 260.0f, .noise_level = 0.8f, .grain_hz = 20500.0f, .lfsr = 2, .gain = 0.4f, .knob = CHIP_KNOBS},
};
/* Build 115: plucked strings (see wire_* in bb_circuit.h). Pitches and rings chosen, not measured from an instrument.
 * SNARL is a string with wires lying on it: the noise is heard as well. Not listened to (Claude cannot hear). */
static const bb_circuit_panel_knob WIRE_KNOBS[BB_CIRCUIT_KNOBS] = {KNOB_LEVEL, X_TUNE, X_DECAY, {BB_K_TONE, 0.25f, 4.0f, "TONE"}};
const bb_circuit_patch bb_patch_wire[5] = {
    {.name = "THRUM", .wire_hz = 65.0f, .wire_ring_ms = 600.0f, .wire_damp = 0.9f, .gain = 1.6f, .knob = WIRE_KNOBS},
    {.name = "SNARL", .wire_hz = 196.0f, .wire_ring_ms = 220.0f, .wire_damp = 0.3f, .noise_filter = BB_NOISE_HIGH, .noise_hz = 2500.0f, .noise_ring_ms = 140.0f, .noise_level = 0.35f, .gain = 0.6f, .knob = WIRE_KNOBS},
    {.name = "PLUCK", .wire_hz = 262.0f, .wire_ring_ms = 500.0f, .wire_damp = 0.6f, .gain = 0.7f, .knob = WIRE_KNOBS},
    {.name = "TWANG", .wire_hz = 110.0f, .wire_ring_ms = 1100.0f, .wire_damp = 0.35f, .gain = 0.7f, .knob = WIRE_KNOBS},
    {.name = "HARP", .wire_hz = 523.0f, .wire_ring_ms = 1500.0f, .wire_damp = 0.25f, .gain = 0.7f, .knob = WIRE_KNOBS},
};
/* Build 138: two bodies joined (see couple in bb_circuit.h). The first is struck and heard; the second is hardly
 * struck and not heard itself (heard together, the two cancel the upper of their pitches): what it does is take the
 * first one's swing and give it back. SLIT is a slit drum's two tongues; HEADS a drum's two skins with the
 * air between them; TANK two steel tongues tuned almost alike, so they beat slowly; PLATE a sheet with a neighbour
 * mode; UDU a clay pot's air against its shell. Pitches and rings chosen, not measured from an instrument. TUNE moves
 * both, DECAY their ring, SPREAD the join (left: apart, one pitch). Claude cannot hear; Joe listened on 17 December 2026: "They sound nice." */
static const bb_circuit_panel_knob TWIN_KNOBS[BB_CIRCUIT_KNOBS] = {KNOB_LEVEL, X_TUNE, X_DECAY, {BB_K_FM, 0.0f, 2.0f, "SPREAD"}};
const bb_circuit_patch bb_patch_twin[5] = {
    {.name = "SLIT", .res = RES_13, .nres = 3,
     .pulse_ms = 0.6f, .quiet = 2, .couple = 0.11f, .gain = 0.6f, .knob = TWIN_KNOBS},
    {.name = "HEADS", .res = RES_14, .nres = 3,
     .pulse_ms = 1.0f, .noise_filter = BB_NOISE_BAND, .noise_hz = 500.0f, .noise_ring_ms = 8.0f, .noise_level = 0.1f, .quiet = 2, .couple = 0.11f, .gain = 0.6f, .knob = TWIN_KNOBS},
    {.name = "TANK", .res = RES_15, .nres = 4,
     .pulse_ms = 0.8f, .quiet = 2, .couple = 0.008f, .gain = 0.5f, .knob = TWIN_KNOBS},
    {.name = "PLATE", .res = RES_16, .nres = 4,
     .pulse_ms = 0.2f, .bend = 0.2f, .quiet = 2, .couple = 0.05f, .gain = 0.45f, .knob = TWIN_KNOBS},
    {.name = "UDU", .res = RES_17, .nres = 3,
     .pulse_ms = 2.0f, .quiet = 2, .couple = 0.2f, .gain = 0.7f, .knob = TWIN_KNOBS},
};
/* Build 107: exciter into body (Joe's Elixir 1.7.1 audit, 4 December: "a bounded exciter/body drum voice"). A short
 * burst of band-passed noise (the mallet or the hand: its band is how hard, its ring how long it touches) is fed into
 * four resonators tuned to a body's modes, and a little of it is heard. The mode ratios are the textbook ones: an ideal
 * circular membrane 1, 1.59, 2.14, 2.30 (Bessel zeros); a free bar 1, 2.76, 5.40, 8.93; a bar cut for tuning 1, 4, 10;
 * a bowl near 1, 2.71, 5.15, 8.17; a tabla's loaded head nearly harmonic. Pitches and rings chosen, not measured from
 * an instrument. TUNE moves the body, DECAY its ring, TONE the mallet. Not listened to (Claude cannot hear). */
static const bb_circuit_panel_knob BODY_KNOBS[BB_CIRCUIT_KNOBS] = {KNOB_LEVEL, X_TUNE, X_DECAY, {BB_K_TONE, 0.25f, 4.0f, "TONE"}};
const bb_circuit_patch bb_patch_body[6] = {
    {.name = "HAND DRUM", .res = RES_18, .nres = 4,
     .noise_filter = BB_NOISE_BAND, .noise_hz = 900.0f, .noise_ring_ms = 6.0f, .noise_level = 0.15f, .excite = 0.58f, .gain = 0.6f, .knob = BODY_KNOBS},
    {.name = "FRAME", .res = RES_19, .nres = 4,
     .noise_filter = BB_NOISE_BAND, .noise_hz = 600.0f, .noise_ring_ms = 10.0f, .noise_level = 0.2f, .excite = 0.52f, .gain = 0.6f, .knob = BODY_KNOBS},
    {.name = "WOOD BAR", .res = RES_20, .nres = 4,
     .noise_filter = BB_NOISE_BAND, .noise_hz = 2500.0f, .noise_ring_ms = 2.0f, .noise_level = 0.1f, .excite = 1.0f, .gain = 0.6f, .knob = BODY_KNOBS},
    {.name = "TUNED BAR", .res = RES_21, .nres = 3,
     .noise_filter = BB_NOISE_BAND, .noise_hz = 1500.0f, .noise_ring_ms = 3.0f, .noise_level = 0.05f, .excite = 1.0f, .gain = 0.6f, .knob = BODY_KNOBS},
    {.name = "BOWL", .res = RES_22, .nres = 4,
     .noise_filter = BB_NOISE_BAND, .noise_hz = 1200.0f, .noise_ring_ms = 4.0f, .noise_level = 0.05f, .excite = 0.58f, .gain = 0.5f, .knob = BODY_KNOBS},
    {.name = "TABLA", .res = RES_23, .nres = 4,
     .noise_filter = BB_NOISE_BAND, .noise_hz = 1800.0f, .noise_ring_ms = 3.0f, .noise_level = 0.1f, .excite = 0.75f, .gain = 0.6f, .knob = BODY_KNOBS},
};
const bb_circuit_patch bb_patch_808_low_skin = {
    .name = "LO SKIN", .res = RES_24, .nres = 2, .noise_filter = BB_NOISE_BAND,
    .noise_hz = 450.0f, .noise_ring_ms = 120.0f, .noise_level = 2.0f, .bend = 0.5f, .tone_hz = 1200.0f, .gain = 0.7f,
    .knob = PANEL_3
};
const bb_circuit_patch bb_patch_808_mid_skin = {
    .name = "MID SKIN", .res = RES_25, .nres = 2, .noise_filter = BB_NOISE_BAND,
    .noise_hz = 380.0f, .noise_ring_ms = 90.0f, .noise_level = 3.0f, .bend = 0.6f, .tone_hz = 2000.0f, .gain = 0.7f,
    .knob = PANEL_3
};

/* The TR-909's analogue voices on the same blocks. MEASURED from two packs in the studio library (one hit each,
 * panel positions unknown): "Roland Tr-909" from The Machine Drum Collection, and Alex Ball's "TR909 Basic".
 * BD: sweeps from above 160 Hz to 53 Hz within 30 ms, ring 244 ms (95 ms in the other pack: a shorter DECAY).
 * SD: bodies at 229 and 306 Hz, ring 232-250 ms, bright (centroid near 8 kHz). Toms settle at 119 / 131 / 168 Hz
 * in one pack and 65 / 99 / 117 in the other (the TUNE knobs differ), ring 260-300 ms. RS: 212 and 505 Hz, 36 ms.
 * CP: band near 1.1 kHz, 102-278 ms. The 909's hats and cymbals were sample players and belong to the playback
 * family; their slots are silent here. Panel as the real one: BD TUNE, ATTACK, DECAY; SD TUNE, TONE, SNAPPY;
 * toms TUNE, DECAY. Expanded after the TR-1000's analogue 909: BD pitch SWEEP, tom COLOR. */
/* 909 toms and rim after Codex's comparison with library takes (23 Nov): the toms were 21 dB short above 1.4 kHz, so
 * more of the noise and some of the octave; the rim has a full click. Codex's best fit was noise 1.2, at the edge
 * of its grid; 0.3 with bend is the cautious step, to be re-scored. */
const bb_circuit_machine bb_machine_909 = {
    .voices = 11,
    .name = "TR-909",
    .metal_hz = {0},
    .voice = {
        {.name = "BASS", .res = RES_26, .nres = 1, .noise_filter = BB_NOISE_LOW, .noise_hz = 3000.0f,
         .noise_ring_ms = 12.0f, .noise_level = 0.2f, .click = 0.4f, .tone_hz = 5000.0f, .gain = 0.9f,
         .knob = PANEL_11},
        {.name = "SNARE DRUM", .res = RES_27, .nres = 2,
         .noise_filter = BB_NOISE_HIGH, .noise_hz = 2500.0f, .noise_ring_ms = 270.0f, .noise_level = 0.45f, .tone_hz = 8000.0f, .gain = 0.7f,
         .knob = PANEL_12},
        {.name = "LOW TOM", .res = RES_28, .nres = 1, .gain = 0.7f, .noise_filter = BB_NOISE_LOW, .noise_hz = 500.0f,
         .noise_ring_ms = 100.0f, .noise_level = 0.3f, .bend = 0.35f,
         .knob = PANEL_13},
        {.name = "MID TOM", .res = RES_29, .nres = 1, .gain = 0.7f, .noise_filter = BB_NOISE_LOW, .noise_hz = 650.0f,
         .noise_ring_ms = 90.0f, .noise_level = 0.3f, .bend = 0.35f,
         .knob = PANEL_13},
        {.name = "HI TOM", .res = RES_30, .nres = 1, .gain = 0.7f, .noise_filter = BB_NOISE_LOW, .noise_hz = 800.0f,
         .noise_ring_ms = 80.0f, .noise_level = 0.3f, .bend = 0.35f,
         .knob = PANEL_13},
        {.name = "RIM SHOT", .res = RES_31, .nres = 2, .click = 1.0f, .gain = 0.6f,
         .knob = PANEL_4},
        {.name = "CLAP", .noise_filter = BB_NOISE_BAND, .bursts = 3, .noise_hz = 1100.0f, .noise_ring_ms = 190.0f,
         .noise_level = 1.0f, .burst_ms = 10.0f, .gain = 0.7f,
         .knob = PANEL_14},
        {.name = "(sampled)"}, {.name = "(sampled)"}, {.name = "(sampled)"}, {.name = "(sampled)"},
    },
};

/* An early preset machine on the same blocks: the Rhythm King. MEASURED from one pack in the studio library
 * ("Maestro Rhythm King" and "Acetone Rhythm King" kits, which share recordings, so the unit is not established):
 * kick 71 Hz ringing 194 ms; snare body 292 Hz, 51 ms, with noise; bongos 139 and 211 Hz (87 and 43 ms);
 * wood block 2069 Hz, 19 ms; hats and cymbal are shaped noise near 8.5-9.6 kHz (112, 585 and 596 ms).
 * These machines had no sound knobs at all: the panel page is LEVEL only, everything else is the expanded page. */
const bb_circuit_machine bb_machine_rhythm_king = {
    .voices = 11,
    .name = "RHYTHM KING",
    .metal_hz = {0},
    .voice = {
        {.name = "BASS", .res = RES_32, .nres = 1, .tone_hz = 1500.0f, .gain = 0.9f,
         .knob = PANEL_15},
        {.name = "SNARE DRUM", .res = RES_33, .nres = 1, .noise_filter = BB_NOISE_HIGH, .noise_hz = 4000.0f,
         .noise_ring_ms = 50.0f, .noise_level = 0.35f, .tone_hz = 4500.0f, .gain = 0.7f,
         .knob = PANEL_16},
        {.name = "LO BONGO", .res = RES_34, .nres = 1, .gain = 0.7f, .knob = PANEL_17},
        {.name = "(none)"},
        {.name = "HI BONGO", .res = RES_35, .nres = 1, .gain = 0.7f, .knob = PANEL_17},
        {.name = "WOOD", .res = RES_36, .nres = 1, .gain = 0.5f, .knob = PANEL_17},
        {.name = "(none)"}, {.name = "(none)"},
        {.name = "CYMBAL", .noise_filter = BB_NOISE_BAND, .noise_hz = 7000.0f, .noise_ring_ms = 596.0f, .noise_level = 0.6f, .tone_hz = 9000.0f, .gain = 0.5f,
         .knob = PANEL_18},
        {.name = "OPEN HIHAT", .noise_filter = BB_NOISE_BAND, .noise_hz = 6200.0f, .noise_ring_ms = 585.0f, .noise_level = 0.6f, .tone_hz = 9000.0f, .gain = 0.5f, .choke = 1,
         .knob = PANEL_18},
        {.name = "CLSD HIHAT", .noise_filter = BB_NOISE_BAND, .noise_hz = 6200.0f, .noise_ring_ms = 112.0f, .noise_level = 0.6f, .tone_hz = 9000.0f, .gain = 0.5f, .choke = 1,
         .knob = PANEL_18},
    },
};

/* The Big Beat's own sounds. Nothing here copies a machine: they are the same circuits as the tables above, set the
 * way a break sounds after it has been sampled, pitched and hit hard: a kick with a long fast drop and a knock on
 * the front, a snare with more wire than shell, a clap with a fourth hand, hats with air on top; each through its
 * own soft clip. First pass by the numbers (23 November 2026); to be tuned by ear by Will and against the library. */
const bb_circuit_machine bb_machine_big_beat = {
    .voices = 11,
    .name = "BIG BEAT",
    .metal_hz = {205.3f, 304.4f, 369.6f, 522.7f, 540.0f, 800.0f},
    .voice = {
        {.name = "BIG KICK", .res = RES_37, .nres = 1, .noise_filter = BB_NOISE_LOW, .noise_hz = 2500.0f,
         .noise_ring_ms = 10.0f, .noise_level = 0.25f, .click = 0.8f, .bend = 0.45f, .tone_hz = 4500.0f, .gain = 1.0f, .drive = 2.2f,
         .knob = PANEL_19},
        {.name = "BIG SNR", .res = RES_38, .nres = 2,
         .noise_filter = BB_NOISE_HIGH, .noise_hz = 1800.0f, .noise_ring_ms = 240.0f, .noise_level = 0.75f, .click = 1.0f, .bend = 0.3f,
         .tone_hz = 9000.0f, .gain = 0.7f, .drive = 1.8f,
         .knob = PANEL_20},
        /* 2: a felt beater on a big soft drum: the strike takes 2.5 ms to land, nothing clicks, nothing clips */
        {.name = "SOFT BD", .res = RES_39, .nres = 1, .pulse_ms = 2.5f, .pull = 0.12f, .tone_hz = 1400.0f, .gain = 1.0f,
         .knob = PANEL_21},
        /* 3: two sines: the second (heard only through the first) bends the kick for 60 ms, a knock that turns into a note */
        {.name = "FM KICK", .res = RES_40, .nres = 2, .quiet = 2, .fm = 0.9f, .pulse_ms = 0.4f,
         .pull = 0.1f, .click = 0.25f, .tone_hz = 6000.0f, .gain = 0.95f, .drive = 1.6f,
         .knob = PANEL_22},
        /* 4: a struck skin: four resonators at a drum head's own ratios (1, 1.593, 2.136, 2.296), each dying faster than the one below */
        {.name = "SKIN", .res = RES_41, .nres = 4,
         .pulse_ms = 1.2f, .noise_filter = BB_NOISE_LOW, .noise_hz = 800.0f, .noise_ring_ms = 12.0f, .noise_level = 0.1f, .gain = 0.7f,
         .knob = PANEL_23},
        /* 5: struck glass: a bell's ratios (1, 2.76, 5.40, 8.93) */
        {.name = "GLASS", .res = RES_42, .nres = 4,
         .pulse_ms = 0.3f, .gain = 0.55f, .knob = PANEL_24},
        {.name = "BIG CLAP", .noise_filter = BB_NOISE_BAND, .bursts = 4, .noise_hz = 1250.0f, .noise_ring_ms = 260.0f,
         .noise_level = 1.0f, .burst_ms = 11.0f, .gain = 0.75f, .drive = 1.6f,
         .knob = PANEL_25},
        /* 7: a sine that falls three and a half octaves in 35 ms while another bends it: the electronic drum of 1981, pushed */
        {.name = "ZAP", .res = RES_43, .nres = 2, .quiet = 2, .fm = 0.6f, .tone_hz = 9000.0f,
         .gain = 0.8f, .drive = 1.4f, .knob = PANEL_26},
        /* 8: a brush: noise that swells in over 25 ms rather than striking, over a faint shell */
        {.name = "BRUSH", .res = RES_44, .nres = 1, .pulse_ms = 3.0f, .noise_filter = BB_NOISE_BAND, .noise_hz = 3500.0f, .noise_ring_ms = 220.0f,
         .noise_level = 0.9f, .noise_rise_ms = 25.0f, .tone_hz = 6500.0f, .gain = 0.6f, .knob = PANEL_27},
        {.name = "LONG HAT", .metal = 0x3F, .metal_band_hz = 8200.0f, .metal_high_hz = 6500.0f, .metal_ring_ms = 520.0f, .metal_level = 0.4f,
         .noise_filter = BB_NOISE_HIGH, .noise_hz = 9000.0f, .noise_ring_ms = 300.0f, .noise_level = 0.15f, .gain = 0.55f, .drive = 1.5f, .choke = 1,
         .knob = PANEL_28},
        {.name = "BIG CLOSED HAT", .metal = 0x3F, .metal_band_hz = 9800.0f, .metal_high_hz = 8200.0f, .metal_ring_ms = 70.0f, .metal_level = 0.4f,
         .noise_filter = BB_NOISE_HIGH, .noise_hz = 10000.0f, .noise_ring_ms = 45.0f, .noise_level = 0.2f, .click = 0.6f, .gain = 0.55f, .drive = 1.5f, .choke = 1,
         .knob = PANEL_28},
    },
};

/* Synthesized GM colours fitted to reference hits. Metal voices use the six existing
 * 808 oscillators. These are Big Beat patches, including for sample-based references. */
const bb_circuit_patch bb_gm_percussion[BB_GM_PATCHES] = {
    [BB_GM_RIDE] = {.name="RIDE", .metal=0x3f, .metal_band_hz=8000, .metal_high_hz=4500,
        .metal_ring_ms=900, .metal_level=.12f, .noise_filter=BB_NOISE_HIGH, .noise_hz=5500,
        .noise_ring_ms=760, .noise_level=.32f, .tone_hz=3500, .gain=.7f},
    [BB_GM_CHINA] = {.name="CHINA", .metal=0x3f, .metal_band_hz=3300, .metal_high_hz=1100,
        .metal_ring_ms=1460, .metal_level=.13f, .noise_filter=BB_NOISE_BAND, .noise_hz=4200,
        .noise_ring_ms=1150, .noise_level=.55f, .tone_hz=5200, .gain=.7f},
    [BB_GM_BELL] = {.name="RIDE BELL", .res = RES_45, .nres = 2,
        .noise_filter=BB_NOISE_HIGH, .noise_hz=4800, .noise_ring_ms=280, .noise_level=.36f,
        .tone_hz=11000, .gain=.65f},
    [BB_GM_TAMB] = {.name="TAMBO", .res = RES_46, .nres = 2,
        .noise_filter=BB_NOISE_BAND, .noise_hz=4750, .noise_ring_ms=82, .noise_level=.13f,
        .tone_hz=9500, .gain=.7f},
    [BB_GM_SPLASH] = {.name="SPLASH", .metal=0x3f, .metal_band_hz=7600, .metal_high_hz=4600,
        .metal_ring_ms=2050, .metal_level=.08f, .noise_filter=BB_NOISE_HIGH, .noise_hz=4600,
        .noise_ring_ms=2670, .noise_level=.45f, .tone_hz=2400, .gain=.7f}
};

/* The CompuRhythm of 1978, the box between the preset organs' rhythm units and the 808: short, dry, polite voices.
 * First pass from the published circuit descriptions; to be measured against the library's recordings. */
const bb_circuit_machine bb_machine_cr = {
    .voices = 11,
    .name = "CR",
    .metal_hz = {205.3f, 304.4f, 369.6f, 522.7f, 540.0f, 800.0f},
    .voice = {
        {.name = "BASS", .res = RES_47, .nres = 1, .click = 0.2f, .tone_hz = 2000.0f, .gain = 0.9f, .knob = PANEL_27},
        {.name = "SNARE", .res = RES_48, .nres = 1, .noise_filter = BB_NOISE_BAND, .noise_hz = 5000.0f, .noise_ring_ms = 140.0f, .noise_level = 0.5f,
         .tone_hz = 8000.0f, .gain = 0.8f, .knob = PANEL_29},
        {.name = "LO CONGA", .res = RES_49, .nres = 1, .gain = 0.6f, .knob = PANEL_30},
        {.name = "LO BONGO", .res = RES_50, .nres = 1, .gain = 0.55f, .knob = PANEL_30},
        {.name = "HI BONGO", .res = RES_51, .nres = 1, .gain = 0.5f, .knob = PANEL_30},
        {.name = "CLAVES", .res = RES_52, .nres = 1, .gain = 0.6f, .knob = PANEL_31},
        {.name = "MARACAS", .noise_filter = BB_NOISE_HIGH, .noise_hz = 9000.0f, .noise_ring_ms = 35.0f, .noise_level = 0.8f, .noise_rise_ms = 4.0f, .gain = 0.26f,
         .knob = PANEL_27},
        {.name = "COWBELL", .metal = 0x30, .metal_band_hz = 820.0f, .metal_high_hz = 500.0f, .metal_ring_ms = 180.0f, .metal_level = 0.5f, .gain = 0.45f,
         .knob = PANEL_24},
        {.name = "CYMBAL", .metal = 0x3F, .metal_band_hz = 6000.0f, .metal_high_hz = 4000.0f, .metal_ring_ms = 350.0f, .metal_level = 0.3f,
         .noise_filter = BB_NOISE_HIGH, .noise_hz = 8000.0f, .noise_ring_ms = 300.0f, .noise_level = 0.2f, .gain = 0.5f, .knob = PANEL_27},
        {.name = "OPEN", .noise_filter = BB_NOISE_HIGH, .noise_hz = 7500.0f, .noise_ring_ms = 300.0f, .noise_level = 0.7f, .gain = 0.22f, .choke = 1,
         .knob = PANEL_27},
        {.name = "CLOSED", .noise_filter = BB_NOISE_HIGH, .noise_hz = 7500.0f, .noise_ring_ms = 45.0f, .noise_level = 0.7f, .gain = 0.24f, .choke = 1,
         .knob = PANEL_27},
    },
};

/* The six-sided pads of 1981: every drum a falling oscillator with filtered noise and a click, the sound of the
 * first electronic kits. One tom voice; the keys tune it. */
const bb_circuit_machine bb_machine_hex = {
    .voices = 11,
    .name = "HEX",
    .voice = {
        {.name = "KICK", .res = RES_53, .nres = 1, .noise_filter = BB_NOISE_LOW, .noise_hz = 1500.0f, .noise_ring_ms = 25.0f, .noise_level = 0.3f,
         .click = 0.5f, .tone_hz = 6000.0f, .gain = 0.9f, .knob = PANEL_32},
        {.name = "SNARE", .res = RES_54, .nres = 1, .noise_filter = BB_NOISE_BAND, .noise_hz = 2500.0f, .noise_ring_ms = 200.0f, .noise_level = 0.6f,
         .click = 0.4f, .gain = 0.8f, .knob = PANEL_33},
        {.name = "TOM", .res = RES_55, .nres = 1, .noise_filter = BB_NOISE_BAND, .noise_hz = 1200.0f, .noise_ring_ms = 60.0f, .noise_level = 0.15f,
         .click = 0.3f, .gain = 0.75f, .knob = PANEL_30},
        {.name = "(none)"}, {.name = "(none)"}, {.name = "(none)"}, {.name = "(none)"}, {.name = "(none)"}, {.name = "(none)"},
        {.name = "OPEN", .noise_filter = BB_NOISE_HIGH, .noise_hz = 8000.0f, .noise_ring_ms = 350.0f, .noise_level = 0.8f, .gain = 0.2f, .choke = 1,
         .knob = PANEL_27},
        {.name = "CLOSED", .noise_filter = BB_NOISE_HIGH, .noise_hz = 8000.0f, .noise_ring_ms = 60.0f, .noise_level = 0.8f, .gain = 0.2f, .choke = 1,
         .knob = PANEL_27},
    },
};

/* Not drums that ever existed: what the same few parts do when nothing has to sound like a drum. */
const bb_circuit_machine bb_machine_future = {
    .voices = 6,
    .name = "FUTURE",
    .voice = {
        /* a floor: 38 Hz that takes four milliseconds to arrive and nearly a second to leave */
        {.name = "SUB", .res = RES_56, .nres = 1, .pulse_ms = 4.0f, .pull = 0.2f, .tone_hz = 400.0f, .gain = 1.0f, .knob = PANEL_27},
        /* a pitch that rises instead of falling: it starts two octaves under itself */
        {.name = "CHIRP", .res = RES_57, .nres = 1, .pulse_ms = 0.3f, .gain = 0.65f, .knob = PANEL_30},
        /* two sines that do not agree (1 : 1.409), the second bending the first: struck metal with no metal */
        {.name = "CLANG", .res = RES_58, .nres = 2, .quiet = 2, .fm = 1.6f, .pulse_ms = 0.2f, .gain = 0.7f,
         .knob = PANEL_34},
        /* the smallest sound here: a click and six milliseconds of air */
        {.name = "TICK", .noise_filter = BB_NOISE_HIGH, .noise_hz = 9000.0f, .noise_ring_ms = 6.0f, .noise_level = 0.6f, .click = 1.0f, .gain = 0.36f,
         .knob = PANEL_35},
        /* a blip: a note bent hard for thirty milliseconds */
        {.name = "PULSE", .res = RES_59, .nres = 2, .quiet = 2, .fm = 2.5f, .pulse_ms = 0.2f, .gain = 0.65f,
         .knob = PANEL_36},
        /* air that arrives late and stays */
        {.name = "HISS", .noise_filter = BB_NOISE_HIGH, .noise_hz = 6000.0f, .noise_ring_ms = 400.0f, .noise_level = 0.7f, .noise_rise_ms = 60.0f, .gain = 0.55f,
         .knob = PANEL_27},
    },
};

/* The TR-606 (1981). NOT MEASURED: there is no 606 in reference/. The bank's six frequencies are the approximate
 * figures given for the six square oscillators of its hi-hat and cymbal (245, 306, 365, 415, 437, 619 Hz); the
 * drums follow descriptions of the circuit (a bass drum of two tuned parts, a snare whose noise is high-passed,
 * two toms with a little noise) and are set by ear-less judgement, to be corrected against recordings. */
const bb_circuit_machine bb_machine_606 = {
    .voices = 11,
    .name = "TR-606",
    .metal_hz = {245.0f, 306.0f, 365.0f, 415.0f, 437.0f, 619.0f},
    .voice = {
        {.name = "BASS", .res = RES_60, .nres = 2, .bend = 0.2f, .click = 0.35f, .tone_hz = 3000.0f, .gain = 0.9f,
         .knob = PANEL_35},
        {.name = "SNARE DRUM", .res = RES_61, .nres = 1, .noise_filter = BB_NOISE_HIGH, .noise_hz = 3800.0f, .noise_ring_ms = 120.0f, .noise_level = 0.55f,
         .click = 0.2f, .gain = 0.45f, .knob = PANEL_29},
        {.name = "LOW TOM", .res = RES_62, .nres = 1, .noise_filter = BB_NOISE_LOW, .noise_hz = 900.0f, .noise_ring_ms = 60.0f, .noise_level = 0.08f,
         .gain = 0.7f, .knob = PANEL_30},
        {.name = "HI TOM", .res = RES_63, .nres = 1, .noise_filter = BB_NOISE_LOW, .noise_hz = 1200.0f, .noise_ring_ms = 50.0f, .noise_level = 0.08f,
         .gain = 0.65f, .knob = PANEL_30},
        {.name = "(none)"}, {.name = "(none)"}, {.name = "(none)"}, {.name = "(none)"},
        {.name = "CYMBAL", .metal = 0x3F, .metal_band_hz = 5200.0f, .metal_high_hz = 3800.0f, .metal_ring_ms = 620.0f, .metal_level = 0.4f, .gain = 0.55f,
         .knob = PANEL_27},
        {.name = "OPEN", .metal = 0x3F, .metal_band_hz = 8200.0f, .metal_high_hz = 6500.0f, .metal_ring_ms = 280.0f, .metal_level = 0.5f, .gain = 0.33f, .choke = 1,
         .knob = PANEL_27},
        {.name = "CLOSED", .metal = 0x3F, .metal_band_hz = 8200.0f, .metal_high_hz = 6500.0f, .metal_ring_ms = 38.0f, .metal_level = 0.5f, .gain = 0.33f, .choke = 1,
         .knob = PANEL_27},
    },
};

/* The DR-110 (1983). NOT MEASURED. Its metal is four square oscillators, not six (305, 444, 794, 1136 Hz, from a
 * published analysis of the circuit), which is why its hats are thinner and more pitched than the 808's or 606's.
 * Six voices: bass drum, snare, clap, closed and open hat, cymbal. */
const bb_circuit_machine bb_machine_110 = {
    .voices = 11,
    .name = "DR-110",
    .metal_hz = {305.0f, 444.0f, 794.0f, 1136.0f, 305.0f, 444.0f},
    .voice = {
        {.name = "BASS", .res = RES_64, .nres = 1, .bend = 0.15f, .click = 0.3f, .tone_hz = 2200.0f, .gain = 0.9f,
         .knob = PANEL_35},
        {.name = "SNARE DRUM", .res = RES_65, .nres = 1, .noise_filter = BB_NOISE_BAND, .noise_hz = 5200.0f, .noise_ring_ms = 110.0f, .noise_level = 0.6f,
         .gain = 0.7f, .knob = PANEL_29},
        {.name = "(none)"}, {.name = "(none)"}, {.name = "(none)"}, {.name = "(none)"},
        {.name = "CLAP", .noise_filter = BB_NOISE_BAND, .bursts = 3, .noise_hz = 1250.0f, .noise_ring_ms = 130.0f, .burst_ms = 9.0f, .noise_level = 0.9f, .gain = 0.85f,
         .knob = PANEL_37},
        {.name = "(none)"},
        {.name = "CYMBAL", .metal = 0x0F, .metal_band_hz = 5000.0f, .metal_high_hz = 3500.0f, .metal_ring_ms = 480.0f, .metal_level = 0.45f, .gain = 0.4f,
         .knob = PANEL_27},
        {.name = "OPEN", .metal = 0x0F, .metal_band_hz = 7200.0f, .metal_high_hz = 5500.0f, .metal_ring_ms = 240.0f, .metal_level = 0.55f, .gain = 0.4f, .choke = 1,
         .knob = PANEL_27},
        {.name = "CLOSED", .metal = 0x0F, .metal_band_hz = 7200.0f, .metal_high_hz = 5500.0f, .metal_ring_ms = 34.0f, .metal_level = 0.55f, .gain = 0.4f, .choke = 1,
         .knob = PANEL_27},
    },
};

/* The drum synthesisers of the late 1970s (the Syndrum, 1976; the Synare 3, 1977): a pad, two oscillators and a
 * decay. NOT MEASURED, and not a model of either circuit: three things those instruments were used for.
 *   TOM    the falling tom of disco records: two oscillators a hair apart, dropping two octaves as they ring
 *   NOISE  the first oscillator switched to noise, the second a low thud under it
 *   BELL   the two oscillators set far apart, one bending the other */
const bb_circuit_machine bb_machine_syn = {
    .voices = 3,
    .name = "SYN",
    .voice = {
        {.name = "TOM", .res = RES_66, .nres = 2, .pulse_ms = 0.4f, .gain = 0.6f,
         .knob = PANEL_30},
        {.name = "NOISE", .res = RES_67, .nres = 1, .noise_filter = BB_NOISE_BAND, .noise_hz = 2200.0f, .noise_ring_ms = 260.0f, .noise_level = 0.7f,
         .gain = 0.6f, .knob = PANEL_38},
        {.name = "BELL", .res = RES_68, .nres = 2, .quiet = 2, .fm = 1.2f, .pulse_ms = 0.3f, .gain = 0.6f,
         .knob = PANEL_34},
    },
};

/* Hand percussion beyond what the CR had. NOT MEASURED and not a model of any one instrument: each is the few
 * things that make the sound what it is (a surdo is a low soft thud that rings; a guiro is a row of short scrapes).
 * The CR's congas, bongos, claves, maracas and cowbell stand beside these in the kits. */
const bb_circuit_machine bb_machine_latin = {
    .voices = 8,
    .name = "LATIN",
    .voice = {
        /* a shallow metal drum: a tuned skin with the shell ringing a fifth and an octave-and-more above it */
        {.name = "TIMBALE", .res = RES_69, .nres = 3, .click = 0.6f, .tone_hz = 7000.0f, .gain = 0.55f,
         .knob = PANEL_32},
        /* a stick drawn along a ridged gourd: nine short scrapes in a row */
        {.name = "GUIRO", .noise_filter = BB_NOISE_BAND, .bursts = 9, .noise_hz = 3600.0f, .noise_ring_ms = 30.0f, .burst_ms = 13.0f, .noise_level = 0.9f, .gain = 0.55f,
         .knob = PANEL_39},
        /* a forged bell: two partials that do not agree, the upper one bending the lower a little */
        {.name = "AGOGO", .res = RES_70, .nres = 2, .fm = 0.3f, .pulse_ms = 0.2f, .gain = 0.5f,
         .knob = PANEL_36},
        /* beads on a cylinder: bright air that swells for a moment before it stops */
        {.name = "CABASA", .noise_filter = BB_NOISE_HIGH, .noise_hz = 7000.0f, .noise_ring_ms = 55.0f, .noise_level = 0.8f, .noise_rise_ms = 9.0f, .gain = 0.45f,
         .knob = PANEL_27},
        /* the open hand on a conga's edge: a short high skin and a crack */
        {.name = "SLAP", .res = RES_71, .nres = 1, .noise_filter = BB_NOISE_BAND, .noise_hz = 2600.0f, .noise_ring_ms = 22.0f, .noise_level = 0.6f, .click = 0.7f, .gain = 0.55f,
         .knob = PANEL_29},
        /* a friction drum: a voice-like note that climbs as it sounds */
        {.name = "CUICA", .res = RES_72, .nres = 2, .pulse_ms = 1.5f, .bend = 0.4f, .gain = 0.95f,
         .knob = PANEL_30},
        /* a small frame drum struck with a stick: high, dry, all attack */
        {.name = "TAMBORIM", .res = RES_73, .nres = 2, .click = 0.8f, .gain = 0.55f,
         .knob = PANEL_31},
        /* the bass of a samba section: low, soft-headed, ringing on */
        {.name = "SURDO", .res = RES_74, .nres = 2, .pulse_ms = 2.5f, .tone_hz = 1400.0f, .gain = 0.95f,
         .knob = PANEL_35},
    },
};

/* Not instruments at all: machinery, struck metal and things breaking, made from the same resonators, noise and
 * oscillator bank as the drums. The struck-metal partials stand in the ratios of a free bar (1 : 2.76 : 5.40 :
 * 8.93), which is why they clang instead of ringing in tune. The bank here is six low squares for sheet metal. */
const bb_circuit_machine bb_machine_wreck = {
    .voices = 11,
    .name = "WRECK",
    .metal_hz = {91.0f, 143.0f, 217.0f, 331.0f, 487.0f, 712.0f},
    .voice = {
        /* an explosion: a low thump that falls away under a second of dark, overdriven noise */
        {.name = "BLAST", .res = RES_75, .nres = 1, .noise_filter = BB_NOISE_LOW, .noise_hz = 520.0f, .noise_ring_ms = 900.0f, .noise_level = 1.0f,
         .click = 0.8f, .pulse_ms = 1.5f, .drive = 2.2f, .tone_hz = 3500.0f, .gain = 0.8f, .knob = PANEL_21},
        /* what comes after: something very large moving a long way off */
        {.name = "RUMBLE", .res = RES_76, .nres = 1, .noise_filter = BB_NOISE_LOW, .noise_hz = 140.0f, .noise_ring_ms = 1500.0f, .noise_level = 1.0f, .noise_rise_ms = 40.0f,
         .pulse_ms = 8.0f, .gain = 0.9f, .knob = PANEL_27},
        /* a hammer on an anvil: four partials of a free bar, the top ones gone almost at once */
        {.name = "ANVIL", .res = RES_77, .nres = 4,
         .click = 1.0f, .pulse_ms = 0.15f, .gain = 0.45f, .knob = PANEL_40},
        /* a length of pipe dropped on concrete: the same ratios, lower and much longer */
        {.name = "PIPE", .res = RES_78, .nres = 4,
         .pulse_ms = 0.4f, .click = 0.4f, .gain = 0.4f, .knob = PANEL_24},
        /* a sheet of steel shaken: the low bank through a wide band, with a wash of noise */
        {.name = "SHEET", .metal = 0x3F, .metal_band_hz = 900.0f, .metal_high_hz = 150.0f, .metal_ring_ms = 1100.0f, .metal_level = 0.5f,
         .noise_filter = BB_NOISE_BAND, .noise_hz = 1800.0f, .noise_ring_ms = 700.0f, .noise_level = 0.25f, .noise_rise_ms = 12.0f, .gain = 0.3f,
         .knob = PANEL_27},
        /* a pane of glass going: five bright cracks, then the pieces */
        {.name = "SMASH", .res = RES_79, .nres = 2, .noise_filter = BB_NOISE_HIGH, .bursts = 5, .noise_hz = 6500.0f, .noise_ring_ms = 420.0f,
         .burst_ms = 21.0f, .noise_level = 0.8f, .click = 0.6f, .gain = 0.4f, .knob = PANEL_37},
        /* a press coming down: a thud and two blows of air, pushed hard */
        {.name = "PISTON", .res = RES_80, .nres = 1, .noise_filter = BB_NOISE_BAND, .bursts = 2, .noise_hz = 900.0f, .noise_ring_ms = 90.0f, .burst_ms = 30.0f, .noise_level = 0.7f,
         .click = 0.5f, .drive = 1.6f, .gain = 0.7f, .knob = PANEL_41},
        /* a ratchet: twelve teeth */
        {.name = "RATCHET", .noise_filter = BB_NOISE_BAND, .bursts = 12, .noise_hz = 2400.0f, .noise_ring_ms = 20.0f, .burst_ms = 16.0f, .noise_level = 0.9f, .click = 0.3f, .gain = 0.6f,
         .knob = PANEL_41},
        /* a valve opening: air that takes a twentieth of a second to arrive */
        {.name = "STEAM", .noise_filter = BB_NOISE_HIGH, .noise_hz = 4800.0f, .noise_ring_ms = 420.0f, .noise_level = 0.8f, .noise_rise_ms = 50.0f, .gain = 0.4f, .choke = 2,
         .knob = PANEL_27},
        /* a motor running up: a rough note that climbs an octave */
        {.name = "SERVO", .res = RES_81, .nres = 2, .quiet = 2, .fm = 2.2f, .pulse_ms = 10.0f, .drive = 1.4f, .gain = 0.9f,
         .knob = PANEL_42},
        /* a spark: a crack and a few milliseconds of bright ringing */
        {.name = "SPARK", .res = RES_82, .nres = 1, .noise_filter = BB_NOISE_HIGH, .noise_hz = 9500.0f, .noise_ring_ms = 10.0f, .noise_level = 0.8f, .click = 0.7f, .gain = 0.25f,
         .knob = PANEL_31},
    },
};

/* ---- Ten more machines, 1931 to 1981 --------------------------------------------------------------------------
 * NONE OF THESE IS MEASURED: there is no recording of any of them in reference/. Each table has the voices its
 * machine is documented to have had (sources are named in docs/research/EARLY-MACHINES-20261124.md), made the way
 * such voices were made (a damped sine for a drum, shaped noise for anything that hisses), with pitches and
 * lengths set by judgement. They are written to be corrected against recordings. */
#define TONE(n, hz, ring, g) {.name = n, .res = (const bb_circuit_res[]){{hz, 1.0f, 0, ring, 1.0f}}, .nres = 1, .pulse_ms = 0.3f, .gain = g, .knob = PANEL_31}
#define DRUM(n, hz, start, settle, ring, tone, g) {.name = n, .res = (const bb_circuit_res[]){{hz, start, settle, ring, 1.0f}}, .nres = 1, .pulse_ms = 2.0f, .tone_hz = tone, .gain = g, .knob = PANEL_21}
#define HISS(n, kind, hz, ring, rise, g, ck) {.name = n, .noise_filter = kind, .noise_hz = hz, .noise_ring_ms = ring, .noise_level = 0.8f, .noise_rise_ms = rise, .gain = g, .choke = ck, .knob = PANEL_27}
#define SNARE(n, hz, ring, kind, nhz, nring, g) {.name = n, .res = (const bb_circuit_res[]){{hz, 1.0f, 0, ring, 0.45f}}, .nres = 1, .noise_filter = kind, .noise_hz = nhz, .noise_ring_ms = nring, .noise_level = 0.6f, .gain = g, \
    .knob = PANEL_29}
#define SCRAPE(n, hz, count, gap, ring, g) {.name = n, .noise_filter = BB_NOISE_BAND, .bursts = count, .noise_hz = hz, .noise_ring_ms = ring, .burst_ms = gap, .noise_level = 0.9f, .gain = g, \
    .knob = PANEL_39}
#define TWO(n, a, b, ring, g) {.name = n, .res = (const bb_circuit_res[]){{a, 1.0f, 0, ring, 1.0f}, {b, 1.0f, 0, ring * 0.7f, 0.7f}}, .nres = 2, .pulse_ms = 0.2f, .bend = 0.3f, .gain = g, .knob = PANEL_24}

/* The Rhythmicon (Theremin for Cowell, 1931): not drums at all but pulsing tones, one for each of the first
 * sixteen harmonics of a note, each pulsing as many times as its number. Two reedy tones here, two octaves
 * apart; the kit tunes them to the sixteen harmonics. */
const bb_circuit_machine bb_machine_rhythmicon = {
    .voices = 2,
    .name = "RHYTHMICON",
    .voice = {
        {.name = "LO TONE", .res = RES_83, .nres = 1, .bend = 0.5f, .pulse_ms = 3.0f, .tone_hz = 2500.0f, .gain = 0.7f, .knob = PANEL_27},
        {.name = "HI TONE", .res = RES_84, .nres = 1, .bend = 0.5f, .pulse_ms = 2.0f, .tone_hz = 5000.0f, .gain = 1.0f, .knob = PANEL_27},
    },
};
/* The Wurlitzer Sideman (1959): valves, and ten sounds. Soft-edged and dark beside everything that came after. */
const bb_circuit_machine bb_machine_sideman = {
    .voices = 10,
    .name = "SIDEMAN",
    .voice = {
        DRUM("BASS", 55.0f, 1.3f, 12.0f, 200.0f, 900.0f, 0.95f), DRUM("TOM I", 110.0f, 1.15f, 10.0f, 180.0f, 1800.0f, 0.7f), DRUM("TOM II", 165.0f, 1.15f, 8.0f, 150.0f, 1800.0f, 0.65f),
        TONE("TEMPLE I", 620.0f, 45.0f, 0.55f), TONE("TEMPLE BLOCK II", 880.0f, 40.0f, 0.5f), TONE("WOOD", 1250.0f, 22.0f, 0.5f), TONE("CLAVES", 2200.0f, 35.0f, 0.75f),
        HISS("MARACAS", BB_NOISE_HIGH, 6000.0f, 30.0f, 5.0f, 0.5f, 0), HISS("BRUSH", BB_NOISE_BAND, 3500.0f, 110.0f, 8.0f, 0.6f, 0), HISS("CYMBAL", BB_NOISE_HIGH, 7000.0f, 380.0f, 0.0f, 0.2f, 0),
    },
};
/* The Mini Pops 7 (1966). Its quijada (a rattling jawbone), guiro and tambourine are what it is remembered for. */
const bb_circuit_machine bb_machine_minipops = {
    .voices = 8,
    .name = "MINI POPS",
    .voice = {
        DRUM("BASS", 62.0f, 1.2f, 6.0f, 160.0f, 1500.0f, 0.9f), SNARE("SNARE", 190.0f, 60.0f, BB_NOISE_BAND, 4500.0f, 130.0f, 0.7f),
        {.name = "RIM SHOT", .res = RES_85, .nres = 1, .click = 0.8f, .gain = 0.5f, .knob = PANEL_31},
        {.name = "QUIJADA", .res = RES_86, .nres = 1, .noise_filter = BB_NOISE_BAND, .bursts = 7, .noise_hz = 2800.0f, .noise_ring_ms = 60.0f, .burst_ms = 22.0f, .noise_level = 0.9f, .gain = 0.45f,
         .knob = PANEL_41},
        SCRAPE("GUIRO", 3200.0f, 6, 18.0f, 40.0f, 0.5f), HISS("TAMBO", BB_NOISE_HIGH, 8500.0f, 90.0f, 0.0f, 0.17f, 0), HISS("CYMBAL", BB_NOISE_HIGH, 7500.0f, 420.0f, 0.0f, 0.2f, 0),
        HISS("HI-HAT", BB_NOISE_HIGH, 8000.0f, 40.0f, 0.0f, 0.17f, 0),
    },
};
/* Build 30: Codex measured 302 labelled recordings said to be of these machines (issue 6, 24 Nov 20:47; labels not
 * independently confirmed). From them: the Rhythm Ace kick rings 330 to 440 ms; the TR-77 snare body is about 355 Hz, its
 * three toms about 142, 215 and 358 Hz and its closed hat about 70 ms; the KR-55 and DR-55 kicks ring 50 to 60 ms longer
 * than first set; the DR-55 snare body is about 318 Hz. Everything else in these tables is still judgement. */
/* The Rhythm Ace FR-1 (1967): transistors and diodes only. Cymbal, claves, cowbell and bass drum were the four it
 * let you play or cancel by hand; the snare is the one its sister model let you cancel. */
const bb_circuit_machine bb_machine_ace = {
    .voices = 5,
    .name = "RHYTHM ACE",
    .voice = {
        DRUM("BASS", 58.0f, 1.25f, 8.0f, 385.0f, 1300.0f, 0.9f), SNARE("SNARE", 200.0f, 60.0f, BB_NOISE_BAND, 5000.0f, 120.0f, 0.7f), HISS("CYMBAL", BB_NOISE_HIGH, 6500.0f, 350.0f, 0.0f, 0.2f, 0),
        TONE("CLAVES", 2400.0f, 30.0f, 0.75f), TWO("COWBELL", 560.0f, 845.0f, 120.0f, 0.36f),
    },
};
/* The TR-77 (1972), the first Roland: sine tanks for the drums, one shared noise source shaped five ways for
 * everything that hisses. Thirteen voices; its claves and maracas are left to the CR that grew out of it. */
const bb_circuit_machine bb_machine_77 = {
    .voices = 11,
    .name = "TR-77",
    .voice = {
        {.name = "BASS", .res = RES_87, .nres = 1, .pulse_ms = 4.0f, .tone_hz = 700.0f, .gain = 1.0f, .knob = PANEL_27},
        SNARE("SNARE", 355.0f, 70.0f, BB_NOISE_BAND, 4800.0f, 140.0f, 0.7f),
        {.name = "RIM SHOT", .res = RES_88, .nres = 1, .click = 0.8f, .gain = 0.5f, .knob = PANEL_31},
        TONE("LO CONGA", 142.0f, 150.0f, 0.6f), TONE("LO BONGO", 215.0f, 90.0f, 0.55f), TONE("HI BONGO", 358.0f, 70.0f, 0.5f), TWO("COWBELL", 540.0f, 810.0f, 130.0f, 0.36f),
        HISS("TAMBO", BB_NOISE_HIGH, 9000.0f, 120.0f, 0.0f, 0.17f, 0), HISS("CYMBAL", BB_NOISE_HIGH, 7000.0f, 400.0f, 0.0f, 0.2f, 0), HISS("HI-HAT", BB_NOISE_HIGH, 8200.0f, 70.0f, 0.0f, 0.17f, 5),
        SCRAPE("GUIRO", 3000.0f, 5, 20.0f, 50.0f, 0.5f),
    },
};
/* The KR-55 (1979): twelve tones, no processor. Its cymbal and hats ring-modulate pairs of six oscillators, which
 * this engine cannot do: the bank below is six squares chosen to sit where that sound sits, not its real figures.
 * Its toms are its congas with different parts switched in, so one tom stands for both. */
const bb_circuit_machine bb_machine_kr = {
    .voices = 11,
    .name = "KR-55",
    .metal_hz = {263.0f, 331.0f, 392.0f, 457.0f, 541.0f, 683.0f},
    .voice = {
        {.name = "BASS", .res = RES_89, .nres = 1, .click = 0.4f, .bend = 0.15f, .tone_hz = 2600.0f, .gain = 0.9f, .knob = PANEL_35},
        {.name = "SNARE", .res = RES_90, .nres = 2, .noise_filter = BB_NOISE_BAND, .noise_hz = 5000.0f, .noise_ring_ms = 120.0f, .noise_level = 0.6f, .click = 0.2f, .gain = 0.6f,
         .knob = PANEL_29},
        {.name = "RIM SHOT", .res = RES_91, .nres = 1, .click = 0.9f, .gain = 0.5f, .knob = PANEL_31},
        TONE("LO CONGA", 210.0f, 140.0f, 0.6f), TONE("HI CONGA", 320.0f, 110.0f, 0.55f), TONE("CLAVES", 2500.0f, 32.0f, 0.75f), TWO("COWBELL", 540.0f, 800.0f, 110.0f, 0.36f),
        DRUM("TOM TOM", 130.0f, 1.3f, 20.0f, 220.0f, 3000.0f, 0.7f),
        {.name = "CYMBAL", .metal = 0x3F, .metal_band_hz = 6500.0f, .metal_high_hz = 4500.0f, .metal_ring_ms = 500.0f, .metal_level = 0.4f, .gain = 0.5f, .knob = PANEL_27},
        {.name = "OPEN", .metal = 0x3F, .metal_band_hz = 7800.0f, .metal_high_hz = 6000.0f, .metal_ring_ms = 260.0f, .metal_level = 0.5f, .gain = 0.33f, .choke = 1, .knob = PANEL_27},
        {.name = "CLOSED", .metal = 0x3F, .metal_band_hz = 7800.0f, .metal_high_hz = 6000.0f, .metal_ring_ms = 40.0f, .metal_level = 0.5f, .gain = 0.33f, .choke = 1, .knob = PANEL_27},
    },
};
/* The Super Space Drum (1979) and Crash Pad (1980): one oscillator swept from a start pitch to a stop pitch, down
 * or up, and noise through a filter. Two sweeps and the noise. */
const bb_circuit_machine bb_machine_space = {
    .voices = 3,
    .name = "SPACE DRUM",
    .voice = {
        {.name = "FALL", .res = RES_92, .nres = 1, .pulse_ms = 0.3f, .gain = 0.7f, .knob = PANEL_30},
        {.name = "RISE", .res = RES_93, .nres = 1, .pulse_ms = 0.3f, .gain = 0.6f, .knob = PANEL_30},
        {.name = "CRASH", .res = RES_94, .nres = 1, .noise_filter = BB_NOISE_BAND, .noise_hz = 2500.0f, .noise_ring_ms = 300.0f, .noise_level = 0.7f, .gain = 0.9f,
         .knob = PANEL_38},
    },
};
/* The Clap Trap (analogue, about 1980): an ensemble of handclaps, ragged or tight, and a crash of noise. */
const bb_circuit_machine bb_machine_claptrap = {
    .voices = 2,
    .name = "CLAP TRAP",
    .voice = {
        {.name = "ENSEMBLE", .noise_filter = BB_NOISE_BAND, .bursts = 4, .noise_hz = 1200.0f, .noise_ring_ms = 160.0f, .burst_ms = 11.0f, .noise_level = 1.0f, .gain = 0.9f,
         .knob = PANEL_37},
        HISS("CRASH", BB_NOISE_BAND, 3000.0f, 500.0f, 0.0f, 0.7f, 0),
    },
};
/* The DR-55 (1980): four sounds. */
const bb_circuit_machine bb_machine_55 = {
    .voices = 4,
    .name = "DR-55",
    .voice = {
        {.name = "BASS", .res = RES_95, .nres = 1, .click = 0.3f, .bend = 0.15f, .tone_hz = 2400.0f, .gain = 0.9f, .knob = PANEL_35},
        SNARE("SNARE", 318.0f, 60.0f, BB_NOISE_HIGH, 4000.0f, 110.0f, 0.45f),
        {.name = "RIM SHOT", .res = RES_96, .nres = 2, .click = 1.0f, .gain = 0.5f, .knob = PANEL_31},
        HISS("HI-HAT", BB_NOISE_HIGH, 8000.0f, 45.0f, 0.0f, 0.17f, 0),
    },
};
/* Synsonics Drums (1981), a toy that got onto records: a kick that is mostly click, a tom with a pitch sweep,
 * and white noise for the snare (held too long, people said), the cymbal and the hat. */
const bb_circuit_machine bb_machine_synsonics = {
    .voices = 5,
    .name = "SYNSONICS",
    .voice = {
        {.name = "KICK", .res = RES_97, .nres = 1, .click = 1.0f, .gain = 0.7f, .knob = PANEL_31},
        {.name = "TOM", .res = RES_98, .nres = 1, .pulse_ms = 0.3f, .bend = 0.2f, .gain = 0.7f, .knob = PANEL_30},
        HISS("SNARE", BB_NOISE_HIGH, 2500.0f, 220.0f, 0.0f, 0.4f, 0), HISS("CYMBAL", BB_NOISE_HIGH, 6000.0f, 500.0f, 0.0f, 0.2f, 0), HISS("HI-HAT", BB_NOISE_HIGH, 7000.0f, 50.0f, 0.0f, 0.17f, 0),
    },
};

/* Build 31: the recordings measured for Builds 29 and 30 have an open hat for the TR-77 (about 380 ms against 70 closed)
 * and the TR-66 (about 350 ms against 110, and the same colour as its closed one: 8.4 kHz). Each cuts and is cut by
 * its closed hat. */
const bb_circuit_patch bb_patch_77_open_hat = {.name = "OPEN", .noise_filter = BB_NOISE_HIGH, .noise_hz = 8200.0f, .noise_ring_ms = 380.0f, .noise_level = 0.8f, .gain = 0.17f, .choke = 5,
    .knob = PANEL_27};
const bb_circuit_patch bb_patch_66_open_hat = {.name = "OPEN", .noise_filter = BB_NOISE_BAND, .noise_hz = 4500.0f, .noise_ring_ms = 350.0f, .noise_level = 0.8f, .tone_hz = 6000.0f, .gain = 0.55f, .choke = 6,
    .knob = PANEL_27};

/* ---- Six more machines (Build 25) ----
 * What is known of each is in docs/research/MACHINES-3-20261124.md with where it comes from. Build 29 set the pitches
 * and ring times of the TR-66, SR-88, MR10 and KPR-77 from Codex's measurements of recordings said to be of those
 * machines (PR 40; the labels are not independently confirmed), and the VL-1's lengths from Casio's own 30, 20 and
 * 160 ms. The Synare, the toms of the KPR-77 and every hat's colour but the TR-66's are still judgement. */

/* Roland TR-66 Rhythm Arranger, 1973: the box between the TR-77 and the CR-78. Its patterns are described as using
 * bass drum, snare and hi-hat; those three. */
const bb_circuit_machine bb_machine_66 = {
    .voices = 3,
    .name = "TR-66",
    .voice = {
        DRUM("BASS", 63.5f, 1.25f, 8.0f, 200.0f, 1400.0f, 0.9f),
        SNARE("SNARE", 273.0f, 70.0f, BB_NOISE_BAND, 4600.0f, 120.0f, 0.7f),
        {.name = "HI-HAT", .noise_filter = BB_NOISE_BAND, .noise_hz = 4500.0f, .noise_ring_ms = 110.0f, .noise_level = 0.8f, .tone_hz = 6000.0f, .gain = 0.55f, .choke = 6, .knob = PANEL_27},
    },
};
/* Star Instruments Synare 3, 1977: a drum you hit, with a synthesiser in it. Two oscillators (the first can be
 * noise), a resonant low-pass filter with its own decay and a sweep up or down. The sound it is known for is the
 * filter ringing and falling, the disco tom; also a noise snare, and the two oscillators detuned as a bell. */
const bb_circuit_machine bb_machine_synare = {
    .voices = 4,
    .name = "SYNARE",
    .voice = {
        {.name = "DIVE", .res = RES_99, .nres = 1, .pulse_ms = 0.3f, .gain = 0.7f, .knob = PANEL_30},
        {.name = "TOM", .res = RES_100, .nres = 1, .pulse_ms = 0.5f, .gain = 0.75f, .knob = PANEL_30},
        {.name = "BLAST", .res = RES_101, .nres = 1, .noise_filter = BB_NOISE_LOW, .noise_hz = 3200.0f, .noise_ring_ms = 240.0f, .noise_level = 0.9f, .gain = 0.8f,
         .knob = PANEL_27},
        TWO("BELL", 540.0f, 800.0f, 260.0f, 0.5f),
    },
};
/* Casio VL-1, the VL-Tone: a calculator with a keyboard, and ten rhythms made of three sounds. Casio's own names
 * for them: Po (30 ms), Pi (20 ms) and Sha (160 ms). Two short pulses and a burst of noise; the pitches are a guess. */
const bb_circuit_machine bb_machine_vl = {
    .voices = 3,
    .name = "VL-1",
    .voice = {
        {.name = "PO", .res = RES_102, .nres = 1, .pulse_ms = 1.0f, .click = 0.3f, .gain = 0.8f, .knob = PANEL_31},
        {.name = "PI", .res = RES_103, .nres = 1, .pulse_ms = 0.5f, .click = 0.3f, .gain = 0.6f, .knob = PANEL_31},
        HISS("SHA", BB_NOISE_HIGH, 5000.0f, 160.0f, 0.0f, 0.3f, 0),
    },
};
/* Sound Master Memory Rhythm SR-88, 1981: four analogue sounds, a relation of the DR-55. A review of the time: "a
 * short thump" for the bass drum, a higher one with a little noise for the snare, a short breath of noise for the
 * hi-hat, a longer one for the cymbal (which owners say is more of an open hat). */
const bb_circuit_machine bb_machine_88 = {
    .voices = 4,
    .name = "SR-88",
    .voice = {
        DRUM("BASS", 83.0f, 1.1f, 20.0f, 180.0f, 1800.0f, 0.9f),
        SNARE("SNARE", 210.0f, 45.0f, BB_NOISE_HIGH, 4200.0f, 100.0f, 0.4f),
        {.name = "HI-HAT", .noise_filter = BB_NOISE_BAND, .noise_hz = 7000.0f, .noise_ring_ms = 32.0f, .noise_level = 0.8f, .tone_hz = 4000.0f, .gain = 1.0f, .choke = 3, .knob = PANEL_27},
        {.name = "CYMBAL", .noise_filter = BB_NOISE_BAND, .noise_hz = 7500.0f, .noise_ring_ms = 410.0f, .noise_level = 0.8f, .tone_hz = 3500.0f, .gain = 1.0f, .choke = 3, .knob = PANEL_27},
    },
};
/* Yamaha MR10, 1982: the only analogue drum machine Yamaha made. Five sounds on five finger pads: bass drum, snare,
 * high and low tom, cymbal; one TUNE control for the snare, toms and cymbal (the bass drum is fixed). Owners call
 * the bass drum deep and the snare snappy, like the 606's. */
const bb_circuit_machine bb_machine_mr10 = {
    .voices = 5,
    .name = "MR10",
    .voice = {
        DRUM("BASS", 65.0f, 1.5f, 9.0f, 165.0f, 1100.0f, 0.95f),
        SNARE("SNARE", 224.0f, 60.0f, BB_NOISE_HIGH, 3800.0f, 130.0f, 0.5f),
        DRUM("LOW TOM", 150.0f, 1.3f, 16.0f, 190.0f, 2000.0f, 0.75f),
        DRUM("HI TOM", 227.0f, 1.3f, 14.0f, 150.0f, 2400.0f, 0.7f),
        {.name = "CYMBAL", .noise_filter = BB_NOISE_BAND, .noise_hz = 7000.0f, .noise_ring_ms = 575.0f, .noise_level = 0.8f, .tone_hz = 4000.0f, .gain = 1.0f, .knob = PANEL_27},
    },
};
/* Korg KPR-77, 1983: Korg's answer to the 606. Eight analogue sounds: bass drum, snare, high and low tom, closed
 * and open hi-hat (two separate sounds, each noise with a ring-modulated tone), cymbal, hand clap. Reviews found
 * it duller than the Roland; its users praise the clap, long and grainy, and the toms, and call the kick flabby. */
const bb_circuit_machine bb_machine_kpr = {
    .voices = 8,
    .name = "KPR-77",
    .voice = {
        DRUM("BASS", 66.0f, 1.2f, 12.0f, 170.0f, 900.0f, 0.9f),
        SNARE("SNARE", 222.0f, 80.0f, BB_NOISE_BAND, 3400.0f, 125.0f, 0.6f),
        DRUM("LOW TOM", 130.0f, 1.06f, 40.0f, 320.0f, 1800.0f, 0.8f),
        DRUM("HI TOM", 191.0f, 1.06f, 40.0f, 350.0f, 2200.0f, 0.75f),
        {.name = "CLOSED", .res = RES_104, .nres = 1, .noise_filter = BB_NOISE_BAND, .noise_hz = 3500.0f, .noise_ring_ms = 300.0f, .noise_level = 0.7f, .tone_hz = 7000.0f, .gain = 0.62f, .choke = 3,
         .knob = PANEL_27},
        {.name = "OPEN", .res = RES_105, .nres = 1, .noise_filter = BB_NOISE_BAND, .noise_hz = 5200.0f, .noise_ring_ms = 1310.0f, .noise_level = 0.7f, .tone_hz = 5000.0f, .gain = 0.6f, .choke = 3,
         .knob = PANEL_27},
        {.name = "CYMBAL", .res = RES_106, .nres = 1, .noise_filter = BB_NOISE_BAND, .noise_hz = 7500.0f, .noise_ring_ms = 590.0f, .noise_level = 0.7f, .tone_hz = 3500.0f, .gain = 1.0f,
         .knob = PANEL_27},
        {.name = "CLAP", .noise_filter = BB_NOISE_BAND, .bursts = 3, .noise_hz = 1300.0f, .noise_ring_ms = 200.0f, .burst_ms = 12.0f, .noise_level = 1.0f, .gain = 0.8f,
         .knob = PANEL_37},
    },
};


/* ---- NORTH (Build 40) ----
 * Joe, 25 November: kits in the manner of the pocket-sized Swedish drum synthesisers, without their names. What those
 * have in common is not a circuit but a recipe: every drum is one oscillator whose pitch is moved while it sounds
 * (dropped, wobbled, or bent by a second one), one band of noise with a life of its own, and a drive stage after
 * both; nothing is modelled on a real drum, and the two knobs you get move pitch and one thing more. The eleven
 * voices below are that recipe made from the parts already here. None is a copy of a patch of theirs, and none was
 * measured from one: these are ours, written to the recipe. */
const bb_circuit_machine bb_machine_north = {
    .voices = 11,
    .name = "NORTH",
    .metal_hz = {263.0f, 400.0f, 421.0f, 474.0f, 587.0f, 845.0f},
    .voice = {
        /* a kick that is all pitch drop: it starts five times too high and is home in eighteen milliseconds, then clips */
        {.name = "THUD", .res = RES_107, .nres = 1, .pulse_ms = 1.0f, .bend = 0.2f, .drive = 1.8f, .tone_hz = 3000.0f, .gain = 0.9f,
         .knob = PANEL_30},
        /* the same oscillator driven until it is nearly square: a kick you can hear on a phone */
        {.name = "GRIT", .res = RES_108, .nres = 1, .pulse_ms = 0.5f, .bend = 0.6f, .drive = 6.0f, .tone_hz = 1800.0f, .gain = 0.7f,
         .knob = PANEL_27},
        /* a short falling tone and a band of noise that outlasts it */
        {.name = "SNAP", .res = RES_109, .nres = 1, .noise_filter = BB_NOISE_BAND, .noise_hz = 2400.0f, .noise_ring_ms = 150.0f, .noise_level = 0.7f,
         .drive = 1.5f, .gain = 0.7f, .knob = PANEL_27},
        /* a rimshot that is a question: it rises an octave in forty milliseconds */
        {.name = "BLIP", .res = RES_110, .nres = 1, .pulse_ms = 0.2f, .gain = 0.6f, .knob = PANEL_30},
        /* four slaps of mid noise nine milliseconds apart, pushed */
        {.name = "FLAM", .noise_filter = BB_NOISE_BAND, .noise_hz = 1500.0f, .noise_ring_ms = 160.0f, .noise_level = 0.9f, .bursts = 4, .burst_ms = 9.0f,
         .drive = 1.4f, .gain = 0.6f, .knob = PANEL_27},
        /* a hat made of two sines that disagree (1 : 1.41) under a breath of top noise: digital, not metal */
        {.name = "TSK", .res = RES_111, .nres = 2, .quiet = 2, .fm = 2.0f,
         .noise_filter = BB_NOISE_HIGH, .noise_hz = 9000.0f, .noise_ring_ms = 28.0f, .noise_level = 0.5f, .gain = 0.2f, .choke = 7,
         .knob = PANEL_36},
        {.name = "TSSH", .res = RES_112, .nres = 2, .quiet = 2, .fm = 2.0f,
         .noise_filter = BB_NOISE_HIGH, .noise_hz = 8000.0f, .noise_ring_ms = 330.0f, .noise_level = 0.5f, .gain = 0.26f, .choke = 7,
         .knob = PANEL_36},
        /* the tom: a sine that takes sixty milliseconds to fall an octave and a bit. One voice, three keys */
        {.name = "BOING", .res = RES_113, .nres = 1, .pulse_ms = 0.6f, .bend = 0.1f, .gain = 0.8f, .knob = PANEL_30},
        /* a note with a slow second sine pulling its pitch about: eighteen wobbles a second */
        {.name = "WOB", .res = RES_114, .nres = 2, .quiet = 2, .fm = 0.35f, .pulse_ms = 0.5f, .gain = 0.7f,
         .knob = PANEL_43},
        /* a crash that is a long band of noise with a clang inside it */
        {.name = "SPRAY", .res = RES_115, .nres = 2, .quiet = 2, .fm = 2.2f,
         .noise_filter = BB_NOISE_BAND, .noise_hz = 6000.0f, .noise_ring_ms = 900.0f, .noise_level = 0.7f, .gain = 0.45f,
         .knob = PANEL_27},
        /* a ride that is a bell: one sine bent by another a tritone and a bit above */
        {.name = "PING", .res = RES_116, .nres = 2, .quiet = 2, .fm = 1.1f, .pulse_ms = 0.2f, .gain = 0.55f,
         .knob = PANEL_36},
    },
};


/* ---- BENCH (Build 41) ----
 * Joe, 25 November: an expansion from the 1931 and 1950s kits: homemade synthesis, things that only vaguely sound
 * like a drum. Before there were drum circuits there was what stood on a workbench: a test oscillator keyed by a
 * relay, mains hum, radio static through a tone control, a neon lamp that buzzes as it relaxes, a doorbell, a
 * shortwave set whistling between stations, and (from the 1960s) the damped twin-T ring that every magazine project
 * used for a drum. These eleven voices are those sources, each doing duty as the drum it is nearest to. They are
 * not models of any one builder's machine: no such circuit was measured. What is history here is the kind of
 * source, not the values. */
const bb_circuit_machine bb_machine_bench = {
    .voices = 11,
    .name = "BENCH",
    .metal_hz = {205.0f, 304.0f, 370.0f, 523.0f, 540.0f, 800.0f},
    .voice = {
        /* a kick: sixty cycles of mains let through for a moment. No pitch drop: hum does not fall */
        {.name = "HUM", .res = RES_117, .nres = 2, .pulse_ms = 3.0f, .bend = 0.35f, .tone_hz = 900.0f, .gain = 0.95f,
         .knob = PANEL_27},
        /* a snare: static through a tone control, with a faint tuned ring under it */
        {.name = "STATIC", .res = RES_118, .nres = 1, .noise_filter = BB_NOISE_BAND, .noise_hz = 1800.0f, .noise_ring_ms = 170.0f, .noise_level = 0.9f,
         .noise_rise_ms = 4.0f, .gain = 0.95f, .knob = PANEL_27},
        /* a rim: the relay itself: a contact closing, and the can it sits in */
        {.name = "RELAY", .res = RES_119, .nres = 1, .click = 1.0f, .gain = 0.5f, .knob = PANEL_31},
        /* a clap: three sparks across a gap */
        {.name = "SPARK", .noise_filter = BB_NOISE_HIGH, .noise_hz = 3200.0f, .noise_ring_ms = 70.0f, .noise_level = 0.9f, .bursts = 3, .burst_ms = 14.0f, .click = 0.4f,
         .gain = 0.5f, .knob = PANEL_27},
        /* a closed hat: a crackle from a dirty volume control */
        {.name = "CRACKLE", .noise_filter = BB_NOISE_HIGH, .noise_hz = 5000.0f, .noise_ring_ms = 16.0f, .noise_level = 0.7f, .click = 0.5f, .gain = 0.3f, .choke = 8,
         .knob = PANEL_27},
        /* an open hat: between stations on the short waves: a band of noise and a whistle sliding down through it */
        {.name = "RADIO", .res = RES_120, .nres = 1, .noise_filter = BB_NOISE_BAND, .noise_hz = 3500.0f, .noise_ring_ms = 340.0f, .noise_level = 0.7f,
         .noise_rise_ms = 10.0f, .gain = 0.55f, .choke = 8, .knob = PANEL_30},
        /* the tom: a twin-T filter kicked once, the homebuilder's drum for twenty years. It rings and does not bend */
        {.name = "TWIN-T", .res = RES_121, .nres = 1, .click = 0.15f, .gain = 0.8f, .knob = PANEL_31},
        /* a block: a neon lamp relaxing: a buzz with an edge, short */
        {.name = "NEON", .res = RES_83, .nres = 1, .bend = 1.0f, .drive = 8.0f, .tone_hz = 2400.0f, .gain = 0.45f, .knob = PANEL_27},
        /* a bell: the test oscillator, keyed: one thousand cycles, pure, with the key's click in front */
        {.name = "TEST", .res = RES_122, .nres = 1, .pulse_ms = 0.3f, .click = 0.1f, .gain = 0.5f, .knob = PANEL_31},
        /* a ride: a doorbell: two bars a major third apart, struck together */
        {.name = "DOORBELL", .res = RES_123, .nres = 3, .click = 0.2f, .gain = 0.5f,
         .knob = PANEL_24},
        /* a cymbal: a long wire in the wind: high noise that swells in and takes its time */
        {.name = "WIRE", .noise_filter = BB_NOISE_HIGH, .noise_hz = 4200.0f, .noise_ring_ms = 800.0f, .noise_level = 0.7f, .noise_rise_ms = 25.0f, .gain = 0.5f,
         .knob = PANEL_27},
    },
};


/* ---- NIKOLA (Build 44) ----
 * Joe, 25 November: an engine on the works of Tesla, as if he had built a drum machine from his own science. He did
 * not: this is imagined. What is his is each source, and the date he showed or patented it. What is not his is every
 * number below: his coils rang at radio frequencies far above hearing, so each is brought down to where a drum is,
 * and none was measured from an apparatus. The one real figure is sixty cycles, the mains frequency his polyphase
 * system settled America on; the oscillator bank is its odd harmonics, the hum an iron-cored machine makes.
 *   QUAKE     the steam-driven mechanical oscillator (patents of 1893-94); the Houston Street "earthquake" is his own
 *             later story, told to reporters, and is not documented otherwise
 *   GAP       the disruptive discharge coil (1891): a spark across a gap sets a tuned circuit ringing, and it dies
 *             away. A damped wave is exactly what a struck drum is
 *   BREAKER   the circuit controller that makes and breaks the primary current
 *   ROTARY    a rotary gap: the same spark several times in quick succession
 *   BRUSH     the brush discharge from a terminal: a hiss
 *   STREAMER  the same let run: the long streamers of the Colorado Springs photographs (1899)
 *   TURBINE   the bladeless turbine (patent of 1913) running up to speed: the only drum here that rises
 *   EGG       the Egg of Columbus (Chicago, 1893): a copper egg stood on end by a rotating field, wobbling as it spins.
 *             Tesla's exhibit; the device itself is credited to Westinghouse's engineers (Charles F. Scott, or Albert Schmid)
 *   STANDING  the stationary waves he reported at Colorado Springs: two tones a little apart, beating slowly
 *   TOWER     Wardenclyffe (1901-05), which never ran as intended: the discharge it was built for, imagined
 *   LAMP      his wireless vacuum lamps, lit with no wire to them: glass, ringing */
/* References for both machines: docs/research/NIKOLA-BELL-SOURCES-20261125.md */
const bb_circuit_machine bb_machine_nikola = {
    .voices = 11,
    .name = "NIKOLA",
    .metal_hz = {180.0f, 300.0f, 420.0f, 540.0f, 660.0f, 780.0f},
    .voice = {
        {.name = "QUAKE", .res = RES_124, .nres = 2, .pulse_ms = 4.0f, .pull = 0.3f, .bend = 0.3f, .tone_hz = 700.0f,
         .gain = 1.0f, .fold = 1.6f, .knob = PANEL_27},
        {.name = "GAP", .res = RES_125, .nres = 2, .noise_filter = BB_NOISE_HIGH, .noise_hz = 2400.0f, .noise_ring_ms = 120.0f,
         .noise_level = 0.9f, .click = 0.6f, .drive = 3.0f, .gain = 0.8f, .grain_hz = 1400.0f, .rattle = 0.9f, .knob = PANEL_27},
        {.name = "BREAKER", .res = RES_126, .nres = 2, .click = 1.0f, .gain = 0.7f, .knob = PANEL_31},
        {.name = "ROTARY", .noise_filter = BB_NOISE_HIGH, .noise_hz = 2800.0f, .noise_ring_ms = 90.0f, .noise_level = 0.9f, .bursts = 5, .burst_ms = 8.3f, .click = 0.5f,
         .gain = 0.5f, .grain_hz = 1900.0f, .burst_jitter = 0.5f, .knob = PANEL_27},
        {.name = "BRUSH", .noise_filter = BB_NOISE_HIGH, .noise_hz = 4000.0f, .noise_ring_ms = 22.0f, .noise_level = 0.7f, .noise_rise_ms = 1.5f, .gain = 0.6f, .choke = 9,
         .grain_hz = 2600.0f, .knob = PANEL_27},
        {.name = "STREAM", .res = RES_127, .nres = 2, .fold = 0.8f, .metal = 0x38, .metal_band_hz = 5200.0f, .metal_high_hz = 3500.0f, .metal_ring_ms = 260.0f, .metal_level = 0.2f, .noise_filter = BB_NOISE_HIGH,
         .noise_hz = 6000.0f, .noise_ring_ms = 60.0f, .noise_level = 0.12f, .grain_hz = 3300.0f, .noise_rise_ms = 6.0f, .gain = 0.3f, .choke = 9, .metal_ring = 1, .wash_hz = 9000.0f, .wash_ring_ms = 520.0f, .wash_level = 0.25f, .knob = PANEL_27},
        {.name = "TURBINE", .res = RES_128, .nres = 2, .pulse_ms = 2.0f, .gain = 0.8f,
         .fold = 1.0f, .knob = PANEL_30},
        {.name = "EGG", .res = RES_129, .nres = 2, .click = 0.3f, .gain = 0.45f, .fold = 0.8f, .knob = PANEL_24},
        {.name = "STANDING", .res = RES_130, .nres = 3, .pulse_ms = 1.0f, .gain = 0.4f,
         .knob = PANEL_24},
        {.name = "TOWER", .res = RES_131, .nres = 1, .noise_filter = BB_NOISE_BAND, .noise_hz = 3000.0f, .noise_ring_ms = 240.0f, .noise_level = 0.8f,
         .noise_rise_ms = 12.0f, .click = 0.5f, .drive = 2.5f, .gain = 0.5f, .grain_hz = 5200.0f, .wash_hz = 700.0f, .wash_ring_ms = 1500.0f, .wash_level = 0.5f, .knob = PANEL_27},
        {.name = "LAMP", .metal = 0x3F, .metal_band_hz = 3400.0f, .metal_high_hz = 1800.0f, .metal_ring_ms = 520.0f, .metal_level = 0.5f,
         .res = RES_132, .nres = 1, .click = 0.15f, .gain = 0.22f, .metal_ring = 1, .knob = PANEL_27},
    },
};


/* ---- BELL (Build 44) ----
 * Joe, 25 November: Alexander Graham Bell's work in communication made into a drum machine, to stand against NIKOLA.
 * Imagined, as that one is: Bell built no rhythm machine. Each source is a thing he or his laboratory made, with its
 * date; the values are chosen by ear-less judgement to sit where a drum sits and were measured from nothing. The two
 * machines differ as the two men's work did: NIKOLA is power (sparks, hum, things that rise and discharge); BELL is
 * the voice band (membranes, reeds, forks, wax), built to carry a sound and so cleaner and more tuned.
 *   GALLOWS   the gallows telephone of 1875: a membrane stretched like a drumskin over a frame. The one true drum here
 *   LIQUID    the liquid transmitter of 10 March 1876 ("Mr. Watson, come here"): a wire in acidulated water
 *   REED      the harmonic telegraph's tuned steel reed, the twang of 2 June 1875 that began the telephone
 *   CHOPPER   the photophone (1880), Bell's with Charles Sumner Tainter: a beam of light cut by a spinning perforated
 *             disc, heard through selenium
 *   WAX       the Volta Laboratory's graphophone (1880s): the surface of a wax cylinder, briefly
 *   GROOVE    the same, left running
 *   FORK      an electrically driven tuning fork, from his first experiments after Helmholtz: pure, and it does not bend
 *   BALANCE   the induction balance of 1881, made to find the bullet in President Garfield: a buzz that tightens
 *   HARMONIC  the harmonic telegraph entire: several reeds on one wire at once
 *   LINE      a long line: the first transcontinental call, New York to San Francisco, 25 January 1915
 *   RINGER    the two-gong polarised ringer. Thomas Watson's (1878), made for Bell's telephone, and credited to him */
const bb_circuit_machine bb_machine_bell = {
    .voices = 11,
    .name = "BELL",
    .metal_hz = {440.0f, 587.0f, 660.0f, 880.0f, 1174.0f, 1320.0f},
    .voice = {
        {.name = "GALLOWS", .res = RES_133, .nres = 3, .pulse_ms = 2.5f, .tone_hz = 1100.0f,
         .gain = 0.85f, .noise_filter = BB_NOISE_LOW, .noise_hz = 320.0f, .noise_ring_ms = 220.0f, .noise_level = 0.5f, .rattle = 1.0f, .knob = PANEL_27},
        {.name = "LIQUID", .res = RES_134, .nres = 2, .noise_filter = BB_NOISE_BAND, .noise_hz = 2600.0f, .noise_ring_ms = 150.0f,
         .noise_level = 0.45f, .noise_rise_ms = 2.0f, .gain = 0.7f, .rattle = 1.0f, .wash_hz = 900.0f, .wash_ring_ms = 90.0f, .wash_level = 0.35f, .knob = PANEL_27},
        {.name = "REED", .res = RES_135, .nres = 2, .click = 0.5f, .bend = 0.5f, .gain = 0.5f, .knob = PANEL_31},
        {.name = "CHOPPER", .noise_filter = BB_NOISE_BAND, .noise_hz = 1700.0f, .noise_ring_ms = 110.0f, .noise_level = 0.9f, .bursts = 4, .burst_ms = 11.0f, .gain = 1.0f,
         .grain_hz = 420.0f, .knob = PANEL_27},
        {.name = "WAX", .noise_filter = BB_NOISE_BAND, .noise_hz = 5600.0f, .noise_ring_ms = 20.0f, .noise_level = 0.15f, .gain = 0.55f, .choke = 10,
         .wash_hz = 2900.0f, .wash_ring_ms = 45.0f, .wash_level = 1.2f, .knob = PANEL_27},
        {.name = "GROOVE", .noise_filter = BB_NOISE_BAND, .noise_hz = 5000.0f, .noise_ring_ms = 420.0f, .noise_level = 0.7f, .noise_rise_ms = 8.0f, .gain = 0.65f, .choke = 10,
         .wash_hz = 260.0f, .wash_ring_ms = 600.0f, .wash_level = 0.5f, .grain_hz = 11000.0f, .knob = PANEL_27},
        {.name = "FORK", .res = RES_136, .nres = 2, .pulse_ms = 0.5f, .gain = 0.75f, .knob = PANEL_31},
        {.name = "BALANCE", .res = RES_137, .nres = 1, .bend = 1.0f, .drive = 5.0f, .tone_hz = 2600.0f, .gain = 0.6f, .knob = PANEL_30},
        {.name = "HARMONIC", .res = RES_138, .nres = 4, .click = 0.2f,
         .bend = 0.3f, .gain = 0.22f, .knob = PANEL_24},
        {.name = "LINE", .res = RES_139, .nres = 1, .noise_filter = BB_NOISE_BAND, .noise_hz = 2200.0f, .noise_ring_ms = 300.0f, .noise_level = 0.8f,
         .noise_rise_ms = 30.0f, .gain = 0.85f, .grain_hz = 6400.0f, .wash_hz = 1000.0f, .wash_ring_ms = 1300.0f, .wash_level = 0.4f, .knob = PANEL_27},
        {.name = "RINGER", .fold = 1.4f, .burst_jitter = 0.0f,
         .res = RES_140, .nres = 3, .click = 0.3f, .gain = 0.55f,  .knob = PANEL_27},
    },
};

