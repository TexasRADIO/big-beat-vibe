/* SPDX-License-Identifier: GPL-3.0-only */
#if BB1
#include "bb_bassgen.h"
#include "../voice/bb_scene.h"
#endif
#include "bb_edit.h"
#include "bb_store.h"
#include "bb_patterns.h"
#if BB1
#include "../voice/bb_pads.h"
#endif
#include <string.h>
#include "bb_crc.h"

static const uint8_t SIGN[3] = {0x7D, 0x42, 0x37};
#define crc32 bb_crc32
/* a number as 7-bit bytes, lowest first */
static unsigned put(uint8_t *o, uint32_t v, unsigned bytes) { for (unsigned i = 0; i < bytes; i++, v >>= 7) o[i] = (uint8_t)(v & 0x7Fu); return bytes; }
static uint32_t get(const uint8_t *p, unsigned bytes) { uint32_t v = 0; for (unsigned i = bytes; i-- > 0;) v = v << 7 | p[i]; return v; }
/* eight-bit bytes as seven-bit ones: seven in, eight out, the high bits first in a byte of their own */
static unsigned pack7(const uint8_t *in, unsigned n, uint8_t *out)
{
    unsigned o = 0;
    for (unsigned at = 0; at < n; at += 7u) {
        unsigned k = n - at > 7u ? 7u : n - at; uint8_t high = 0;
        for (unsigned i = 0; i < k; i++) { high |= (uint8_t)((in[at + i] >> 7) << i); out[o + 1u + i] = in[at + i] & 0x7Fu; }
        out[o] = high; o += k + 1u;
    }
    return o;
}

static const bb_edit_param PARAM[] = {
    {BB_EP_TEMPO, BB_EK_NUMBER, BB_EU_BPM, BB_TEMPO_MIN, BB_TEMPO_MAX, "TEMPO", 120},
    {BB_EP_SWING, BB_EK_NUMBER, 0, 0, 127, "SWING", 0}, {BB_EP_DRIVE, BB_EK_NUMBER, 0, 0, 127, "DRIVE", 64},
    {BB_EP_PUNCH, BB_EK_NUMBER, 0, 0, 127, "PUNCH", 64}, {BB_EP_VOLUME, BB_EK_NUMBER, 0, 0, 127, "VOLUME", 100},
    {BB_EP_VOICES, BB_EK_NUMBER, BB_EU_SOUNDS, 1, BB_PADS, "VOICES", 8},
    {BB_EP_LFO_RATE, BB_EK_NUMBER, 0, 0, 127, "LFO RATE", 40}, {BB_EP_LFO_SHAPE, BB_EK_CHOICE, 0, 0, BB_SHAPES - 1, "LFO SHAPE", 0},
    {BB_EP_ATTACK, BB_EK_NUMBER, 0, 0, 127, "ATTACK", 0}, {BB_EP_DECAY, BB_EK_NUMBER, 0, 0, 127, "DECAY", 64},
    {BB_EP_RANDOM, BB_EK_NUMBER, 0, 0, 127, "RANDOM", 0}, {BB_EP_RELEASE, BB_EK_NUMBER, 0, 0, 127, "RELEASE", 64},
    {BB_EP_QUANTIZE, BB_EK_NUMBER, 0, 0, 127, "QUANTIZE", 127}, {BB_EP_BARS, BB_EK_NUMBER, BB_EU_BARS, 1, BB_BARS, "BARS", 1},
    {BB_EP_FX_TIME, BB_EK_NUMBER, 0, 0, 127, "TIME", 97}, {BB_EP_FX_REPEAT, BB_EK_NUMBER, 0, 0, 127, "REPEAT", 53},
    {BB_EP_FX_SIZE, BB_EK_NUMBER, 0, 0, 127, "SIZE", 64}, {BB_EP_FX_RATE, BB_EK_NUMBER, 0, 0, 127, "RATE", 40},
    {BB_EP_FX_MORE + BB_FXM_DELAY_AGE, BB_EK_NUMBER, 0, 0, 127, "DELAY AGE", 40}, {BB_EP_FX_MORE + BB_FXM_SPRING_DEPTH, BB_EK_NUMBER, 0, 0, 127, "SPRING DEPTH", 64},
    {BB_EP_FX_MORE + BB_FXM_SPRING_SPACE, BB_EK_NUMBER, 0, 0, 127, "SPRING SPACE", 64}, {BB_EP_FX_MORE + BB_FXM_DIST_CLIP, BB_EK_NUMBER, 0, 0, 127, "DIST CLIP", 64},
    {BB_EP_FX_MORE + BB_FXM_DIST_SAT, BB_EK_NUMBER, 0, 0, 127, "DIST SAT", 64}, {BB_EP_FX_MORE + BB_FXM_DIST_AGE, BB_EK_NUMBER, 0, 0, 127, "DIST AGE", 0},
    {BB_EP_FX_MORE + BB_FXM_PHASE_DEPTH, BB_EK_NUMBER, 0, 0, 127, "PHASE DEPTH", 100}, {BB_EP_FX_MORE + BB_FXM_PHASE_FBK, BB_EK_NUMBER, 0, 0, 127, "PHASE FBK", 64},
    {BB_EP_PATTERN, BB_EK_NUMBER, 0, 1, BB_PATTERNS, "PATTERN", 1}, {BB_EP_PATTERNS, BB_EK_NUMBER, 0, 0, 255, "PATTERNS", 1},
#if defined(BB_PATTERN_POOL) && BB_PATTERN_POOL
    {BB_EP_PATTERNS_HI, BB_EK_NUMBER, 0, 0, 255, "PATTERNS 9-16", 0},
#endif
    {BB_EP_ENGINE, BB_EK_CHOICE, BB_EU_ENGINE, 0, 0, "ENGINE", BB_ED_KIT}, {BB_EP_LEVEL, BB_EK_NUMBER, 0, 0, 127, "LEVEL", 100},
    {BB_EP_KNOB1, BB_EK_NUMBER, 0, 0, 127, "KNOB 1", BB_ED_KIT}, {BB_EP_KNOB2, BB_EK_NUMBER, 0, 0, 127, "KNOB 2", BB_ED_KIT},
    {BB_EP_KNOB3, BB_EK_NUMBER, 0, 0, 127, "KNOB 3", BB_ED_KIT}, {BB_EP_KNOB4, BB_EK_NUMBER, 0, 0, 127, "KNOB 4", BB_ED_KIT},
    {BB_EP_LFO_AMOUNT, BB_EK_NUMBER, 0, 0, 127, "LFO AMOUNT", 0}, {BB_EP_LFO_TO, BB_EK_CHOICE, 0, 0, BB_LFO_ALL - 1, "LFO TO", 0},
    {BB_EP_MIX_DELAY, BB_EK_NUMBER, 0, 0, 127, "DELAY MIX", 0}, {BB_EP_MIX_SPRING, BB_EK_NUMBER, 0, 0, 127, "SPRING MIX", 0},
    {BB_EP_MIX_DIST, BB_EK_NUMBER, 0, 0, 127, "DIST MIX", 0}, {BB_EP_MIX_PHASE, BB_EK_NUMBER, 0, 0, 127, "PHASE MIX", 0},
    {BB_EP_MUTE, BB_EK_SWITCH, 0, 0, 1, "MUTE", 0}, {BB_EP_LENGTH, BB_EK_NUMBER, BB_EU_STEPS, 1, BB_STEPS, "LENGTH", 16},
    {BB_EP_RATE, BB_EK_CHOICE, 0, 0, 4, "STEP RATE", 2},
    {BB_EP_MORE1, BB_EK_NUMBER, 0, 0, 127, "MORE 1", 64}, {BB_EP_MORE2, BB_EK_NUMBER, 0, 0, 127, "MORE 2", 64},
    {BB_EP_MORE3, BB_EK_NUMBER, 0, 0, 127, "MORE 3", 64}, {BB_EP_MORE4, BB_EK_NUMBER, 0, 0, 127, "MORE 4", 64},
    {BB_EP_FOLLOW_AMOUNT, BB_EK_NUMBER, 0, 1, 127, "FOLLOW AMOUNT", 64}, {BB_EP_FOLLOW_TO, BB_EK_CHOICE, 0, 0, BB_LFO_ALL - 1, "FOLLOW TO", 0},
};
unsigned bb_edit_params(void) { return sizeof PARAM / sizeof PARAM[0]; }
const bb_edit_param *bb_edit_param_at(unsigned i) { return i < bb_edit_params() ? &PARAM[i] : 0; }
const char *bb_edit_words(unsigned id)
{
    switch (id) {
    case BB_EP_LFO_SHAPE: return "TRI|SQUARE|RAMP|RANDOM";          /* as ui/bb_view.c draws them */
    case BB_EP_LFO_TO: case BB_EP_FOLLOW_TO: return "PITCH|DECAY|EMPHASIS|LEVEL|MORE 1|MORE 2|MORE 3|MORE 4";   /* EMPHASIS and (Build 120) the MORE: the unit draws the engine's own names */
    case BB_EP_MUTE: return "OFF|ON";
    case BB_EP_RATE: return "x2|TRIPLET|x1|DOTTED|HALF";
    default: return 0;
    }
}
int bb_edit_value(const bb_inst *m, unsigned id, unsigned sound)
{
    if (id < BB_EP_SOUND) {
        if (sound) return -1;
        switch (id) {
        case BB_EP_TEMPO: return m->tempo; case BB_EP_SWING: return m->swing; case BB_EP_DRIVE: return m->drive;
        case BB_EP_PUNCH: return m->punch; case BB_EP_VOLUME: return m->volume; case BB_EP_VOICES: return m->polyphony;
        case BB_EP_LFO_RATE: return m->lfo_rate; case BB_EP_LFO_SHAPE: return m->lfo_shape; case BB_EP_QUANTIZE: return m->quantize;
        case BB_EP_BARS: return m->bars;
        case BB_EP_PATTERN: return (int)(bb_inst_pattern_cued(m) ? bb_inst_pattern_cued(m) : bb_inst_pattern_now(m) + 1u);
        case BB_EP_PATTERNS: return (int)(bb_inst_pattern_used(m) & 255u);
#if defined(BB_PATTERN_POOL) && BB_PATTERN_POOL
        case BB_EP_PATTERNS_HI: return (int)((bb_inst_pattern_used(m) >> 8) & 255u);
#endif
        default:
            if (id >= BB_EP_ATTACK && id <= BB_EP_RELEASE) return m->env[id - BB_EP_ATTACK];
            if (id >= BB_EP_FX_TIME && id <= BB_EP_FX_RATE) return m->fx_set[id - BB_EP_FX_TIME];
            if (id >= BB_EP_FX_MORE && id < BB_EP_FX_MORE + BB_FXM) return m->fx_more[id - BB_EP_FX_MORE];
            return -1;
        }
    }
    if (sound >= BB_PADS) return -1;
    const bb_pad *pad = &m->pad[sound]; const bb_lane *l = &m->pattern.lane[sound];
    switch (id) {
    case BB_EP_ENGINE: return pad->engine; case BB_EP_LEVEL: return pad->volume; case BB_EP_LFO_AMOUNT: return pad->lfo_amount;
    case BB_EP_LFO_TO: return pad->lfo_to; case BB_EP_MUTE: return l->mute ? 1 : 0; case BB_EP_LENGTH: return l->length ? l->length : 16;
    case BB_EP_RATE: return l->rate == BB_RATE_X2 ? 0 : l->rate == BB_RATE_TRIPLET ? 1 : l->rate == BB_RATE_DOTTED ? 3 : l->rate == BB_RATE_HALF ? 4 : 2;
    default:
        if (id >= BB_EP_KNOB1 && id <= BB_EP_KNOB4) return pad->param[id - BB_EP_KNOB1];
        if (id >= BB_EP_MIX_DELAY && id <= BB_EP_MIX_PHASE) return m->fx[sound][id - BB_EP_MIX_DELAY];
        if (id >= BB_EP_MORE1 && id <= BB_EP_MORE4) return pad->more[id - BB_EP_MORE1];
        if (id == BB_EP_FOLLOW_AMOUNT) return pad->follow_amount + 64;
        if (id == BB_EP_FOLLOW_TO) return pad->follow_to;
        return -1;
    }
}

