/* SPDX-License-Identifier: GPL-3.0-only */
/* The VIBE's own: a sound can be a recording of the audio input in place of its drum. Up to 96000 frames, taken while
 * REC is held on the input page, starting at the first sound that arrives. A sampled sound is struck by the same
 * steps, pads and keys; PITCH is its speed, DECAY its length, and it goes to the effects by the sound's own amounts.
 * The FM-1's instrument is synthesis only and knows nothing of this: it lives beside it. Included by main.c only. */
#include "../../vendor/x0x/fastmath.h"
enum { SMP_MAX = 96000 };
static _Atomic unsigned trim_lo[BB_SOUNDS], trim_hi[BB_SOUNDS];
static int16_t smp[BB_SOUNDS][SMP_MAX];
static _Atomic uint32_t smp_len[BB_SOUNDS], smp_rate[BB_SOUNDS];     /* written by the audio flow (and at start, before it runs) */
/* A folder sample borrows pitch and decay. Remember the underlying drum
 * across a restart, but never put old settings onto a different kit or engine.
 * High to low: present (1), kit (8), engine (9), decay (7), pitch (7). */
static _Atomic uint32_t kit_was[BB_SOUNDS];
static uint32_t kit_drum_id(const bb_pad *p)
{
    return (1u << 17) | ((uint32_t)machine.kit << 9) | p->engine;
}
/* Audio alone publishes slot generations. Odd while replacing PCM, even once
 * stable. The panel keeps one acknowledgement per sound, never a global gate. */
static _Atomic uint32_t smp_version[BB_SOUNDS];
/* Manual takes and erases outrank earlier files still in the host FIFO.
 * Successive file imports do not cancel one another. */
static _Atomic uint32_t smp_edit[BB_SOUNDS];
static uint32_t smp_saved[BB_SOUNDS], saved_range[BB_SOUNDS], saved_prior[BB_SOUNDS];
/* The host writes PCM and its non-destructive cut together. Preserve the
 * original file byte for byte at full range. Older readers stop after PCM. */
static uint32_t smp_range(unsigned s)
{
    unsigned lo = trim_lo[s], hi = trim_hi[s];
    /* Zero and 1024 both play to the end. Returning OUT to the edge
     * must not dirty an otherwise unchanged recording. */
    return lo | ((hi == 1024 ? 0u : hi) << 16);
}
static _Atomic uint8_t rec_live;      /* 1 + the sound being recorded */
/* Publish once per block. The displays never read the audio cursor. */
static _Atomic uint32_t rec_frames;
static uint32_t rec_at; static int rec_on, rec_heard; static unsigned rec_slot;      /* the audio flow's alone: the slot is fixed when a recording starts */
/* Only the armed input needs history. Retain at most 1.33 ms (128
 * frames at 96 kHz). Do not touch the old take until the trigger fires. */
enum { PRE_FRAMES = 128 };
static int16_t pre_pcm[PRE_FRAMES];
static unsigned pre_next, pre_used, floor_frames;
static int floor_now, floor_prev, floor_older;
static void smp_reset_lead(void)
{
    pre_next = pre_used = floor_frames = 0;
    floor_older = floor_prev = -1;
    floor_now = 0;
}
/* Only measure frames as they leave the ring. Counting the onset itself
 * as background would erase exactly the quiet attack we are saving.
 * A 20 ms window includes a full cycle of both 50 and 60 Hz hum. */
static void smp_background(int sample)
{
    int magnitude = sample < 0 ? -sample : sample;
    if (magnitude > floor_now) floor_now = magnitude;
    if (++floor_frames >= rate / 50u) {
        floor_older = floor_prev;
        floor_prev = floor_now;
        floor_now = 0;
        floor_frames = 0;
    }
}
static void smp_lead(unsigned s)
{
    unsigned limit=(rate+375u)/750u;
    if(limit>pre_used)limit=pre_used;
    /* A soft shaker can rise for several milliseconds before triggering.
     * Once armed long enough, use the quieter of two complete background
     * windows so the attack itself does not set its own noise floor. */
    int threshold = floor_prev < 0 ? floor_now : floor_prev;
    if (floor_older >= 0 && floor_older < threshold) threshold = floor_older;
    threshold += threshold / 16;
    if (threshold < 32) threshold = 32;
    /* Bridge up to a quarter millisecond below the floor. A longer
     * gap separates an earlier sound from the current hit. */
    unsigned n=0, gap=0, quiet=1u+rate/4000u;
    for(unsigned i=1;i<=limit;i++){
        int v=pre_pcm[(pre_next-i)&(PRE_FRAMES-1)];
        if(v>threshold || v< -threshold){n=i;gap=0;}
        else if(++gap>=quiet)break;
    }
    for(unsigned i=0;i<n;i++){
        int v=pre_pcm[(pre_next-n+i)&(PRE_FRAMES-1)];
        if(i<8 && n>=8)v=v*(int)i/8;
        __atomic_store_n(&smp[s][rec_at++],(int16_t)v,__ATOMIC_RELAXED);
    }
}
/* Keep fractional source position accurate across long cross-rate playback. */
typedef struct { double at; float step, gain, fall, level; unsigned end; uint8_t on; } smp_voice;
static smp_voice smp_v[BB_SOUNDS];
static float bus_dry[256], bus_delay[256], bus_spring[256], bus_phase[256];

