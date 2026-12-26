/* SPDX-License-Identifier: GPL-3.0-only */
#include "bb_smp.h"
#include <string.h>

#define BB_SMP_GAIN 0.8f

static uint32_t u32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static uint32_t crc_add(uint32_t c, const uint8_t *p, size_t n)
{
    while (n--) { c ^= *p++; for (unsigned b = 0; b < 8; b++) c = (c >> 1) ^ ((0u - (c & 1u)) & 0xEDB88320u); }
    return c;
}
static uint32_t crc(const uint8_t *p, size_t n) { return ~crc_add(0xFFFFFFFFu, p, n); }

/* one machine: sixteen notes, sixteen choke groups, then an FSMP file (32 of header, sixteen zones of 28, the
 * sound from 512) */
static int machine(const uint8_t *p, size_t bytes, bb_smp_zone *out, unsigned *count)
{
    if (bytes < 32u + 512u) return 0;
    const uint8_t *map = p, *choke = p + 16, *f = p + 32; size_t fb = bytes - 32u;
    unsigned n = f[6];
    if (u32(f) != 0x504D5346u || f[4] != 1 || f[5] != 0 || !n || n > BB_SMP_ZONES || f[7]) return 0;
    uint32_t data = u32(f + 16);
    if (data != fb - 512u || u32(f + 20) != crc(f + 512, data)) return 0;
    uint32_t end = 0;
    for (unsigned i = 0; i < n; i++) {
        const uint8_t *z = f + 32 + 28u * i;
        uint32_t off = u32(z), frames = u32(z + 4), rate = u32(z + 16);
        if (off != end || !frames || frames > 162816u || !rate || rate > 262144u) return 0;
        if (u32(z + 8) != 0 || u32(z + 12) != frames - 1u || z[22] || z[23] || z[24] || z[27]) return 0;   /* a one-shot from the decoder's rest */
        end += (frames + 1u) / 2u;
        if (end > data || map[i] > 127u) return 0;
        for (unsigned k = 0; k < i; k++) if (map[k] == map[i]) return 0;
        out[i] = (bb_smp_zone){f + 512 + off, frames, rate, map[i], choke[i]};
    }
    if (end != data) return 0;
    *count = n;
    return 1;
}

int bb_smp_open(bb_smp_lib *lib, const uint8_t *p, size_t length)
{
    memset(lib, 0, sizeof *lib);
    if (!p || length < 800u) return 0;
    if (u32(p) != 0x4B534242u || p[4] != 1 || p[5] || !p[6] || p[6] > BB_SMP_KITS || p[7]) return 0;
    uint32_t total = u32(p + 8);
    if (total < 800u || total > BB_SMP_LIMIT || total > length) return 0;
    if (u32(p + 16) != ~crc_add(crc_add(0xFFFFFFFFu, p, 16), p + 20, 236)) return 0;
    if (u32(p + 12) != crc(p + 256, total - 256u)) return 0;
    uint32_t at = 256; unsigned n = p[6];
    for (unsigned i = 0; i < n; i++) {
        const uint8_t *e = p + 32 + 28u * i;
        uint32_t off = u32(e), len = u32(e + 4);
        if (off != at || len < 544u || len > total - off || u32(e + 8) != crc(p + off, len)) { memset(lib, 0, sizeof *lib); return 0; }
        unsigned count = 0;
        if (!machine(p + off, len, lib->zone[i], &count)) { memset(lib, 0, sizeof *lib); return 0; }
        lib->count[i] = (uint8_t)count;
        memcpy(lib->name[i], e + 12, 11); lib->name[i][11] = 0;
        at += len;
    }
    if (at != total) { memset(lib, 0, sizeof *lib); return 0; }
    lib->entries = (uint8_t)n;
    lib->kits = (uint8_t)(n && !memcmp(lib->name[n - 1u], "BB AUX", 7) ? n - 1u : n);
    return 1;
}

const char *bb_smp_name(const bb_smp_lib *lib, unsigned kit) { return lib && kit < lib->kits ? lib->name[kit] : ""; }

static const bb_smp_zone *note_of(const bb_smp_lib *lib, unsigned kit, unsigned note)
{
    for (unsigned i = 0; i < lib->count[kit]; i++) if (lib->zone[kit][i].note == note) return &lib->zone[kit][i];
    return 0;
}

const bb_smp_zone *bb_smp_for(const bb_smp_lib *lib, unsigned kit, unsigned lane)
{
    /* a lane's own note, then the nearest drum of its kind the machines have under another */
    static const uint8_t OR[][4] = {
        {35, 36, 0, 0}, {37, 37, 75, 0}, {40, 38, 0, 0}, {41, 45, 47, 0}, {43, 45, 47, 0}, {44, 42, 0, 0},
        {45, 47, 45, 0}, {47, 47, 45, 50}, {48, 50, 47, 45}, {50, 50, 47, 45}, {51, 51, 49, 0}, {52, 49, 0, 0},
        {53, 56, 75, 0}, {54, 70, 0, 0}, {55, 49, 0, 0},
    };
    if (!lib || kit >= lib->kits) return 0;
    unsigned note = 29u + lane;
    const bb_smp_zone *z;
    /* three toms on three keys: the low key the low tom, the middle the middle one where the machine has three */
    for (unsigned i = 0; i < sizeof OR / sizeof OR[0]; i++) if (OR[i][0] == note) {
        for (unsigned k = 1; k < 4 && OR[i][k]; k++) if ((z = note_of(lib, kit, OR[i][k])) != 0) return z;
        return 0;
    }
    return note_of(lib, kit, note);
}