int bb_edit_set(bb_inst *m, unsigned id, unsigned sound, unsigned v)
{
    const bb_edit_param *d = 0;
    for (unsigned i = 0; i < bb_edit_params(); i++) if (PARAM[i].id == id) d = &PARAM[i];
    if (!d || bb_edit_value(m, id, sound) < 0 || v < d->min || v > (id == BB_EP_ENGINE ? m->engines - 1u : d->max)) return 0;
    if (id == BB_EP_BARS || id == BB_EP_LENGTH || id == BB_EP_PATTERNS || id == BB_EP_PATTERNS_HI) return 0;
    if (id == BB_EP_PATTERN) return bb_inst_pattern(m, v - 1u);
    if ((id == BB_EP_LFO_TO || id == BB_EP_FOLLOW_TO) && v >= BB_LFO_MORE && v - BB_LFO_MORE >= bb_inst_mores(m->pad[sound < BB_PADS ? sound : 0].engine)) return 0;   /* a MORE this sound's engine has not */      /* read only: the bars and the lengths follow the steps placed (bb_inst.c recount) */
    static const uint8_t RATE[5] = {BB_RATE_X2, BB_RATE_TRIPLET, BB_RATE_X1, BB_RATE_DOTTED, BB_RATE_HALF};
    bb_pad *pad = &m->pad[sound < BB_PADS ? sound : 0]; bb_lane *l = &m->pattern.lane[sound < BB_PADS ? sound : 0];
    uint8_t b = (uint8_t)v;
    switch (id) {
    case BB_EP_TEMPO: m->tempo = b; break; case BB_EP_SWING: m->swing = b; break; case BB_EP_DRIVE: m->drive = b; break;
    case BB_EP_PUNCH: m->punch = b; break; case BB_EP_VOLUME: m->volume = b; break; case BB_EP_VOICES: m->polyphony = b; break;
    case BB_EP_LFO_RATE: m->lfo_rate = b; break; case BB_EP_LFO_SHAPE: m->lfo_shape = b; break; case BB_EP_QUANTIZE: m->quantize = b; break;
    case BB_EP_ENGINE: if (pad->engine != (uint16_t)v) bb_pad_more_reset(pad); pad->engine = (uint16_t)v; break; case BB_EP_LEVEL: pad->volume = b; break;
    case BB_EP_LFO_AMOUNT: pad->lfo_amount = b; break; case BB_EP_LFO_TO: pad->lfo_to = b; break;
    case BB_EP_MUTE: m->pat_edit++; l->mute = b; break; case BB_EP_RATE: m->pat_edit++; l->rate = RATE[v]; break;
    default:
        if (id >= BB_EP_ATTACK && id <= BB_EP_RELEASE) m->env[id - BB_EP_ATTACK] = b;
        else if (id >= BB_EP_FX_TIME && id <= BB_EP_FX_RATE) m->fx_set[id - BB_EP_FX_TIME] = b;
        else if (id >= BB_EP_FX_MORE && id < BB_EP_FX_MORE + BB_FXM) m->fx_more[id - BB_EP_FX_MORE] = b;
        else if (id >= BB_EP_KNOB1 && id <= BB_EP_KNOB4) pad->param[id - BB_EP_KNOB1] = b;
        else if (id >= BB_EP_MORE1 && id <= BB_EP_MORE4) pad->more[id - BB_EP_MORE1] = b;
        else if (id == BB_EP_FOLLOW_AMOUNT) pad->follow_amount = (int8_t)((int)v - 64);
        else if (id == BB_EP_FOLLOW_TO) pad->follow_to = b;
        else if (id >= BB_EP_MIX_DELAY && id <= BB_EP_MIX_PHASE) {   /* a Mix is the whole machine's, as the panel's MIX: every sound takes it */
            for (unsigned k = 0; k < BB_PADS; k++) m->fx[k][id - BB_EP_MIX_DELAY] = b;
        }
        else return 0;
    }
    return 1;
}