static void smp_finish(void)
{
    unsigned s = rec_slot;
    if (rec_at) {
        layer_reset(s);
        for (unsigned i = 0; i < 256 && i < rec_at; i++) {
            int16_t *p = &smp[s][rec_at - 1 - i];
            int x = __atomic_load_n(p, __ATOMIC_RELAXED);
            __atomic_store_n(p, (int16_t)(x * (int)i / 256), __ATOMIC_RELAXED);
        }
        trim_lo[s] = trim_hi[s] = 0; smp_rate[s] = rate; smp_len[s] = rec_at;
        smp_edit[s]++; smp_version[s]++;
    }
    rec_on = 0; rec_live = 0;
}
/* Keep the previous recording until the new take actually crosses threshold. */
static void smp_ask(unsigned sound, int start)
{
    if (!start) { if (rec_on) smp_finish(); return; }
    if (rec_on || sound >= BB_SOUNDS) return;
    rec_slot = sound; rec_on = 1; rec_heard = 0; rec_at = 0; smp_reset_lead();
    rec_frames = 0; rec_live = (uint8_t)(sound + 1);
}
static void smp_clear(unsigned sound)
{
    if (sound >= BB_SOUNDS) return;
    if (smp_len[sound]) layer_reset(sound);
    if (rec_on && rec_slot == sound) { rec_on = 0; rec_live = 0; }
    if (!(smp_version[sound] & 1u)) smp_version[sound]++;
    smp_len[sound] = 0; smp_v[sound].on = 0;
    trim_lo[sound] = trim_hi[sound] = 0;
    smp_edit[sound]++; smp_version[sound]++;
}
/* the audio flow: these frames of the input, kept if a recording is on */
static void smp_record(const float *in, unsigned frames)
{
    unsigned s = rec_slot;
    if (!rec_on) return;
    if (!in) { smp_reset_lead(); return; }
    for (unsigned i = 0; i < frames && rec_at < SMP_MAX; i++) {
        float x = in[i];
        if (x != x) x = 0;   /* never convert a missing input sample to an integer */
        int16_t pcm = (int16_t)((x > 1.0f ? 1.0f : x < -1.0f ? -1.0f : x) * 32767.0f);
        if (!rec_heard) {
            if (!(x > 0.02f || x < -0.02f)) {
                if (pre_used == PRE_FRAMES) smp_background(pre_pcm[pre_next]);
                pre_pcm[pre_next] = pcm;
                pre_next = (pre_next + 1u) & (PRE_FRAMES - 1);
                if (pre_used < PRE_FRAMES) pre_used++;
                continue;
            }
            rec_heard = 1; smp_version[s]++; smp_len[s] = 0; smp_v[s].on = 0;
            smp_lead(s);
        }
        __atomic_store_n(&smp[s][rec_at++],pcm,__ATOMIC_RELAXED);
    }
    if (rec_at >= SMP_MAX) smp_finish();
    else rec_frames = rec_at;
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
    if(!vel) vel=h->accent?127:100; /* zero means default strike */
    /* Both boundaries belong to this strike. Trim or reset prepares the
     * next one. Clear and retake explicitly silence the old voice. */
    unsigned len = smp_len[s], hi = trim_hi[s];
    v->end = hi ? len * hi / 1024u : len;
    v->at = (double)(trim_lo[s] * len / 1024u); v->on = 1; v->level = 1.0f;
    unsigned pitch = bb_inst_hit_pitch(m,h), ready = smp_prepared;
    float ratio = pitch < ready ? smp_ratio[pitch] : pitch_ratio(pitch);
    v->step = ratio * (float)smp_rate[s] / (float)rate;
    v->gain = (float)vel * (1.0f / 127.0f) * (float)p->volume * (1.0f / 100.0f);
    /* Match the synth kit volume at note-on, before stem and FX routing. */
    if (m->volume != 100) v->gain *= (float)m->volume * (1.0f / 100.0f);
    v->fall = decay < ready ? smp_decay[decay] : decay_factor(decay);
    if (s == 4 && smp_v[5].on && smp_v[5].fall > 0.995f) smp_v[5].fall = 0.995f;   /* a closed hat closes a sampled open one */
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
        smp_voice *v = &smp_v[s];
        if (!v->on) continue;
        unsigned lane = bb_sound_pad(s), len = v->end;
        float d = (float)m->fx[lane][BB_FX_DELAY] * u, sp = (float)m->fx[lane][BB_FX_SPRING] * u, ph = (float)m->fx[lane][BB_FX_PHASE] * u;
        for (unsigned i = 0; i < frames; i++) {
            unsigned k = (unsigned)v->at;
            float sample;
            if (k + 1u < len) {
                float f = (float)(v->at - (double)k);
                sample = (float)smp[s][k] * (1.0f - f) + (float)smp[s][k + 1u] * f;
            } else {
                /* The last frame owns its interval. Never read the next slice. */
                if (k >= len) { v->on = 0; break; }
                sample = (float)smp[s][k];
            }
            float x = sample * (1.0f / 32768.0f) * v->gain * v->level;
            bus_dry[i] += x; bus_delay[i] += x * d; bus_spring[i] += x * sp; bus_phase[i] += x * ph;
            if (bb_stems_on && bb_stems_pos + i < BB_STEMS_FRAMES) bb_stems[lane][bb_stems_pos + i] += x;   /* and on the sound's own output (outs.h) */
            v->at += v->step; v->level *= v->fall;
        }
    }
}
/* the control flow: a finished recording is kept by the host; at start they are read back */
static char smp_name[8] = "smp-00";
static const char *smp_file(unsigned s) { smp_name[4] = (char)('0' + s / 10u); smp_name[5] = (char)('0' + s % 10u); return smp_name; }
/* Read one stable generation. A concurrent retake or failed write stays pending. */
static unsigned sample_refused;
/* Unlike a replacement, an erased take has no REC1 tail to invalidate
 * the old layers. Journal just the affected drums before removing PCM.
 * An intact file wins, and the next accepted set changes the checksum. */