void bb_smp_init(bb_smp *s, const bb_smp_lib *lib, unsigned rate_hz) { memset(s, 0, sizeof *s); s->lib = lib; s->out_rate = rate_hz ? rate_hz : 44100u; }
void bb_smp_shorten(bb_smp *s, float seconds)
{
    bb_smp_voice *v = &s->voice[s->last < BB_SMP_VOICES ? s->last : 0];
    if (!v->active || seconds <= 0.0f) return;
    /* 60 dB is 6.908 nepers; for a fall that slow a frame, 1 - x is e^-x to within a part in a million */
    float x = 6.908f / (seconds * (float)s->out_rate);
    v->fade = x < 0.5f ? 1.0f - x : 0.5f;
}
void bb_smp_stop(bb_smp *s) { for (unsigned i = 0; i < BB_SMP_VOICES; i++) s->voice[i].active = 0; }
unsigned bb_smp_sounding(const bb_smp *s) { unsigned n = 0; for (unsigned i = 0; i < BB_SMP_VOICES; i++) n += s->voice[i].active; return n; }

int bb_smp_play(bb_smp *s, unsigned kit, unsigned lane, float level, float pitch)
{
    const bb_smp_zone *z = bb_smp_for(s->lib, kit, lane);
    if (!z) return 0;
    bb_smp_voice *v = 0;
    for (unsigned i = 0; i < BB_SMP_VOICES; i++) {
        bb_smp_voice *w = &s->voice[i];
        if (w->active && (w->lane == lane || (z->choke && w->choke == z->choke))) { w->active = 0; }
    }
    for (unsigned i = 0; i < BB_SMP_VOICES && !v; i++) if (!s->voice[i].active) v = &s->voice[i];
    if (!v) { v = &s->voice[0]; for (unsigned i = 1; i < BB_SMP_VOICES; i++) if ((int32_t)(s->voice[i].born - v->born) < 0) v = &s->voice[i]; }
    memset(v, 0, sizeof *v);
    v->data = z->data; v->frames = z->frames;
    v->rate = s->out_rate == 44100u ? z->rate : (uint32_t)((uint64_t)z->rate * 44100u / s->out_rate);
    if (pitch != 1.0f) { float r = (float)v->rate * (pitch < 0.25f ? 0.25f : pitch > 4.0f ? 4.0f : pitch); v->rate = r < 1.0f ? 1u : r > 262144.0f ? 262144u : (uint32_t)r; }
    v->gain = level * BB_SMP_GAIN * (1.0f / 32768.0f); v->choke = z->choke; v->lane = (uint8_t)lane; v->group = (uint8_t)bb_smp_group_of(z->note); v->born = s->clock++; v->active = 1;
    v->fade = 1.0f; s->last = (uint8_t)(v - s->voice);
    return 1;
}

static const int16_t STEP[89] = {
    7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97,
    107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796,
    876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428,
    4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350,
    22385, 24623, 27086, 29794, 32767};
static const int8_t MOVE[8] = {-1, -1, -1, -1, 2, 4, 6, 8};

static int32_t decode(bb_smp_voice *v)
{
    uint32_t p = v->pos++, byte = v->data[p >> 1], code = p & 1u ? byte >> 4 : byte & 15u;   /* low nibble first */
    int32_t step = STEP[v->index], d = step >> 3;
    if (code & 4u) d += step;
    if (code & 2u) d += step >> 1;
    if (code & 1u) d += step >> 2;
    int32_t x = v->predictor + (code & 8u ? -d : d);
    v->predictor = x < -32768 ? -32768 : x > 32767 ? 32767 : x;
    int32_t i = v->index + MOVE[code & 7u];
    v->index = i < 0 ? 0 : i > 88 ? 88 : i;
    return v->predictor;
}

/* one output frame: the sound at its own rate, a straight line between its samples */
static float tick(bb_smp_voice *v)
{
    if (!v->pos) v->current = decode(v);
    uint32_t f = v->fraction + v->rate;
    while (f >= 65536u) {
        f -= 65536u; v->previous = v->current;
        if (v->pos >= v->frames) { v->current = 0; v->active = 0; break; }
        v->current = decode(v);
    }
    if (f >= 65536u) f = 65535u;
    v->fraction = f;
    return (float)v->previous + (float)(v->current - v->previous) * ((float)f * (1.0f / 65536.0f));
}

/* by what the sound is, whatever key plays it: a tom key that falls back to another tom is still a tom */
unsigned bb_smp_group_of(unsigned note)
{
    return note == 35u || note == 36u ? 0u
         : note == 37u || note == 38u || note == 39u || note == 40u ? 1u
         : note == 42u || note == 44u || note == 46u || note == 49u || note == 51u || note == 52u || note == 55u || note == 57u || note == 59u ? 2u : 3u;
}
void bb_smp_into_groups(bb_smp *s, float *left, float *right, unsigned frames, float gain, float *const *group)
{
    for (unsigned k = 0; k < BB_SMP_VOICES; k++) {
        bb_smp_voice *v = &s->voice[k];
        if (!v->active) continue;
        float *own = group ? group[v->group & 3u] : 0;
        if (v->fade == 1.0f) {
            float g = v->gain * gain;
            for (unsigned i = 0; i < frames && v->active; i++) { float x = tick(v) * g; left[i] += x; right[i] += x; if (own) own[i] += x; }
        } else {
            for (unsigned i = 0; i < frames && v->active; i++) { float x = tick(v) * v->gain * gain; v->gain *= v->fade; left[i] += x; right[i] += x; if (own) own[i] += x; }
            if (v->gain < 1.0e-9f && v->gain > -1.0e-9f) v->active = 0;      /* 100 dB down: gone */
        }
    }
}
void bb_smp_into(bb_smp *s, float *left, float *right, unsigned frames, float gain) { bb_smp_into_groups(s, left, right, frames, gain, 0); }