static unsigned unpack7(const uint8_t *in, unsigned n, uint8_t *out)
{
    unsigned k = 0;
    for (unsigned at = 0; at < n; at += 8u) for (unsigned i = 1; i < 8u && at + i < n; i++) out[k++] = (uint8_t)(in[at + i] | ((in[at] >> (i - 1u)) & 1u) << 7);
    return k;
}

void bb_edit_init(bb_edit *e, uint8_t *image, unsigned cap, unsigned build)
{
    memset(e, 0, sizeof *e);
    e->image = image; e->cap = cap; e->build = (uint16_t)build; e->piece = BB_EDIT_PIECE;
}
void bb_edit_drop(bb_edit *e) { e->bytes = 0; e->put = 0; }
int bb_edit_mine(const uint8_t *f, unsigned n) { return n >= sizeof SIGN && !memcmp(f, SIGN, sizeof SIGN); }

/* The set's revision: every change the editor makes, and every key, button or knob on the panel, moves it on. */
/* a step's condition on the wire: 0 always, 1..31 a chance in 32, 32..35 first, fill, not fill, last; 64 + (a-1)*8 +
 * (b-2) pass a of every b, 1 <= a <= b, 2 <= b <= 8 */
static int cond_ok(unsigned v) { return v <= 35u || (v >= 64u && v <= 127u && (v - 64u) % 8u <= 6u && (v - 64u) / 8u + 1u <= (v - 64u) % 8u + 2u); }
static unsigned revision(const bb_edit *e, const bb_inst *m) { return (e->revision + m->touched) & 0x3FFFu; }
static unsigned head(uint8_t *out, unsigned command)
{
    memcpy(out, SIGN, sizeof SIGN); out[3] = BB_EDIT_VERSION; out[4] = (uint8_t)command;
    return BB_EDIT_HEAD;
}
static unsigned nak(uint8_t *out, unsigned command, unsigned why)
{
    unsigned n = head(out, BB_EDIT_NAK);
    out[n++] = (uint8_t)(command & 0x7Fu); out[n++] = (uint8_t)why;
    return n;
}

#if BB1
/* Keep the complete product envelope within the existing snapshot consistency window/buffer. */
static unsigned pack_set(const bb_inst *m, uint8_t *image, unsigned cap)
{
    unsigned bytes = bb_store_pack(m, 0, image, cap);
    if (!bytes) return 0;
    char main_name[12], second_name[12];
    bb_pads_bb1_names(m, main_name, second_name);
    unsigned total = bb_store_bb1_pack(m, image, bytes, cap, main_name, second_name);
    return total > bytes ? total : 0; /* never present an incomplete BB1 snapshot as complete */
}
static int exact_set(const uint8_t *image, unsigned bytes)
{
    if (!bb_store_check(image, bytes, 0)) return 0;
    unsigned base = BB_STORE_HEAD + (image[12] | (unsigned)image[13] << 8 | (unsigned)image[14] << 16 | (unsigned)image[15] << 24);
    if (base == bytes) return 1; /* deliberate import of a plain Big Beat set */
    return bb_store_bb1_check(image, bytes);
}
#else
#define pack_set(m, image, cap) bb_store_pack(m, 0, image, cap)
#endif