static unsigned erase_mask;
static int mark_erase(unsigned s,const char *name)
{
    /* A retake can reach disk before its set. Deleting the PCM also
     * deletes REC1, so carry its pending layer reset into DEL1 first. */
    if((!(take_resets&(1u<<s)) && !saved_layers[s] && !saved_layers[s+BB_SOUNDS]) ||
        (erase_mask&(1u<<s)) || vibe_store_size(name)<0)return 0;
    uint8_t marker[12]="DEL1";
    unsigned mask=erase_mask|(1u<<s);
    bb_put32(marker+4,mask);
    bb_put32(marker+8,bb_crc32_more(saved_mix_crc,marker,8));
    if(vibe_store_write("cleared",marker,sizeof marker)!=0)return 1;
    erase_mask=mask;
    return 0;
}
static void smp_keep(int saving)
{
    static uint32_t seen[BB_SOUNDS], range[BB_SOUNDS];
    static uint8_t wait[BB_SOUNDS], failed[BB_SOUNDS];
    static uint8_t file[8 + SMP_MAX * 2 + 20];
    int metadata_written = 0;
    for (unsigned s = 0; s < BB_SOUNDS; s++) {
        uint32_t v = smp_version[s];
        if (v & 1u) continue;
        uint32_t len = smp_len[s], cut = len ? smp_range(s) : 0;
        if (len > SMP_MAX || smp_version[s] != v) continue;
        if (seen[s] != v || range[s] != cut) {
            seen[s] = v; range[s] = cut; failed[s] = 0;
            /* Do not rewrite up to 192 KB per drag frame. New takes and
             * erasures still go straight through, as does explicit SAVE. */
            wait[s] = v == smp_saved[s] ? 30 : 0;
        }
        /* A kit switch can retire KIT1 without changing PCM or trim.
         * Keep that metadata dirty until the host accepts the replacement. */
        uint32_t prior = kit_was[s];
        int metadata_only = v == smp_saved[s] && cut == saved_range[s];
        if (metadata_only && prior == saved_prior[s]) { sample_refused &= ~(1u<<s); continue; }
        if (!saving && wait[s]) { wait[s]--; continue; }
        /* At most one background retirement per draw. Never delay new
         * audio, an erase, or the host's explicit project save. */
        if (!saving && metadata_only) {
            if (metadata_written) continue;
            metadata_written = 1;
        }
        uint32_t r = smp_rate[s];
        memcpy(file, &len, 4); memcpy(file + 4, &r, 4);
        for (unsigned i = 0; i < len; i++) {
            int16_t x = __atomic_load_n(&smp[s][i], __ATOMIC_RELAXED);
            memcpy(file + 8 + 2 * i, &x, 2);
        }
        unsigned bytes = 8u + len * 2u;
        /* Recorded or imported PCM may reach disk before its set. Bind the layer reset to
         * that older mix only, including through trims or another take.
         * REC1 carries the cut and borrowed controls alongside the guard. */
        int reset=(take_resets&(1u<<s)) || (v && v!=smp_saved[s] &&
                   (saved_layers[s] || saved_layers[s+BB_SOUNDS]));
        if (reset && len) {
            uint8_t *t=file+bytes;
            memcpy(t,"REC1",4);
            bb_put32(t+4,cut); bb_put32(t+8,prior);
            bb_put32(t+12,saved_mix_crc);
            bb_put32(t+16,bb_crc32_more(s,t,16));
            bytes+=20;
        } else if (prior) {
            memcpy(file + bytes, "KIT1", 4);
            memcpy(file + bytes + 4, &cut, 4);
            memcpy(file + bytes + 8, &prior, 4);
            bytes += 12;
        } else if (cut) {
            memcpy(file + bytes, "TRM1", 4);
            memcpy(file + bytes + 4, &cut, 4);
            bytes += 8;
        }
        VIBE_ACQUIRE();
        if (smp_version[s] != v || kit_was[s] != prior || (len && smp_range(s) != cut)) continue;
        const char *name = smp_file(s);
        int error = len ? vibe_store_write(name, file, (int)bytes)
                        : mark_erase(s,name) || (vibe_store_delete(name) != 0 && vibe_store_size(name) >= 0);
        if (error) {
            /* Retry once immediately, then at most once per 90 draws. */
            wait[s] = failed[s] ? 89 : 0;
            failed[s] = 1; sample_refused |= 1u<<s;
            continue;
        }
        if(reset && len){
            take_resets|=1u<<s;
            saved_layers[s]=saved_layers[s+BB_SOUNDS]=0;
        }
        sample_refused &= ~(1u<<s);
        smp_saved[s] = v; saved_range[s] = cut; saved_prior[s] = prior;
    }
}
static void smp_load(void)
{
    uint8_t marker[12];
    erase_mask=0;
    if(saved_mix_crc && vibe_store_read("cleared",marker,sizeof marker)==sizeof marker &&
       !memcmp(marker,"DEL1",4) && bb_get32(marker+8)==bb_crc32_more(saved_mix_crc,marker,8))
        erase_mask=bb_get32(marker+4);
    for (unsigned s = 0; s < BB_SOUNDS; s++) {
        if((erase_mask&(1u<<s)) && vibe_store_size(smp_file(s))<0)take_resets|=1u<<s;
        uint32_t head[2];
        if (vibe_store_read_at(smp_file(s), 0, head, 8) != 8 || !head[0] || head[0] > SMP_MAX || head[1] < 8000u || head[1] > 384000u) continue;
        /* The SDK uses the first four destination bytes for the offset.
         * For one frame, include the final two header bytes in the read. */
        if (head[0] == 1u) {
            uint8_t tiny[4];
            if (vibe_store_read_at(smp_file(s), 6, tiny, 4) != 4) continue;
            memcpy(smp[s], tiny + 2, 2);
        } else if (vibe_store_read_at(smp_file(s), 8, smp[s], (int)(head[0] * 2u)) != (int)(head[0] * 2u)) continue;
        uint8_t tail[20];
        int end = (int)(8u + head[0] * 2u);
        int extra = vibe_store_size(smp_file(s)) - end;
        int rec=extra==20;
        if ((extra == 8 || extra == 12 || rec) &&
            vibe_store_read_at(smp_file(s), end, tail, extra) == extra &&
            !memcmp(tail, rec ? "REC1" : extra == 8 ? "TRM1" : "KIT1", 4) &&
            (!rec || bb_get32(tail+16)==bb_crc32_more(s,tail,16))) {
            if(rec && bb_get32(tail+12)==saved_mix_crc)take_resets|=1u<<s;
            if (extra >= 12) {
                uint32_t prior;
                memcpy(&prior, tail + 8, 4);
                saved_prior[s] = prior;
                if ((prior >> 14) == kit_drum_id(&machine.pad[bb_sound_pad(s)])) kit_was[s] = prior;
            }
            uint32_t cut;
            memcpy(&cut, tail + 4, 4);
            unsigned lo = cut & 65535u, hi = cut >> 16;
            if (hi <= 1024 && lo + 8 <= (hi ? hi : 1024)) {
                trim_lo[s] = lo; trim_hi[s] = hi; saved_range[s] = smp_range(s);
            }
        }
        smp_rate[s] = head[1]; smp_len[s] = head[0];
    }
}
