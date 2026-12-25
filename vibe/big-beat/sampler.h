/* SPDX-License-Identifier: GPL-3.0-only */
/* The VIBE's own: a sound can be a recording of the audio input in place of its drum. Up to two seconds, taken while
 * REC is held on the input page, starting at the first sound that arrives. A sampled sound is struck by the same
 * steps, pads and keys; PITCH is its speed, DECAY its length, and it goes to the effects by the sound's own amounts.
 * The FM-1's instrument is synthesis only and knows nothing of this: it lives beside it. Included by main.c only. */
#include "../../vendor/x0x/fastmath.h"
enum { SMP_MAX = 96000 };
static _Atomic unsigned trim_lo[BB_SOUNDS], trim_hi[BB_SOUNDS];
static int16_t smp[BB_SOUNDS][SMP_MAX];
static _Atomic uint32_t smp_len[BB_SOUNDS], smp_rate[BB_SOUNDS];     /* written by the audio flow (and at start, before it runs) */
/* Audio alone publishes slot generations. Odd while replacing PCM, even once
 * stable. The panel keeps one acknowledgement per sound, never a global gate. */
static _Atomic uint32_t smp_version[BB_SOUNDS];
static uint32_t smp_saved[BB_SOUNDS];
static _Atomic uint8_t rec_live;      /* 1 + the sound being recorded */
static uint32_t rec_at; static int rec_on, rec_heard; static unsigned rec_slot;      /* the audio flow's alone: the slot is fixed when a recording starts */
typedef struct { float at, step, gain, fall, level; uint8_t on; } smp_voice;
static smp_voice smp_v[BB_SOUNDS];
static float bus_dry[256], bus_delay[256], bus_spring[256], bus_phase[256];

static void smp_finish(void)
{
    unsigned s = rec_slot;
    if (rec_at) {
        for (unsigned i = 0; i < 256 && i < rec_at; i++) {
            int16_t *p = &smp[s][rec_at - 1 - i];
            int x = __atomic_load_n(p, __ATOMIC_RELAXED);
            __atomic_store_n(p, (int16_t)(x * (int)i / 256), __ATOMIC_RELAXED);
        }
        trim_lo[s] = trim_hi[s] = 0; smp_rate[s] = rate; smp_len[s] = rec_at;
        smp_version[s]++;
    }
    rec_on = 0; rec_live = 0;
}
/* Keep the previous recording until the new take actually crosses threshold. */
static void smp_ask(unsigned sound, int start)
{
    if (!start) { if (rec_on) smp_finish(); return; }
    if (rec_on || sound >= BB_SOUNDS) return;
    rec_slot = sound; rec_on = 1; rec_heard = 0; rec_at = 0;
    rec_live = (uint8_t)(sound + 1);
}
static void smp_clear(unsigned sound)
{
    if (sound >= BB_SOUNDS) return;
    if (rec_on && rec_slot == sound) { rec_on = 0; rec_live = 0; }
    if (!(smp_version[sound] & 1u)) smp_version[sound]++;
    smp_len[sound] = 0; smp_v[sound].on = 0;
    smp_version[sound]++;
}
/* the audio flow: these frames of the input, kept if a recording is on */
static void smp_record(const float *in, unsigned frames)
{
    unsigned s = rec_slot;
    if (!rec_on) return;
    for (unsigned i = 0; in && i < frames && rec_at < SMP_MAX; i++) {
        float x = in[i];
        if (!rec_heard && (x > 0.02f || x < -0.02f)) {
            rec_heard = 1; smp_version[s]++; smp_len[s] = 0; smp_v[s].on = 0;
        }
        if (rec_heard) __atomic_store_n(&smp[s][rec_at++],
            (int16_t)((x > 1.0f ? 1.0f : x < -1.0f ? -1.0f : x) * 32767.0f), __ATOMIC_RELAXED);
    }
    if (rec_at >= SMP_MAX) smp_finish();
}
/* The panel prepares four pairs per turn. Only publish finished entries.
 * A hit before preparation uses the same formula immediately. */