unsigned bb_edit_view(const bb_inst *m, unsigned number, uint8_t *p)
{
    unsigned n = BB_EDIT_VIEW_BYTES, pos = bb_inst_pos(m) % (4u * 16u * BB_STEP_TICKS);
    for (unsigned k = 0; k < n; k++) p[k] = 0;
    p[0] = (uint8_t)((m->page & 7u) | (m->fx_layer & 7u) << 3 | (m->lfo_layer ? 1u : 0u) << 6);
    p[1] = (uint8_t)((m->selected < BB_PADS ? m->selected : 0u) | (m->bar & 3u) << 5);          /* a sound is one of 27: five bits (Build 151 gave it four) */
    p[2] = (uint8_t)(m->held == BB_NONE || m->held >= BB_STEPS ? 0u : m->held + 1u);
    p[3] = (uint8_t)((m->sel ? 1u : 0u) | (m->pinned ? 2u : 0u) | (m->glo_held ? 4u : 0u) | (m->seq_held ? 8u : 0u) | (m->clear_on ? 16u : 0u) |
                     (m->rec_held ? 32u : 0u) | (m->recording ? 64u : 0u));
    p[4] = (uint8_t)((m->clear_knob & 3u) | (m->fill ? 4u : 0u));
    p[5] = (uint8_t)((m->clear_n > 16u ? 16u : m->clear_n) | (m->glo_layer ? 1u : 0u) << 5 | (m->running ? 1u : 0u) << 6);
    p[13] = (uint8_t)(m->solo_key <= BB_PADS ? m->solo_key : 0u);
    p[14] = (uint8_t)(m->scene_at > 100u ? 100u : m->scene_at); p[15] = m->scene_have & 3u;   /* BLEND, and which of A and B are kept: not in the set */
    p[6] = m->algo_turns & 0x7Fu; p[7] = m->shelf_turns & 0x7Fu;
    { unsigned cue = bb_inst_pattern_cued(m); p[8] = (uint8_t)((bb_inst_pattern_now(m) & 7u) | (cue <= 8u ? cue : 0u) << 3); }
    put(p + 9, pos, 2); put(p + 11, m->tempo, 2);
    p[29] = (uint8_t)(number & 0x7Fu);
#if BB1
    p[30] = (uint8_t)((m->b_focus & 3u) | (m->b_row & 15u) << 2 | (m->home_down ? 1u : 0u) << 6);
    p[31] = (uint8_t)(m->scene_shown & 0x7Fu);
#endif
    { uint32_t sum = bb_store_sum(m); put(p + 27, sum & 0x3FFFu, 2); put(p + 32, sum >> 14, 2); }
    return n;
}
unsigned bb_edit_frame(bb_edit *e, bb_inst *m, const uint8_t *f, unsigned n, uint8_t *out, unsigned cap)
{
    if (!bb_edit_mine(f, n) || cap < BB_EDIT_REPLY_MAX) return 0;
    for (unsigned i = 0; i < n; i++) if (f[i] & 0x80u) return nak(out, 0, BB_EDIT_BAD_LENGTH);   /* not a SysEx body */
    if (n < BB_EDIT_HEAD) return nak(out, 0, BB_EDIT_BAD_LENGTH);
    unsigned command = f[4], body = n - BB_EDIT_HEAD;
    const uint8_t *p = f + BB_EDIT_HEAD;
    /* HELLO is answered whatever version asks, so each side can say plainly which it speaks */
    if (f[3] != BB_EDIT_VERSION && command != BB_EDIT_HELLO) return nak(out, command, BB_EDIT_BAD_VERSION);
    unsigned o;
    switch (command) {
    case BB_EDIT_HELLO:
        if (body) return nak(out, command, BB_EDIT_BAD_LENGTH);
        o = head(out, command | 0x40u);
        o += put(out + o, e->build, 2); o += put(out + o, BB_STORE_VERSION, 1); o += put(out + o, m->engines, 2);
        out[o++] = BB_PADS; out[o++] = BB_LANES; out[o++] = BB_STEPS; out[o++] = e->piece;
        o += put(out + o, BB_STORE_MAX, 3);
#if BB1
        out[o++] = BB_EDIT_PRODUCT_BB1; out[o++] = BB_EDIT_BB1_FORM;
#endif
        return o;
    case BB_EDIT_LIVE:
        if (body) return nak(out, command, BB_EDIT_BAD_LENGTH);
        o = head(out, command | 0x40u);
        out[o++] = m->running ? 1 : 0; o += put(out + o, m->tempo, 2);
        out[o++] = m->page & 0x7Fu; out[o++] = m->selected & 0x7Fu; out[o++] = m->bar & 0x7Fu; out[o++] = m->bars & 0x7Fu;
        o += put(out + o, m->kit, 2); o += put(out + o, m->groove, 2); o += put(out + o, e->bytes ? e->snap : 0u, 2);
        o += put(out + o, revision(e, m), 2); out[o++] = (uint8_t)(bb_inst_pos(m) / 24u & 63u); out[o++] = m->recording ? 1 : 0;   /* the sixteenth it is at */
        return o;
    case BB_EDIT_VIEW:
        if (body) return nak(out, command, BB_EDIT_BAD_LENGTH);
        o = head(out, command | 0x40u);
        e->views = (uint8_t)((e->views + 1u) & 0x7Fu);
        { unsigned at = o; o += bb_edit_view(m, e->views, out + o); put(out + at + 25u, revision(e, m), 2); }
        return o;
    case BB_EDIT_SNAP: {
        if (body) return nak(out, command, BB_EDIT_BAD_LENGTH);
        if (!e->image || e->cap < BB_STORE_MAX) return nak(out, command, BB_EDIT_BUSY);
        unsigned bytes = 0;
        if (e->still) {
            int whole = 0;
            for (unsigned go = 0; go < 3u && !whole; go++) { e->still(1); bytes = pack_set(m, e->image, e->cap); whole = e->still(0); }
            if (!whole) bytes = 0;                                    /* never a set that may be half one moment and half the next */
        } else {
            if (e->hold) e->hold(1);
            bytes = pack_set(m, e->image, e->cap);
            if (e->hold) e->hold(0);
        }
        if (!bytes) { e->bytes = 0; return nak(out, command, BB_EDIT_BUSY); }
        e->bytes = bytes; e->crc = crc32(e->image, bytes); e->put = 0;
        e->snap = (uint16_t)(e->snap >= 16383u ? 1u : e->snap + 1u);
        o = head(out, command | 0x40u);
        o += put(out + o, e->snap, 2); o += put(out + o, bytes, 3); o += put(out + o, e->crc, 5);
        return o;
    }
    case BB_EDIT_READ: {
        if (body != 6u) return nak(out, command, BB_EDIT_BAD_LENGTH);
        unsigned snap = get(p, 2), at = get(p + 2, 3), want = p[5];
        if (!e->bytes || snap != e->snap) return nak(out, command, BB_EDIT_STALE);
        if (!want || want > e->piece || at >= e->bytes || want > e->bytes - at) return nak(out, command, BB_EDIT_BAD_RANGE);
        o = head(out, command | 0x40u);
        o += put(out + o, snap, 2); o += put(out + o, at, 3); out[o++] = (uint8_t)want;
        o += pack7(e->image + at, want, out + o);
        return o;
    }
    case BB_EDIT_DESCRIBE: {
        if (body != 1u) return nak(out, command, BB_EDIT_BAD_LENGTH);
        const bb_edit_param *d = bb_edit_param_at(p[0]);
        if (!d) return nak(out, command, BB_EDIT_BAD_RANGE);
        o = head(out, command | 0x40u);
        out[o++] = p[0]; out[o++] = (uint8_t)bb_edit_params(); out[o++] = d->id; out[o++] = d->kind; out[o++] = d->unit;
        o += put(out + o, d->min, 2); o += put(out + o, d->id == BB_EP_ENGINE ? m->engines - 1u : d->max, 2);
        for (const char *c = d->name; *c; c++) out[o++] = (uint8_t)*c;
        out[o++] = 0; o += put(out + o, d->def, 2);    /* after the name, a 0 and the value before any kit (BB_ED_KIT: the kit's) */
        for (const char *c = bb_edit_words(d->id); c && *c; c++) out[o++] = (uint8_t)*c;   /* then a choice's words (Build 107) */
        return o;
    }
    case BB_EDIT_GET: {
        if (body != 2u) return nak(out, command, BB_EDIT_BAD_LENGTH);
        int v = bb_edit_value(m, p[0], p[1]);
        if (v < 0) return nak(out, command, BB_EDIT_BAD_RANGE);
        o = head(out, command | 0x40u);
        out[o++] = p[0]; out[o++] = p[1]; o += put(out + o, (uint32_t)v, 2);
        return o;
    }
    case BB_EDIT_SOUNDS:
        if (body) return nak(out, command, BB_EDIT_BAD_LENGTH);
        o = head(out, command | 0x40u);
        for (unsigned i = 0; i < BB_SOUNDS; i++) out[o++] = (uint8_t)bb_sound_pad(i);
        return o;
    case BB_EDIT_ENGINE: {
        if (body != 3u) return nak(out, command, BB_EDIT_BAD_LENGTH);
        unsigned engine = get(p, 2);
        const char *t = e->engine_text && engine < m->engines && p[2] < 7u ? e->engine_text(engine, p[2]) : 0;
        if (!t) return nak(out, command, BB_EDIT_BAD_RANGE);
        o = head(out, command | 0x40u);
        o += put(out + o, engine, 2); out[o++] = p[2];
        for (unsigned i = 0; t[i] && i < 24u; i++) out[o++] = (uint8_t)(t[i] & 0x7F);
        return o;
    }
    case BB_EDIT_STEPS: {
        if (body != 2u) return nak(out, command, BB_EDIT_BAD_LENGTH);
        if (p[0] >= BB_PADS || p[1] >= BB_BARS) return nak(out, command, BB_EDIT_BAD_RANGE);
        o = head(out, command | 0x40u);
        out[o++] = p[0]; out[o++] = p[1];
        for (unsigned i = 0; i < 16u; i++) out[o++] = m->pattern.lane[p[0]].step[p[1] * 16u + i].flags & 0x7Fu;
        return o;
    }
    case BB_EDIT_SET: case BB_EDIT_STEP: {
        /* A change to the set says which revision it was made against (Codex's review, 3 December). If the set has
         * moved since, by another editor or by a hand on the panel, it is refused as STALE with the revision now, and
         * nothing is changed: the editor reads again and the person decides. The check and the change are made
         * together under the board's hold, so the audio side sees the set before or after, never between. */
        if (!e->writes) return nak(out, command, BB_EDIT_READ_ONLY);
        if (body != (command == BB_EDIT_SET ? 6u : 5u)) return nak(out, command, BB_EDIT_BAD_LENGTH);
        unsigned why = 0;
        if (e->hold) e->hold(1);
        if (get(p, 2) != revision(e, m)) why = BB_EDIT_STALE;
        else if (command == BB_EDIT_SET) { if (!bb_edit_set(m, p[2], p[3], get(p + 4, 2))) why = BB_EDIT_BAD_RANGE; }
        else if (p[2] >= BB_PADS || p[3] >= BB_STEPS || (p[4] & ~(BB_STEP_ON | BB_STEP_ACCENT | BB_STEP_FLAM))) why = BB_EDIT_BAD_RANGE;
        else {
            /* on, accent and flam only: a roll, a condition and a step's own values stay as the unit set them. The
             * bars follow the steps, exactly as when a white key places one. */
            bb_step *st = &m->pattern.lane[p[2]].step[p[3]];
            st->flags = (uint8_t)((st->flags & ~(BB_STEP_ON | BB_STEP_ACCENT | BB_STEP_FLAM)) | p[4]);
            if (!(p[4] & BB_STEP_ON)) m->pattern.lane[p[2]].velocity[p[3]] = 0;   /* nor its slide (Build 124: the same byte) */ //   /* Build 121: a step taken out keeps no velocity */
            bb_inst_steps_edited(m);
        }
        if (!why) e->revision = (uint16_t)((e->revision + 1u) & 0x3FFFu);
        unsigned now = revision(e, m);
        if (e->hold) e->hold(0);
        if (why) { o = nak(out, command, why); o += put(out + o, now, 2); return o; }
        o = head(out, command | 0x40u);
        out[o++] = p[2]; out[o++] = p[3];
        if (command == BB_EDIT_SET) o += put(out + o, (uint32_t)bb_edit_value(m, p[2], p[3]), 2);
        else out[o++] = m->pattern.lane[p[2]].step[p[3]].flags & 0x7Fu;
        o += put(out + o, now, 2);
        return o;
    }
    case BB_EDIT_ANSWER: {
        if (body != 1u) return nak(out, command, BB_EDIT_BAD_LENGTH);
        if (p[0] > 2u) return nak(out, command, BB_EDIT_BAD_RANGE);
        if (p[0] < 2u && !e->writes) return nak(out, command, BB_EDIT_READ_ONLY);
        if (p[0] < 2u) bb_inst_answer(m, p[0]);
        o = head(out, command | 0x40u);
        out[o++] = m->answer ? 1 : 0;
        return o;
    }
    case BB_EDIT_ROTATE: {
        if (!e->writes) return nak(out, command, BB_EDIT_READ_ONLY);
        if (body != 4u) return nak(out, command, BB_EDIT_BAD_LENGTH);
        unsigned why = 0;
        if (e->hold) e->hold(1);
        if (get(p, 2) != revision(e, m)) why = BB_EDIT_STALE;
        else if (p[2] >= BB_PADS || p[3] > 1u) why = BB_EDIT_BAD_RANGE;
        else {
            bb_lane *l = &m->pattern.lane[p[2]]; unsigned n = l->length && l->length <= BB_STEPS ? l->length : BB_STEPS;
            if (p[3]) { bb_step s = l->step[n - 1]; uint8_t v = l->velocity[n - 1];
                for (unsigned i = n - 1; i; i--) { l->step[i] = l->step[i - 1]; l->velocity[i] = l->velocity[i - 1]; }
                l->step[0] = s; l->velocity[0] = v; }
            else { bb_step s = l->step[0]; uint8_t v = l->velocity[0];
                for (unsigned i = 0; i + 1 < n; i++) { l->step[i] = l->step[i + 1]; l->velocity[i] = l->velocity[i + 1]; }
                l->step[n - 1] = s; l->velocity[n - 1] = v; }
            /* A permutation keeps its window. Recounting here would shrink a
             * sparse pattern when its last-bar hit wraps, resizing every lane
             * and preventing Earlier from undoing Later. Still invalidate the
             * packed pattern so the changed positions reach snapshots/SAVE. */
            m->pat_edit++;
            e->revision = (uint16_t)((e->revision + 1u) & 0x3FFFu);
        }
        unsigned now = revision(e, m);
        if (e->hold) e->hold(0);
        if (why) { o = nak(out, command, why); o += put(out + o, now, 2); return o; }
        o = head(out, command | 0x40u);
        out[o++] = p[2]; out[o++] = p[3];
        o += put(out + o, now, 2);
        return o;
    }
    case BB_EDIT_TUNED: {
        if (body != 1u && body != 2u) return nak(out, command, BB_EDIT_BAD_LENGTH);
        if ((p[0] != 127u && p[0] > BB_TUNED_SCALES) || (body == 2u && p[1] > 11u)) return nak(out, command, BB_EDIT_BAD_RANGE);
        if (p[0] != 127u && !e->writes) return nak(out, command, BB_EDIT_READ_ONLY);
        if (p[0] != 127u) bb_inst_tuned(m, p[0], body == 2u ? p[1] : 12u);
        o = head(out, command | 0x40u);
        out[o++] = m->tuned; out[o++] = BB_TUNED_SCALES; out[o++] = m->tuned_key;
        return o;
    }
    case BB_EDIT_PLAY: case BB_EDIT_CHOOSE: case BB_EDIT_REC: {
        /* not the set: playing and which sound is chosen do not move the revision of themselves (PLAY presses the
         * key, and a key does) */
        if (!e->writes) return nak(out, command, BB_EDIT_READ_ONLY);
        if (body != 1u) return nak(out, command, BB_EDIT_BAD_LENGTH);
        if (p[0] >= (command == BB_EDIT_CHOOSE ? (unsigned)BB_PADS : 2u)) return nak(out, command, BB_EDIT_BAD_RANGE);
        o = head(out, command | 0x40u);
        if (e->hold) e->hold(1);
        if (command == BB_EDIT_PLAY) {
            if ((m->running ? 1u : 0u) != p[0]) { bb_inst_button(m, BB_BTN_PLAY, 1); bb_inst_button(m, BB_BTN_PLAY, 0); }   /* as the key */
            out[o++] = m->running ? 1 : 0;
        } else if (command == BB_EDIT_REC) {
            if ((m->recording ? 1u : 0u) != p[0]) { bb_inst_button(m, BB_BTN_REC, 1); bb_inst_button(m, BB_BTN_REC, 0); }   /* as the key */
            out[o++] = m->recording ? 1 : 0;
        } else { m->selected = p[0]; out[o++] = m->selected; }
        if (e->hold) e->hold(0);
        return o;
    }
    case BB_EDIT_ROOM:
        if (body) return nak(out, command, BB_EDIT_BAD_LENGTH);
        o = head(out, command | 0x40u);
        o += put(out + o, bb_store_compact_size(m), 3); o += put(out + o, BB_STORE_MAX, 3); out[o++] = (uint8_t)bb_store_exact(m);
        return o;
    case BB_EDIT_HEAR: {
        /* not the set, as PLAY: a step heard (the editor's audition of a step's own values while stopped) */
        if (!e->audition) return nak(out, command, BB_EDIT_READ_ONLY);
        if (body != 2u) return nak(out, command, BB_EDIT_BAD_LENGTH);
        if (p[0] >= BB_PADS || p[1] >= BB_STEPS) return nak(out, command, BB_EDIT_BAD_RANGE);
        /* stopped only (Codex's review): while it plays the sequence is heard. Checked inside the hold, since on the
         * board a MIDI Start is taken by an interrupt and could land between a check outside it and the hit. */
        if (e->hold) e->hold(1);
        int took = m->running ? -1 : bb_inst_hear_step(m, p[0], p[1]);
        if (e->hold) e->hold(0);
        if (took < 0) return nak(out, command, BB_EDIT_BUSY);
        if (!took) return nak(out, command, BB_EDIT_BUSY);
        o = head(out, command | 0x40u);
        out[o++] = p[0]; out[o++] = p[1];
        return o;
    }
    case BB_EDIT_STEP_GET: {
        if (body != 2u) return nak(out, command, BB_EDIT_BAD_LENGTH);
        if (p[0] >= BB_PADS || p[1] >= BB_STEPS) return nak(out, command, BB_EDIT_BAD_RANGE);
        const bb_step *st = &m->pattern.lane[p[0]].step[p[1]];
        static const uint8_t LOCK[4] = {BB_LOCK_LEVEL, BB_LOCK_TUNE, BB_LOCK_DECAY, BB_LOCK_TONE};
        unsigned kind = st->cond >> 5, arg = st->cond & 31u;
        o = head(out, command | 0x40u);
        out[o++] = p[0]; out[o++] = p[1]; out[o++] = st->flags & 0x7Fu; out[o++] = (uint8_t)(st->nudge + BB_NUDGE);
        /* pass a of every b reads as 64 + (a-1)*8 + (b-2), a 1..8 and b 2..8; a 5..8 is the second kind of the byte
         * (it read as 36 until Build 106, which lost it) */
        o += put(out + o, kind == 0 ? 0u : kind == 1 ? arg : kind == 2 ? 64u + arg : kind == 7 ? 96u + arg : 29u + kind, 2);
        for (unsigned k = 0; k < 4u; k++) { unsigned v = st->lock ? m->pattern.lock[st->lock - 1u][LOCK[k]] : BB_LOCK_KEEP; o += put(out + o, v == BB_LOCK_KEEP ? 128u : v, 2); }
        out[o++] = (uint8_t)bb_step_strike(st);          /* Build 117, after all that was there: 0 normal, 1 soft, 2 ghost (the flags above are seven bits, and GHOST is the eighth) */
        for (unsigned f = 0; f < BB_FX; f++) out[o++] = (uint8_t)(st->lock ? bb_lock_fx_level(m->pattern.lock[st->lock - 1u], f) : BB_LOCK_FX_LEVELS);   /* Build 120: 0..14, or 15 as its sound */
        out[o++] = (uint8_t)bb_lane_velocity(&m->pattern.lane[p[0]], p[1]);   /* Build 121: its exact velocity 1..127, or 0 for none */
        out[o++] = (uint8_t)bb_lane_slide(&m->pattern.lane[p[0]], p[1]);      /* Build 124: 1 if it slides to the next hit */
        return o;
    }
    case BB_EDIT_STEP_SET: {
        if (!e->writes) return nak(out, command, BB_EDIT_READ_ONLY);
        if (body != 7u) return nak(out, command, BB_EDIT_BAD_LENGTH);
        static const uint8_t LOCK[4] = {BB_LOCK_LEVEL, BB_LOCK_TUNE, BB_LOCK_DECAY, BB_LOCK_TONE};
        unsigned why = 0, what = p[4], v = get(p + 5, 2);
        if (e->hold) e->hold(1);
        if (get(p, 2) != revision(e, m)) why = BB_EDIT_STALE;
        else if (p[2] >= BB_PADS || p[3] >= BB_STEPS || what >= BB_ES_COUNT ||
                 (what == BB_ES_CONDITION ? !cond_ok(v) : v > (what == BB_ES_SLIDE ? 1u : what == BB_ES_VELOCITY ? 127u : what >= BB_ES_FX ? (unsigned)BB_LOCK_FX_LEVELS : what < BB_ES_NUDGE ? 128u : what == BB_ES_NUDGE ? 2u * BB_NUDGE : what == BB_ES_STRIKE ? BB_STRIKES - 1u : 3u))) why = BB_EDIT_BAD_RANGE;
        else {
            m->pat_edit++;
            bb_step *st = &m->pattern.lane[p[2]].step[p[3]];
            if (what == BB_ES_SLIDE) { if (v && !(st->flags & BB_STEP_ON)) why = BB_EDIT_BAD_RANGE; else bb_lane_set_slide(&m->pattern.lane[p[2]], p[3], v); }
            else if (what == BB_ES_VELOCITY) { if (v && !(st->flags & BB_STEP_ON)) why = BB_EDIT_BAD_RANGE; else bb_lane_set_velocity(&m->pattern.lane[p[2]], p[3], v); }
            else if (what >= BB_ES_FX) {                              /* a level 0..14 as the 0..127 bb_step_lock takes, which rounds back to the same level */
                if (!bb_step_lock(&m->pattern, p[2], p[3], BB_LOCK_FX + (what - BB_ES_FX), v == BB_LOCK_FX_LEVELS ? (unsigned)BB_LOCK_KEEP : (v * 127u + 7u) / 14u)) why = BB_EDIT_BUSY;
            }
            else if (what < BB_ES_NUDGE) { if (!bb_step_lock(&m->pattern, p[2], p[3], LOCK[what], v == 128u ? BB_LOCK_KEEP : v)) why = BB_EDIT_BUSY; }
            else if (what == BB_ES_NUDGE) { st->nudge = (int8_t)((int)v - BB_NUDGE); st->flags &= (uint8_t)~BB_STEP_PLAYED; }   /* placed by hand: QUANTIZE leaves it */
            else if (what == BB_ES_ROLL) st->flags = (uint8_t)((st->flags & ~12u) | v << 2);
            else if (what == BB_ES_STRIKE) bb_lane_set_strike(&m->pattern.lane[p[2]], p[3], v);   /* a strength chosen by hand: no exact velocity */
            else st->cond = (uint8_t)(v == 0u ? BB_COND_ALWAYS : v < 32u ? (BB_COND_CHANCE | v) : v < 64u ? (v - 29u) << 5
                                      : bb_cond_cycle((v - 64u) / 8u + 1u, (v - 64u) % 8u + 2u));
        }
        if (!why) e->revision = (uint16_t)((e->revision + 1u) & 0x3FFFu);
        unsigned now = revision(e, m);
        if (e->hold) e->hold(0);
        if (why) { o = nak(out, command, why); o += put(out + o, now, 2); return o; }
        o = head(out, command | 0x40u);
        out[o++] = p[2]; out[o++] = p[3]; out[o++] = (uint8_t)what; o += put(out + o, v, 2); o += put(out + o, now, 2);
        return o;
    }
    case BB_EDIT_KNOB: {
        if (!e->writes) return nak(out, command, BB_EDIT_READ_ONLY);
        if (body != 5u) return nak(out, command, BB_EDIT_BAD_LENGTH);
        if (p[0] >= BB_PAGES || p[1] >= BB_FX + (p[0] == BB_PAGE_FX ? 1u : 0u) || p[2] >= 4u || !p[3] || p[3] == 64u || p[4] > BB_STEPS) return nak(out, command, BB_EDIT_BAD_RANGE);
        if (e->hold) e->hold(1);
        uint8_t page = m->page, layer = m->fx_layer, held = m->held, edited = m->held_edited;
        /* with a step given, the knob is turned as with that step's white key held: on Home the step's own values,
         * on Seq its roll, odds and nudge. With none, a step held on the unit is not this page's. */
        m->page = p[0]; m->fx_layer = p[1]; m->held = p[4] ? (uint8_t)(p[4] - 1u) : BB_NONE;
        bb_inst_knob(m, p[2], (int)p[3] - 64);
        m->page = page; m->fx_layer = layer; m->held = held; m->held_edited = edited;
        if (e->hold) e->hold(0);
        o = head(out, command | 0x40u);
        out[o++] = p[0]; out[o++] = p[1]; out[o++] = p[2];
        return o;
    }
    case BB_EDIT_COUNTS:
        if (body) return nak(out, command, BB_EDIT_BAD_LENGTH);
        o = head(out, command | 0x40u);
        o += put(out + o, bb_inst_kit_count(), 2); o += put(out + o, bb_inst_groove_count(), 2);
        return o;
    case BB_EDIT_GROOVE_TEXT: {
        if (body != 3u) return nak(out, command, BB_EDIT_BAD_LENGTH);
        unsigned g = get(p, 2);
        if (g < 1u || g > bb_inst_groove_count() || p[2] > 1u) return nak(out, command, BB_EDIT_BAD_RANGE);
        const char *t = p[2] ? bb_factory_shelf_name(bb_factory_shelf(g)) : bb_factory_name(g);
        o = head(out, command | 0x40u);
        out[o++] = p[0]; out[o++] = p[1]; out[o++] = p[2]; out[o++] = (uint8_t)(bb_factory_shelf(g) & 127u);
        for (unsigned i = 0; t && t[i] && i < 24u; i++) out[o++] = (uint8_t)(t[i] & 0x7F);
        return o;
    }
    case BB_EDIT_KIT_TEXT: {
        if (body != 3u) return nak(out, command, BB_EDIT_BAD_LENGTH);
        const char *t = p[2] < 2u ? bb_inst_kit_text(get(p, 2), p[2]) : 0;
        if (!t) return nak(out, command, BB_EDIT_BAD_RANGE);
        o = head(out, command | 0x40u);
        out[o++] = p[0]; out[o++] = p[1]; out[o++] = p[2];
        for (unsigned i = 0; t[i] && i < 24u; i++) out[o++] = (uint8_t)(t[i] & 0x7F);
        return o;
    }
#if BB1
    case BB_EDIT_BASS: {
        unsigned why = 0;
        if (body) {
            if (!e->writes) return nak(out, command, BB_EDIT_READ_ONLY);
            if (body != 7u) return nak(out, command, BB_EDIT_BAD_LENGTH);
            unsigned roll = get(p + 2, 2);
            if (e->hold) e->hold(1);
            if (get(p, 2) != revision(e, m)) why = BB_EDIT_STALE;
            else if (roll > 255u || p[4] >= BB_BASS_SHAPES || p[5] >= BB_BASS_SCALES) why = BB_EDIT_BAD_RANGE;
            else {
                if (roll) bb_inst_bass_line(m, roll, p[4], p[5], p[6]);
                else { bb_inst_bass_unroll(m); bb_inst_bass_line(m, 0, p[4], p[5], p[6]); }
                e->revision = (uint16_t)((e->revision + 1u) & 0x3FFFu);
            }
            if (e->hold) e->hold(0);
            if (why) { o = nak(out, command, why); o += put(out + o, revision(e, m), 2); return o; }
        }
        o = head(out, command | 0x40u);
        o += put(out + o, bb_inst_bass_rolled(m), 2);
        out[o++] = m->bass_shape; out[o++] = m->bass_scale; out[o++] = (uint8_t)(m->bass_busy & 0x7Fu);
        o += put(out + o, revision(e, m), 2);
        return o;
    }
    case BB_EDIT_B_STEP: case BB_EDIT_B_SET: {
        if (!e->writes) return nak(out, command, BB_EDIT_READ_ONLY);
        unsigned step = command == BB_EDIT_B_STEP, want = step ? 5u : 4u;
        if (body != want) return nak(out, command, BB_EDIT_BAD_LENGTH);
        unsigned why = 0;
        if (e->hold) e->hold(1);
        if (get(p, 2) != revision(e, m)) why = BB_EDIT_STALE;
        else if (step ? (p[2] >= BB_STEPS || p[3] >= BB_SOUNDS - 1u || p[4] > 2u) : (p[2] > 2u || (p[2] == 1u && p[3] > 1u) || (p[2] == 2u && p[3] > BB_SWING))) why = BB_EDIT_BAD_RANGE;
        else {
            if (step) {
                uint16_t bit = (uint16_t)(1u << p[3]);
                m->second.on[p[2]] = (uint16_t)((m->second.on[p[2]] & ~bit) | (p[4] ? bit : 0u));
                m->second.accent[p[2]] = (uint16_t)((m->second.accent[p[2]] & ~bit) | (p[4] == 2u ? bit : 0u));
            } else if (p[2] == 0u) m->second.level = p[3];
            else if (p[2] == 1u) m->second.muted = p[3];
            else m->second.swing = p[3];
            e->revision = (uint16_t)((e->revision + 1u) & 0x3FFFu);
        }
        unsigned now = revision(e, m);
        if (e->hold) e->hold(0);
        if (why) { o = nak(out, command, why); o += put(out + o, now, 2); return o; }
        o = head(out, command | 0x40u);
        for (unsigned i = 2; i < want; i++) out[o++] = p[i];
        o += put(out + o, now, 2);
        return o;
    }
    case BB_EDIT_B_BAR: {
        if (body != 2u) return nak(out, command, BB_EDIT_BAD_LENGTH);
        if (p[0] >= BB_STEPS / 16u || p[1] >= BB_SOUNDS - 1u) return nak(out, command, BB_EDIT_BAD_RANGE);
        o = head(out, command | 0x40u);
        out[o++] = p[0]; out[o++] = p[1]; out[o++] = (uint8_t)(m->second.level & 0x7Fu); out[o++] = (uint8_t)(m->second.muted != 0);
        for (unsigned i = 0; i < 16u; i++) {
            unsigned s = 16u * p[0] + i, bit = 1u << p[1];
            out[o++] = (uint8_t)(m->second.on[s] & bit ? (m->second.accent[s] & bit ? 2u : 1u) : 0u);
        }
        out[o++] = (uint8_t)bb_inst_second_swing(m);       /* build 30 */
        return o;
    }
    case BB_EDIT_SCENE: {
        if (!e->writes) return nak(out, command, BB_EDIT_READ_ONLY);
        if (body != 4u) return nak(out, command, BB_EDIT_BAD_LENGTH);
        unsigned why = 0, n = get(p + 2, 2);
        if (e->hold) e->hold(1);
        if (get(p, 2) != revision(e, m)) why = BB_EDIT_STALE;
        else if (n >= bb_scene_count()) why = BB_EDIT_BAD_RANGE;
        else {
            m->held = BB_NONE; m->repeat = 0; m->b_preview = 0;
            if (m->scene_defer) { m->scene_want = (uint8_t)(n + 1u); m->scene_shown = m->scene_want; }   /* the board loads it in parts */
            else bb_scene_load(m, n);
            e->revision = (uint16_t)((e->revision + 1u) & 0x3FFFu);
        }
        unsigned now = revision(e, m);
        if (e->hold) e->hold(0);
        if (why) { o = nak(out, command, why); o += put(out + o, now, 2); return o; }
        o = head(out, command | 0x40u);
        o += put(out + o, n, 2); o += put(out + o, now, 2);
        return o;
    }
#endif
    case BB_EDIT_KIT: case BB_EDIT_GROOVE: {
        if (!e->writes) return nak(out, command, BB_EDIT_READ_ONLY);
        if (body != 4u) return nak(out, command, BB_EDIT_BAD_LENGTH);
        unsigned why = 0, n = get(p + 2, 2);
        if (e->hold) e->hold(1);
        if (get(p, 2) != revision(e, m)) why = BB_EDIT_STALE;
        else if (command == BB_EDIT_KIT ? !bb_inst_kit(m, n) : (n < 1u || n > bb_inst_groove_count())) why = BB_EDIT_BAD_RANGE;
        else if (command == BB_EDIT_GROOVE) bb_inst_groove(m, n);
        if (!why) e->revision = (uint16_t)((e->revision + 1u) & 0x3FFFu);
        unsigned now = revision(e, m);
        if (e->hold) e->hold(0);
        if (why) { o = nak(out, command, why); o += put(out + o, now, 2); return o; }
        o = head(out, command | 0x40u);
        o += put(out + o, n, 2); o += put(out + o, now, 2);
        return o;
    }
    case BB_EDIT_WRITE: {
        if (!e->writes) return nak(out, command, BB_EDIT_READ_ONLY);
        if (body < 6u) return nak(out, command, BB_EDIT_BAD_LENGTH);
        if (!e->image || e->cap < BB_STORE_MAX) return nak(out, command, BB_EDIT_BUSY);
        unsigned at = get(p, 3), want = p[3], packed = body - 4u;
        uint8_t piece[BB_EDIT_PIECE + 8];
        if (!want || want > BB_EDIT_PIECE || packed != (want * 8u + 6u) / 7u) return nak(out, command, BB_EDIT_BAD_LENGTH);
        if (at == 0u) { e->bytes = 0; e->put = 0; }                    /* a new set begins: any snapshot is gone */
        if (at != e->put || e->bytes || at + want > BB_STORE_MAX) return nak(out, command, BB_EDIT_BAD_RANGE);   /* in order, and no further than a set is long */
        if (unpack7(p + 4, packed, piece) != want) return nak(out, command, BB_EDIT_BAD_LENGTH);
        memcpy(e->image + at, piece, want); e->put = at + want;
        o = head(out, command | 0x40u);
        o += put(out + o, e->put, 3);
        return o;
    }
    case BB_EDIT_LOAD: {
        if (!e->writes) return nak(out, command, BB_EDIT_READ_ONLY);
        if (body != 10u) return nak(out, command, BB_EDIT_BAD_LENGTH);
        unsigned why = 0, bytes = get(p + 2, 3), got = e->put;
        e->put = 0;                                                    /* taken or not, the pieces are used up */
        if (!e->image || !got || e->bytes) return nak(out, command, BB_EDIT_BAD_RANGE);
        /* One complete product envelope, never arbitrary flash padding: a base set on BB-07; a base set alone or
         * one validated BB1S tail on BB1. Validate both before applying either (the live model cannot be copied). */
#if BB1
        if (bytes != got || crc32(e->image, got) != get(p + 5, 5) || !exact_set(e->image, got)) why = BB_EDIT_BAD_RANGE;
#else
        if (bytes != got || crc32(e->image, got) != get(p + 5, 5) || !bb_store_check(e->image, got, 0) ||
            got != BB_STORE_HEAD + (e->image[12] | (unsigned)e->image[13] << 8 | (unsigned)e->image[14] << 16 | (unsigned)e->image[15] << 24)) why = BB_EDIT_BAD_RANGE;
#endif
        if (e->hold) e->hold(1);
        if (!why && get(p, 2) != revision(e, m)) why = BB_EDIT_STALE;
        if (!why && m->running) why = BB_EDIT_BUSY;
        uint16_t touched = m->touched;                                 /* the revision goes on from where it was, whatever the set resets */
        if (!why && !bb_store_unpack(m, e->image, got)) why = BB_EDIT_BAD_RANGE;       /* checked whole before any of it is taken */
#if BB1
        if (!why) {
            char main_name[12], second_name[12];
            (void)bb_store_bb1_unpack(m, e->image, got, main_name, second_name);
            bb_pads_bb1_resolve(m, main_name, second_name);
        }
#endif
        m->touched = touched;
        if (!why) e->revision = (uint16_t)((e->revision + 1u) & 0x3FFFu);
        unsigned now = revision(e, m);
        if (e->hold) e->hold(0);
        if (why) { o = nak(out, command, why); o += put(out + o, now, 2); return o; }
        o = head(out, command | 0x40u);
        o += put(out + o, got, 3); o += put(out + o, now, 2);
        return o;
    }
    default:
        return nak(out, command, BB_EDIT_BAD_COMMAND);
    }
}
