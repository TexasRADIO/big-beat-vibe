/* SPDX-License-Identifier: GPL-3.0-only */
#include "bb_bass.h"
#include <string.h>

#define BB_BASS_GAIN 0.7f   /* with the 808 kit and a resonant accented line the sum stood 3.3 dB over full scale at 1 */

static const uint8_t POT[8] = {0xFF /* PITCH is the note */, BASS303_DECAY, BASS303_CUTOFF, BASS303_RESO,
                               BASS303_ENVMOD, BASS303_ACCENT, BASS303_WAVE, BASS303_DRIVE};

void bb_bass_init(bb_bass *b)
{
    memset(b, 0, sizeof *b);
    bass303_init(&b->synth);
    memset(b->set, 0xFF, sizeof b->set);
    b->global_volume = 100;
    b->volume = 0xFF; memset(b->own, 0xFF, sizeof b->own);
    bass303_set(&b->synth, BASS303_DRVTYPE, BASS303_DRV_SOFT);
}

/* the lane's knobs to the voice, only those that moved (bass303_set works out coefficients); where the sounding
 * step has a value of its own, that */
static void knobs(bb_bass *b, const bb_inst *m)
{
    const bb_pad *s = &m->pad[BB_BASS_LANE];
    for (unsigned i = 1; i < 8; i++) {
        uint8_t v = i < 4 ? (b->own[i] != 0xFF ? b->own[i] : s->param[i]) : s->more[i - 4];
        if (v == b->set[i]) continue;
        b->set[i] = v;
        bass303_set(&b->synth, POT[i], POT[i] == BASS303_WAVE ? (v >= 64) : v);
    }
    uint8_t volume = b->own[0] != 0xFF ? b->own[0] : s->volume;
    if (volume != b->volume) { b->volume = volume; bass303_set(&b->synth, BASS303_VOLUME, volume); }
}

void bb_bass_hit(bb_bass *b, const bb_inst *m, const bb_hit *h, unsigned rate_hz)
{
    if (h->lane != BB_BASS_LANE) return;
    b->global_volume = m->volume;
    for (unsigned i = 1; i < 4; i++) { unsigned v = bb_inst_hit_param(m, h, i); b->own[i] = v == m->pad[BB_BASS_LANE].param[i] ? 0xFF : (uint8_t)v; }
    /* how hard: a soft, ghost or exactly played step by its
     * velocity against an ordinary step's 100, at 0.47 dB a point of the volume (ghost: about 10 dB down) */
    int level = m->pad[BB_BASS_LANE].volume;
    unsigned velocity = bb_inst_hit_velocity(m, h);
    if (velocity && level) level += ((int)velocity - 100) * 35 / 100;   /* a lane turned right down stays there, however hard the step */
    level = level < 0 ? 0 : level > 127 ? 127 : level;
    b->own[0] = level == m->pad[BB_BASS_LANE].volume ? 0xFF : (uint8_t)level;
    knobs(b, m);
    int note = BB_BASS_C2 + (int)bb_inst_hit_param(m, h, BB_PARAM_PITCH) - 64;
    note = note < 12 ? 12 : note > 84 ? 84 : note;
    bass303_note_on(&b->synth, note, h->accent != 0, b->sliding);
    b->sliding = h->slide != 0;
    /* a note is held for a little over half a sixteenth, as a 303's gate is; a sliding one until the next */
    unsigned tempo = m->tempo ? m->tempo : 120u;
    b->gate = b->sliding ? 0u : (uint32_t)(rate_hz * 60u / (tempo * 4u)) * 9u / 16u + 1u;
}

void bb_bass_stop(bb_bass *b)
{
    bass303_note_off(&b->synth);
    b->gate = 0; b->sliding = 0;
}

/* into the drums' own sum, before their output stage: DRIVE and PUNCH work on the two together.
 * Build 19: with delay and spring given, the bass also goes to the echo and the spring by its own two sends (the FX
 * page with the bass chosen), taken where a drum's are: before the output stage. The distortion and the phaser are
 * the drums' own voices' and are not the bass's. */
void bb_bass_into_sends(bb_bass *b, const bb_inst *m, float *left, float *right, float *delay, float *spring, unsigned frames, float gain)
{
    float out[BASS303_MAX_BLOCK];
    knobs(b, m);
    if (!m->running && b->sliding) bb_bass_stop(b);   /* stopped on a sliding step: nothing comes to end it */
    gain *= BB_BASS_GAIN;
    /* Preserve the default arithmetic exactly; scale dry and both sends together. */
    if (b->global_volume != 100) gain *= (float)b->global_volume * (1.0f / 100.0f);
    float to_delay = delay ? gain * (float)m->fx[BB_BASS_LANE][BB_FX_DELAY] * (1.0f / 127.0f) : 0.0f;
    float to_spring = spring ? gain * (float)m->fx[BB_BASS_LANE][BB_FX_SPRING] * (1.0f / 127.0f) : 0.0f;
    while (frames) {
        unsigned n = frames > BASS303_MAX_BLOCK ? BASS303_MAX_BLOCK : frames;
        if (b->gate && b->gate < n) n = b->gate;
#ifdef BB_BASS_RAM
        /* Keep the XIP-to-RAM call indirect on pi32v2, as with FM6_HOT. */
        static void (*volatile render_at)(bass303_t *, float *, int) = bass303_render;
        (*render_at)(&b->synth, out, (int)n);
#else
        bass303_render(&b->synth, out, (int)n);
#endif
        for (unsigned i = 0; i < n; i++) { left[i] += out[i] * gain; right[i] += out[i] * gain; }
        if (to_delay != 0.0f) { for (unsigned i = 0; i < n; i++) delay[i] += out[i] * to_delay; delay += n; }
        if (to_spring != 0.0f) { for (unsigned i = 0; i < n; i++) spring[i] += out[i] * to_spring; spring += n; }
        if (b->gate && (b->gate -= n) == 0u) bass303_note_off(&b->synth);
        left += n; right += n; frames -= n;
    }
}
void bb_bass_into(bb_bass *b, const bb_inst *m, float *left, float *right, unsigned frames, float gain)
{
    bb_bass_into_sends(b, m, left, right, 0, 0, frames, gain);
}

/* on its own, beside whatever is in left and right, kept inside full scale (the tests and tools) */
void bb_bass_render(bb_bass *b, const bb_inst *m, float *left, float *right, unsigned frames)
{
    bb_bass_into(b, m, left, right, frames, 1.0f);
    for (unsigned i = 0; i < frames; i++) {
        left[i] = left[i] > 1.0f ? 1.0f : left[i] < -1.0f ? -1.0f : left[i];
        right[i] = right[i] > 1.0f ? 1.0f : right[i] < -1.0f ? -1.0f : right[i];
    }
}