static float smp_ratio[128], smp_decay[128];
static _Atomic unsigned smp_prepared;
static float pitch_ratio(unsigned pitch)
{
    return fm_powf(2.0f, ((float)pitch - 64.0f) * (3.0f / 16.0f / 12.0f));
}
static float decay_factor(unsigned decay)
{
    return decay >= 120u ? 1.0f : 1.0f - 1.0f / (0.02f * fm_powf(200.0f, (float)decay * (1.0f / 120.0f)) * (float)rate);
}
static void smp_prepare(void)
{
    unsigned i = smp_prepared;
    if (i >= 128) return;
    unsigned stop = i + 4;
    for (; i < stop; i++) { smp_ratio[i] = pitch_ratio(i); smp_decay[i] = decay_factor(i); }
    smp_prepared = i;
}
/* a hit on a sampled sound: 1 if the sampler took it */
static int smp_hit(const bb_inst *m, const bb_hit *h)
{
    int s = h->lane < BB_PADS ? bb_pad_sound(h->lane) : -1;
    if (s < 0 || !smp_len[s] || (rec_on && rec_slot == (unsigned)s)) return 0;
    smp_voice *v = &smp_v[s]; const bb_pad *p = &m->pad[h->lane];
    unsigned vel = bb_inst_hit_velocity(m, h), decay = bb_inst_hit_param(m, h, BB_PARAM_DECAY);
    v->at = (float)(trim_lo[s] * smp_len[s] / 1024u); v->on = 1; v->level = 1.0f;
    unsigned pitch = bb_inst_hit_pitch(m,h), ready = smp_prepared;
    float ratio = pitch < ready ? smp_ratio[pitch] : pitch_ratio(pitch);
    v->step = ratio * (float)smp_rate[s] / (float)rate;
    v->gain = (float)vel * (1.0f / 127.0f) * (float)p->volume * (1.0f / 100.0f);
    v->fall = decay < ready ? smp_decay[decay] : decay_factor(decay);
    return 1;
}
/* these frames of every sampled sound that is ringing, and of the live input, onto the four buses the kit's render takes */
static void smp_render(const bb_inst *m, const float *in, unsigned frames)
{
    const float u = 1.0f / 127.0f, in_dry = (float)in_set[0] * u, in_delay = (float)in_set[1] * u, in_spring = (float)in_set[2] * u, in_phase = (float)in_set[3] * u;
    for (unsigned i = 0; i < frames; i++) {
        float x = in ? in[i] : 0.0f;
        bus_dry[i] = x * in_dry; bus_delay[i] = x * in_delay; bus_spring[i] = x * in_spring; bus_phase[i] = x * in_phase;
    }
    for (unsigned s = 0; s < BB_SOUNDS; s++) {
        smp_voice *v = &smp_v[s]; unsigned lane = bb_sound_pad(s), len = smp_len[s];
        if (!v->on) continue;
        if (trim_hi[s]) len = len * trim_hi[s] / 1024u;
        float d = (float)m->fx[lane][BB_FX_DELAY] * u, sp = (float)m->fx[lane][BB_FX_SPRING] * u, ph = (float)m->fx[lane][BB_FX_PHASE] * u;
        for (unsigned i = 0; i < frames; i++) {
            unsigned k = (unsigned)v->at;
            if (k + 1u >= len) { v->on = 0; break; }
            float f = v->at - (float)k, x = ((float)smp[s][k] * (1.0f - f) + (float)smp[s][k + 1u] * f) * (1.0f / 32768.0f) * v->gain * v->level;
            bus_dry[i] += x; bus_delay[i] += x * d; bus_spring[i] += x * sp; bus_phase[i] += x * ph;
            v->at += v->step; v->level *= v->fall;
        }
    }
}
/* the control flow: a finished recording is kept by the host; at start they are read back */
static char smp_name[8] = "smp-00";
static const char *smp_file(unsigned s) { smp_name[4] = (char)('0' + s / 10u); smp_name[5] = (char)('0' + s % 10u); return smp_name; }
/* Read one stable generation. A concurrent retake or failed write stays pending. */
static void smp_keep(int saving)
{
    /* One immediate retry, then leave a persistent failure for explicit SAVE
     * or the next take. Do not hammer a full host store at display rate. */
    static uint32_t failed[BB_SOUNDS];
    static uint8_t attempts[BB_SOUNDS];
    static uint8_t file[8 + SMP_MAX * 2];
    for (unsigned s = 0; s < BB_SOUNDS; s++) {
        uint32_t v = smp_version[s];
        if ((v & 1u) || v == smp_saved[s]) continue;
        if (failed[s] != v) { failed[s] = v; attempts[s] = 0; }
        if (!saving && attempts[s] >= 2) continue;
        uint32_t len = smp_len[s];
        if (len > SMP_MAX) continue;
        uint32_t r = smp_rate[s];
        memcpy(file, &len, 4); memcpy(file + 4, &r, 4);
        for (unsigned i = 0; i < len; i++) {
            int16_t x = __atomic_load_n(&smp[s][i], __ATOMIC_RELAXED);
            memcpy(file + 8 + 2 * i, &x, 2);
        }
        VIBE_ACQUIRE();
        if (smp_version[s] != v) continue;
        if (!len) vibe_store_delete(smp_file(s));
        else if (vibe_store_write(smp_file(s), file, (int)(8u + len * 2u)) != 0) {
            if (attempts[s] < 2) attempts[s]++;
            continue;
        }
        smp_saved[s] = v;
    }
}
static void smp_load(void)
{
    for (unsigned s = 0; s < BB_SOUNDS; s++) {
        uint32_t head[2];
        if (vibe_store_read_at(smp_file(s), 0, head, 8) != 8 || !head[0] || head[0] > SMP_MAX || head[1] < 8000u || head[1] > 384000u) continue;
        if (vibe_store_read_at(smp_file(s), 8, smp[s], (int)(head[0] * 2u)) != (int)(head[0] * 2u)) continue;
        smp_rate[s] = head[1]; smp_len[s] = head[0];
    }
}
