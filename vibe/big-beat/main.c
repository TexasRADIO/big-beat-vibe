/* SPDX-License-Identifier: GPL-3.0-only */
/* The Big Beat for VIBE FM. The instrument (core/) and its sounds (voice/) are the FM-1's, unchanged; this file
 * stands where board/main.c stands on the FM-1 and web/bb_web.c in a browser, and is written for the VIBE's own
 * controls: sixteen pads, seven encoders, the colour keys and the 480 x 320 display.
 *
 * Two flows. The instrument is changed only in the audio flow. Everything the player does is put in a ring by the
 * control flow (one writer) and taken out at the top of each block by the audio flow (one reader). The draw reads
 * the instrument and never writes it. */
#include "bbv.h"
#include "vibe.h"
#include "vibe_gfx.h"
#include "../../voice/bb_pads.h"
#include <string.h>

VIBE_PARALLEL_AUDIO

/* ---- the instrument: the audio flow's ---- */
static bb_inst machine; static bb_pads voice; static bb_fx effects;
static uint32_t rate = 48000, frames_run;
static uint8_t white_key[16], black_key[BB_SOUNDS];        /* the FM-1 key numbers of the steps and the sounds */
static const uint8_t PAGE_BUTTON_OF[BB_PAGES] = { BB_BTN_HOME, BB_BTN_SEQ, BB_BTN_ARP, BB_BTN_ENV, BB_BTN_LFO, BB_BTN_EDIT, BB_BTN_GLO, BB_BTN_FX };

#include "params.h"
#include "lettering.h"
#include "../../core/bb_store.h"

/* the set, kept by the host (the DAW project, the browser, the card): written a moment after the last change */
static uint8_t kept[BB_STORE_MAX]; static uint32_t kept_sum, seen_sum, kept_count; static int still;
static volatile uint32_t pack_len; static volatile uint8_t pack_ask;      /* pack_ask: the panel's; pack_len: set by the audio flow, cleared by the panel once written */
static void keep(void)
{
    uint32_t sum = bb_store_sum(&machine);
    if (sum != seen_sum) { seen_sum = sum; still = 0; return; }
    if (sum == kept_sum || ++still < 90) return;
    kept_sum = sum; pack_ask = 1;                           /* the audio flow packs it (packing settles the model: its owner does it) */
}
static void keep_write(void)
{
    uint32_t n = pack_len;
    if (!n) return;
    if (n <= sizeof kept) vibe_store_write("set", kept, (int)n);
    pack_len = 0;                                           /* only now may the audio flow pack again */
}

/* the audio input through our effects: LEVEL straight through, and its share of the echo, the spring and the phaser */
static unsigned input_peak;
static _Atomic int watch_input;
static volatile uint8_t in_set[4]; static int in_asked;
#include "sampler.h"
#include "live.h"
static uint16_t stage_pixels[1280*720];
static void stage_event(const vibe_event *e);

/* ---- control -> audio: one writer, one reader ---- */
enum { Q_KEY, Q_BUTTON, Q_KNOB, Q_PRESET, Q_ALGO, Q_SELECT, Q_PATTERN, Q_NOTE, Q_RUN, Q_TEMPO,
       Q_STEP, Q_MUTE, Q_FX, Q_KIT, Q_GROOVE, Q_HEAR, Q_PAGE, Q_PARAM, Q_PLAY, Q_UNSAMPLE, Q_SAMPLE, Q_AUDITION, Q_BAR, Q_LEVEL, Q_TRIM, Q_PAD, Q_STEP_OFF };
typedef struct { uint8_t what; int16_t a; int32_t b; } ask;
enum { ASKS = 256 };
static ask asks[ASKS]; static volatile uint32_t asked, answered;
static void put(unsigned what, int a, int b)
{
    uint32_t w = asked;
    if (w - answered >= ASKS) return;                       /* full: the audio has stopped; drop, never wait */
    asks[w % ASKS] = (ask){ (uint8_t)what, (int16_t)a, b };
    VIBE_RELEASE(); asked = w + 1;
}
static void press(bb_inst *m, unsigned button) { bb_inst_button(m, button, 1); bb_inst_button(m, button, 0); }
/* a step key, whatever page is open: the FM-1's white keys are steps on HOME and SEQ only */
static void step_key(bb_inst *m, unsigned key, int down)
{
    uint8_t page = m->page;
    if (page != BB_PAGE_HOME && page != BB_PAGE_SEQ) m->page = BB_PAGE_HOME;
    bb_inst_key(m, key, down);
    m->page = page;
}
static void answer(const ask *q)
{
    bb_inst *m = &machine;
    switch (q->what) {
    case Q_KEY: step_key(m, (unsigned)q->a, q->b); break;
    case Q_BUTTON: bb_inst_button(m, (unsigned)q->a, q->b); break;
    case Q_PAGE: if (m->page != q->a) press(m, PAGE_BUTTON_OF[q->a]); break;
    case Q_KNOB: bb_inst_knob(m, (unsigned)q->a, q->b); break;
    case Q_PRESET: { uint8_t page = m->page; if (page == BB_PAGE_SEQ || page == BB_PAGE_ARP) m->page = BB_PAGE_HOME;
                     bb_inst_preset(m, q->b); m->page = page; break; }   /* B is the sound's preset on every page */
    case Q_ALGO: bb_inst_algo(m, q->b); break;
    case Q_SELECT: bb_inst_select(m, bb_sound_pad((unsigned)q->a)); break;
    case Q_HEAR: bb_inst_note(m, BB_LOW_NOTE + bb_sound_pad((unsigned)q->a), (unsigned)q->b); break;
    case Q_PATTERN: bb_inst_pattern(m, (unsigned)q->a); break;
    case Q_NOTE: bb_inst_note(m, (unsigned)q->a, (unsigned)q->b); break;
    case Q_RUN: if (!!m->running != !!q->b) press(m, BB_BTN_PLAY); break;
    case Q_TEMPO: bb_inst_tempo(m, q->b); break;
    case Q_STEP: {                                           /* a touch: step q->b of sound q->a, on, accent, off */
        unsigned pad = bb_sound_pad((unsigned)q->a);
        if (pad != m->selected) bb_inst_select(m, pad);
        step_key(m, white_key[q->b & 15], 1); step_key(m, white_key[q->b & 15], 0); break; }
    case Q_MUTE: { bb_lane *l = &m->pattern.lane[bb_sound_pad((unsigned)q->a)]; l->mute = !l->mute; break; }
    case Q_PARAM: param_take(q->a, q->b); break;
    case Q_PLAY: {                                           /* a key above middle C: the chosen sound, q->a semitones up, in the scale if one is set */
        bb_hit h = { .lane = m->selected, .velocity = (uint8_t)q->b, .slide_pitch = BB_LOCK_KEEP };
        int v = (int)m->pad[m->selected].param[BB_PARAM_PITCH] + (q->a * 16 + (q->a < 0 ? -1 : 1)) / 3;
        memset(h.lock, BB_LOCK_KEEP, sizeof h.lock);
        h.lock[BB_LOCK_TUNE] = (uint8_t)(v < 0 ? 0 : v > 127 ? 127 : v);
        if (!smp_hit(m, &h)) bb_pads_hit(&voice, m, &h); break; }
    case Q_UNSAMPLE: smp_clear((unsigned)q->a); break;
    case Q_SAMPLE: smp_ask((unsigned)q->a, q->b); break;
    case Q_AUDITION: if (!m->running && smp_len[q->a] && !rec_live) bb_inst_note(m, BB_LOW_NOTE+bb_sound_pad(q->a), 100); break;
    case Q_BAR: if (q->a >= 0 && q->a < m->bars) m->bar = (uint8_t)q->a; break;
    case Q_LEVEL: m->pad[bb_sound_pad(q->a)].volume = (uint8_t)q->b; break;
    case Q_TRIM: {
        int s = q->a;
        unsigned v = q->b & 2047, end = trim_hi[s] ? trim_hi[s] : 1024;
        if (!q->b) trim_lo[s] = trim_hi[s] = 0;
        else if (q->b & 2048) trim_lo[s] = v + 8 > end ? end - 8 : v;
        else trim_hi[s] = v < trim_lo[s] + 8 ? trim_lo[s] + 8 : v;
        break; }
    case Q_PAD: {                                            /* a pad of a grid of any size: sound q->a & 15, step of the pattern q->a >> 4 */
        unsigned pad = bb_sound_pad((unsigned)q->a & 15u), step = (unsigned)q->a >> 4; uint8_t bar = m->bar;
        if (step >= m->bars * 16u || (!q->b && pad != m->selected)) break;
        if (pad != m->selected) bb_inst_select(m, pad);
        m->bar = (uint8_t)(step / 16u);
        step_key(m, white_key[step & 15u], q->b != 0);
        m->bar = bar;
        if (q->b && m->held == step) {
            bb_lane *lane = &m->pattern.lane[pad];
            /* A new hit owns its velocity. Touching an existing one never rewrites it. */
            if (!m->held_was_on) bb_lane_set_velocity(lane, step, (unsigned)q->b);
            if (!m->running) bb_inst_hear_step(m, pad, step);
        }
        break; }
    case Q_STEP_OFF: {                                       /* SEQ without pads, B turned left: the step off, whatever it was */
        unsigned pad = bb_sound_pad((unsigned)q->a);
        if (pad != m->selected) bb_inst_select(m, pad);
        for (int i = 0; i < 3 && m->pattern.lane[pad].step[m->bar * 16u + ((unsigned)q->b & 15u)].flags & BB_STEP_ON; i++) { step_key(m, white_key[q->b & 15], 1); step_key(m, white_key[q->b & 15], 0); }
        break; }
    case Q_FX: if ((unsigned)q->a <= BB_FX) m->fx_layer = (uint8_t)q->a; break;
    case Q_KIT: { unsigned n = bb_inst_kit_count(); if (n) bb_inst_kit(m, (unsigned)((m->kit + n * 8 + q->b) % (int)n)); break; }
    case Q_GROOVE: {                                         /* the next groove either way, past the SONGS shelf: it is not in this version */
        int n = (int)bb_inst_groove_count(), g = (int)m->groove;
        for (int i = 0; n && i < n; i++) {
            const char *sh;
            g += q->b < 0 ? -1 : 1; g = g < 1 ? n : g > n ? 1 : g;
            sh = bb_factory_shelf_name(bb_factory_shelf((unsigned)g));
            if (!(sh[0] == 'S' && sh[1] == 'O' && sh[2] == 'N' && sh[3] == 'G')) { bb_inst_groove(m, (unsigned)g); break; }
        }
        break; }
    }
}

/* ---- our own Editor page (editor/index.html): what it is told, and what it asks ---- */
static uint8_t page_told[10 + BB_SOUNDS * 25]; static int page_asked;
static void page_tell(void)
{
    const bb_inst *m = &machine; uint8_t b[sizeof page_told] = { 1 };
    unsigned used = bb_inst_pattern_used(m), at = m->running ? (bb_inst_pos(m) / BB_STEP_TICKS) % (m->bars * 16u) : 0xFFFFu;
    int s = bb_pad_sound(m->selected);
    b[1] = (uint8_t)bb_inst_pattern_now(m); b[2] = (uint8_t)bb_inst_pattern_cued(m); b[3] = m->bar; b[4] = m->bars; b[5] = m->running != 0;
    b[6] = (uint8_t)(s < 0 ? 0 : s); b[7] = (uint8_t)(at / 16u == m->bar ? at % 16u : 255u); b[8] = (uint8_t)used; b[9] = (uint8_t)(used >> 8);
    for (unsigned k = 0; k < BB_SOUNDS; k++) {
        unsigned lane = bb_sound_pad(k); uint8_t *o = b + 10 + k * 25; const char *name = bb_engine_at(m->pad[lane].engine)->name;
        for (unsigned i = 0; i < 8 && name && name[i]; i++) o[i] = (uint8_t)name[i];
        o[8] = m->pattern.lane[lane].mute != 0;
        for (unsigned i = 0; i < 16; i++) o[9 + i] = m->pattern.lane[lane].step[m->bar * 16u + i].flags & 3u;
    }
    if (!page_asked && !memcmp(b, page_told, sizeof b)) return;
    if (!vibe_editor_post(b, (int)sizeof b)) { memcpy(page_told, b, sizeof b); page_asked = 0; }
}

/* ---- the control flow's own ---- */
enum { PADS_STEPS, PADS_SOUNDS, PADS_PATTERNS, PADS_MUTES, PAD_MODES, PADS_LIVE };
static int shift, help, start = 1, pad_mode, b_kind, cursor, fx_in, rec_held, pick, touch_bound;
static vibe_device_info panel; static uint8_t pad_bound[VIBE_PADS_MAX][2];   /* what each held pad was when it went down: 1 + sound, step */   /* start: the start page; cursor: SEQ's step without pads */
static float turned[VE_COUNT];                              /* parts of a detent not yet a whole click */
static int clicks(int encoder, float by)
{
    float t = turned[encoder] + by; int n = (int)t;
    turned[encoder] = t - (float)n; return n;
}
static int sound_now(void) { int s = bb_pad_sound(machine.selected); return s < 0 ? 0 : s; }

/* Which step of which sound a pad is, on a grid of any shape (vibe_device): 4 x 4 the chosen sound's bar in view;
 * 8 x 8 its four bars; 16 wide eight sounds a bar; 8 x 16 two sounds, four bars each. 0: that pad is nothing now. */
static int grid_top;   /* scrolling follows selection only when it leaves the visible bank */
static int pad_place(int id, int *sound, int *step)
{
    int cols = panel.pad_cols ? panel.pad_cols : 4, rows = panel.pad_rows ? panel.pad_rows : 4, r = id / cols, c = id % cols, now = sound_now();
    if (id < 0 || r >= rows) return 0;
    int span = cols >= 16 ? rows : cols == 8 && rows >= 16 ? 2 : 1;
    if (now < grid_top) grid_top = now;
    if (now >= grid_top + span) grid_top = now - span + 1;
    if (cols >= 16) { *sound = grid_top + r; *step = machine.bar * 16 + c; if (c >= 16) return 0; }
    else if (cols == 8 && rows >= 16) { *sound = grid_top + r / 8; *step = (r % 8) * 8 + c; }
    else if (cols == 8 && rows == 8) { *sound = now; *step = id; }
    else { if (id >= 16) return 0; *sound = now; *step = machine.bar * 16 + id; }
    return *sound < (int)BB_SOUNDS && *step < machine.bars * 16;
}

void vibe_on_init(float sample_rate)
{
    vibe_stage(stage_pixels,1280,720,0x111111,0);
    live_clear();
    grid_top = 0;
    for (int i = 0; i < VIBE_PADS_MAX; i++) pad_bound[i][0] = 0;
    rate = (uint32_t)(sample_rate + 0.5f); frames_run = 0;
    for (unsigned k = 0; k < BB_KEYS; k++) {
        int w = bb_key_white(k), b = bb_key_black(k);
        if (w >= 0 && w < 16) white_key[w] = (uint8_t)k;
        if (b >= 0 && b < (int)BB_SOUNDS) black_key[b] = (uint8_t)k;
    }
    bb_inst_init(&machine, bb_engine_count(), bb_engine_for_note);
    bb_pads_init(&voice, sample_rate);
    bb_pads_set_fx(&voice, &effects);
    bb_kit_load(&machine, 0); bb_inst_groove(&machine, 1);
    { int n = vibe_store_read("set", kept, (int)sizeof kept);      /* what was kept last time, if it reads whole */
      if (n > 0 && bb_store_check(kept, (unsigned)n, &kept_count) && !bb_store_unpack(&machine, kept, (unsigned)n)) { bb_kit_load(&machine, 0); bb_inst_groove(&machine, 1); }
      kept_sum = seen_sum = bb_store_sum(&machine); }
    smp_prepared = 0;
    smp_load();
    params_declare();
    vibe_notes(VIBE_NOTES);
    if (!vibe_device(&panel) || !panel.pad_cols) { panel.pads = 16; panel.pad_cols = panel.pad_rows = 4; }
    vf_mode(VF_ON_HOLD);                                    /* FOCUS by holding DATA or ENTER: DATA keeps its own job, the pattern */
    vibe_extras_own(1);                                     /* the encoders' pushes are ours: A pressed hears the sound */
}

/* K1-K6: SOUND ENV LFO EUCLID FX SEQ, the house's six and ours */
static const uint8_t K_PAGE[6] = { BB_PAGE_HOME, BB_PAGE_ENV, BB_PAGE_LFO, BB_PAGE_ARP, BB_PAGE_FX, BB_PAGE_SEQ };
static void open_page(int k) { start = 0; put(Q_PAGE, K_PAGE[k], 0); }
static void soft_key(int f)                                  /* F1-F6, by key or by touch: the same */
{
    if (start) {
        if (f < PAD_MODES) pad_mode = f;
        else if (f == 4) put(Q_PAGE, BB_PAGE_EDIT, 0);       /* LEVEL: the chosen sound's engine and volume */
        else put(Q_PAGE, machine.page == BB_PAGE_GLO ? BB_PAGE_HOME : BB_PAGE_GLO, 0);
    } else if (machine.page == BB_PAGE_FX) { fx_in = f == 5;
        if (fx_in && !in_asked) { in_asked = 1; vibe_request(VIBE_REQ_AUDIO_INPUT); }
        if (f <= BB_FX) put(Q_FX, f, 0); }
    else if (f == 4) pad_mode = PADS_LIVE;
    else if (f == 5) { live_clear(); pad_mode = PADS_STEPS; }
    else if (f < PAD_MODES) pad_mode = f;
}
/* the grid on the start page: eleven lanes of sixteen steps */
enum { GRID_X = 62, GRID_Y = 72, STEP_W = 26, LANE_H = 13, BIG_X = 12, BIG_Y = 95, BIG_W = 57, BIG_H = 59 };

void vibe_on_event(const vibe_event *e)
{
    if (e->type == VIBE_EV_TOUCH && e->id == VIBE_TOUCH_UP && live_screen) {
        live_screen = 0; live_publish(); return;
    }
    if (e->type == VIBE_EV_TOUCH && e->id == VIBE_TOUCH_DOWN && !help &&
        pad_mode == PADS_LIVE && !start && machine.page != BB_PAGE_FX) {
        int x = VIBE_TOUCH_X(e) - 6, y = VIBE_TOUCH_Y(e) - 72;
        if (x >= 0 && x < 468 && y >= 0 && y < 144) {
            live_screen = 1u << (4 * (y / 36) + x / 117); live_publish(); return;
        }
    }
    if (e->type == VIBE_EV_STAGE) { stage_event(e); return; }
    if (e->type == VIBE_EV_PAD && !e->down && e->id < 16 && (live_keys & (1u << e->id))) {
        live_keys &= ~(1u << e->id); live_publish(); return;
    }
    if (e->type == VIBE_EV_BUTTON && e->down && (e->id == VB_STOP || e->id == VB_RETURN || (e->id == VB_PLAY && machine.running))) {
        live_clear(); if (pad_mode == PADS_LIVE) pad_mode = PADS_STEPS;
    }
    { int id, r = vf_event(e, &id);
      if (r == VF_PRESS && id >= 100 && id < 116) put(Q_STEP, sound_now(), id - 100);   /* FOCUS on one of SEQ's sixteen steps */
      if (r != VF_NO) return; }      /* FOCUS took it: DATA walks the tabs, the four values and the soft keys */
    switch (e->type) {
    case VIBE_EV_PAD:
        if (e->id >= VIBE_PADS_MAX || (e->id >= 16 && e->id >= panel.pads)) break;
        if (!e->down) {                                     /* release in the original mode and bank */
            if (pad_bound[e->id][0]) {
                put(Q_PAD, (pad_bound[e->id][0] - 1) | pad_bound[e->id][1] << 4, 0);
                pad_bound[e->id][0] = 0;
            }
            break;
        }
        if (pad_bound[e->id][0]) break;
        if (pad_mode == PADS_LIVE) {
            if (e->id < 16) { live_keys |= 1u << e->id; live_publish(); }
            break;
        }
        if (pad_mode == PADS_STEPS) {
            int sound, step;
            if (!pad_place(e->id, &sound, &step)) break;
            int v = e->value > 0 ? (e->value >= 1 ? 127 : (int)(e->value * 127.0f + 0.5f)) : 100;
            pad_bound[e->id][0] = (uint8_t)(sound + 1);
            pad_bound[e->id][1] = (uint8_t)step;
            put(Q_PAD, sound | step << 4, v ? v : 1);
        }
        else if (pad_mode == PADS_SOUNDS) { if (e->id < BB_SOUNDS) { int v = (int)(e->value * 127.0f + 0.5f); put(Q_SELECT, e->id, 0); put(Q_HEAR, e->id, v < 1 ? 100 : v > 127 ? 127 : v); } }
        else if (pad_mode == PADS_PATTERNS) { if (e->id < 16) { pick = e->id; put(Q_PATTERN, e->id, 0); } }
        else if (e->id < BB_SOUNDS) put(Q_MUTE, e->id, 0);
        break;
    case VIBE_EV_NOTE:                                       /* below middle C the eleven sounds; from it up, the chosen sound as a tuned voice */
        if (e->down) {
            int v = (int)(e->value * 127.0f + 0.5f); v = v < 1 ? 1 : v > 127 ? 127 : v;
            if (e->id >= 60) put(Q_PLAY, e->id - 60, v);
            else if (e->id % 12 < (int)BB_SOUNDS) { put(Q_SELECT, e->id % 12, 0); put(Q_HEAR, e->id % 12, v); }
            else put(Q_HEAR, sound_now(), v);
        }
        break;
    case VIBE_EV_ENCODER: {
        if (e->id >= VE_COUNT) break;                        /* an encoder this panel has no job for */
        int n = clicks(e->id, e->value), seq = !start && machine.page == BB_PAGE_SEQ;
        if (!n) break;
        if (n > 64) n = 64; else if (n < -64) n = -64;
        if (e->id <= VE_4 && fx_in && !start && machine.page == BB_PAGE_FX) {
            int v = (int)in_set[e->id - VE_1] + n; in_set[e->id - VE_1] = (uint8_t)(v < 0 ? 0 : v > 127 ? 127 : v);
            if (v > 0 && !in_asked) { in_asked = 1; vibe_request(VIBE_REQ_AUDIO_INPUT); }
        } else if (e->id <= VE_4) put(Q_KNOB, e->id - VE_1, n);
        else if (e->id == VE_A) {
            if (shift) put(Q_KIT, 0, n);
            else if (seq) cursor = (cursor + 64 + n) & 15;   /* the house's SEQ without pads: A the step */
            else put(Q_SELECT, (sound_now() + BB_SOUNDS * 8 + n) % BB_SOUNDS, 0);
        } else if (e->id == VE_B) {
            if (seq && !shift) { if (n < 0) put(Q_STEP_OFF, sound_now(), cursor); else for (int i = 0; i < n && i < 3; i++) put(Q_STEP, sound_now(), cursor); }   /* B its value: right on, accent; left off */
            else put(shift || b_kind ? Q_ALGO : Q_PRESET, 0, n);
        } else if (e->id == VE_DATA) {
            if (shift) put(Q_GROOVE, 0, n);
            else if (machine.page == BB_PAGE_GLO) put(Q_TEMPO, 0, n);
            else { pick = (pick + 64 + n) & 15; put(Q_PATTERN, pick, 0); }
        }
        break; }
    case VIBE_EV_BUTTON:
        if (e->id == VB_SHIFT) { shift = e->down; break; }
        if (e->id == VB_REC && fx_in && !start && machine.page == BB_PAGE_FX) {      /* on the input page REC samples the input into the chosen sound */
            if (e->down && shift) put(Q_UNSAMPLE, sound_now(), 0);
            else if (e->down) { if (!in_asked) { in_asked = 1; vibe_request(VIBE_REQ_AUDIO_INPUT); } rec_held = 1; put(Q_SAMPLE, sound_now(), 1); }
            else if (rec_held) { rec_held = 0; put(Q_SAMPLE, 0, 0); }
            break;
        }
        if (e->id == VB_REC && !e->down && rec_held) { rec_held = 0; put(Q_SAMPLE, 0, 0); break; }   /* let go on another page: it still ends */
        if (e->id == VB_REC) { put(Q_BUTTON, BB_BTN_REC, e->down); break; }
        if (e->id == VB_OCT_DOWN) { put(Q_BUTTON, BB_BTN_BAR_DOWN, e->down); break; }
        if (e->id == VB_OCT_UP) { put(Q_BUTTON, BB_BTN_BAR_UP, e->down); break; }
        if (!e->down) break;
        if (e->id == VB_HOME) help = !help;
        else if (e->id == VB_RETURN) { if (help) help = 0; else { start = 1; put(Q_PAGE, BB_PAGE_HOME, 0); } }
        else if (e->id >= VB_K1 && e->id <= VB_K6) open_page(e->id - VB_K1);
        else if (e->id >= VB_F1 && e->id <= VB_F6) soft_key(e->id - VB_F1);
        else if (e->id == VB_PLAY) put(Q_RUN, 0, !machine.running);
        else if (e->id == VB_STOP) put(Q_RUN, 0, 0);
        else if (e->id == VB_DATA_PUSH) { if (!start && machine.page == BB_PAGE_SEQ) put(Q_STEP, sound_now(), cursor); }
        else if (e->id == VB_X1 + 4) put(Q_HEAR, sound_now(), 100);          /* A pressed: hear the sound */
        else if (e->id == VB_X1 + 5) b_kind = !b_kind;                       /* B pressed: B turns the kind, or the preset */
        break;
    case VIBE_EV_SAVE: { unsigned n;                         /* the host keeps its project now; no block runs while this is sent */
        pack_len = 0; pack_ask = 0; n = bb_store_pack(&machine, ++kept_count, kept, sizeof kept);
        if (n) vibe_store_write("set", kept, (int)n);
        smp_keep(1);
        kept_sum = seen_sum = bb_store_sum(&machine); break; }
    case VIBE_EV_EDITOR_DATA: {
        const uint8_t *b = vibe_editor_data(); int n = (int)e->value;
        if (!b || n < 1) break;
        if (b[0] == 0) page_asked = 1;
        else if (b[0] == 1 && n >= 3 && b[1] < BB_SOUNDS && b[2] < 16) put(Q_STEP, b[1], b[2]);
        else if (b[0] == 2 && n >= 2 && b[1] < 16) put(Q_PATTERN, b[1], 0);
        else if (b[0] == 3) put(Q_RUN, 0, !machine.running);
        else if (b[0] == 4 && n >= 2 && b[1] < BB_SOUNDS) { put(Q_SELECT, b[1], 0); put(Q_HEAR, b[1], 100); }
        else if (b[0] == 5 && n >= 2) { put(Q_BUTTON, b[1] ? BB_BTN_BAR_UP : BB_BTN_BAR_DOWN, 1); put(Q_BUTTON, b[1] ? BB_BTN_BAR_UP : BB_BTN_BAR_DOWN, 0); }
        break; }
    case VIBE_EV_PARAM:
        if (e->id < param_count) { int how = param_of[e->id].how; param_told[e->id] = e->value; param_wait[e->id] = 20;
            put(Q_PARAM, e->id, how == P_LEVEL ? (int)(e->value * 127.0f + 0.5f) : how == P_MUTE ? e->value >= 0.5f : (int)(e->value + 0.5f)); }
        break;
    case VIBE_EV_TOUCH: {
        int x = VIBE_TOUCH_X(e), y = VIBE_TOUCH_Y(e);
        if (help) break;
        if (e->id == VIBE_TOUCH_UP) { if (touch_bound) { put(Q_PAD, touch_bound - 1, 0); touch_bound = 0; } break; }   /* let go anywhere: the step it began on */
        if (e->id != VIBE_TOUCH_DOWN) break;
        if (!start && machine.page==BB_PAGE_FX && x>=12 && x<468 && y>=150 && y<210) {
            if (!fx_in) put(Q_SELECT,(x-12)/42,0);
            else if(x>=336 && y>=165 && smp_len[sound_now()] && !rec_live && !machine.running)
                put(Q_AUDITION,sound_now(),0);
            break;
        }
        if (y >= 40 && y < 68) { open_page(x * 6 / 480 > 5 ? 5 : x * 6 / 480); break; }   /* the tab row */
        if (!start && machine.page == BB_PAGE_SEQ) {         /* SEQ's two rows of eight: a press is the pad's, held for its values */
            int c = (x - BIG_X) / BIG_W, r = (y - BIG_Y) / BIG_H;
            if (x >= BIG_X && y >= BIG_Y && c < 8 && r < 2 && !touch_bound) { int step = machine.bar * 16 + r * 8 + c; cursor = r * 8 + c; touch_bound = 1 + (sound_now() | step << 4); put(Q_PAD, touch_bound - 1, 100); }
        } else if (y >= GRID_Y && y < GRID_Y + LANE_H * (int)BB_SOUNDS && start) {
            int sound = (y - GRID_Y) / LANE_H, s = (x - GRID_X) / STEP_W;
            if (x < GRID_X) put(Q_SELECT, sound, 0);
            else if (s >= 0 && s < 16) put(Q_STEP, sound, s);
        }
        break; }
    default: break;
    }
}

/* The host's clock (a DAW, a MIDI clock, Ableton Link): given to the instrument as the MIDI clock it already follows
 * on the FM-1, twenty-four to the quarter, made from the host's own position. Start from the middle of a song lands
 * on the right step (Song Position, as Build 101). With no host clock the instrument keeps its own tempo. */
static int host_ran; static double clock_at; static uint32_t clock_frames;
static void host_clock(double beat, int playing, unsigned frames_on)
{
    bb_inst *m = &machine;
    if (playing && !host_ran) {
        if (m->running) { bb_inst_button(m, BB_BTN_PLAY, 1); bb_inst_button(m, BB_BTN_PLAY, 0); }
        if (beat < 0.01) bb_inst_ext_start(m);
        else { bb_inst_ext_position(m, (unsigned)(beat * 4.0)); bb_inst_ext_continue(m); }
        clock_at = (double)(uint64_t)(beat * 24.0) - 1.0; clock_frames = 0;   /* MIDI's first clock after Start is the first step */
    } else if (!playing && host_ran) bb_inst_ext_stop(m);
    host_ran = playing;
    if (!playing) return;
    if (beat * 24.0 < clock_at - 1.0) clock_at = (double)(uint64_t)(beat * 24.0);      /* the host looped back */
    for (int n = 0; beat * 24.0 >= clock_at + 1.0 && n < 8; n++) { bb_inst_ext_clock(m, clock_frames); clock_frames = 0; clock_at += 1.0; }
    clock_frames += frames_on;
}

/* the next frames of sound, as the browser build makes them: in pieces on one grid of 64 frames from the start */
void vibe_on_audio(const float *in, float *l, float *r, int n)
{
    const vibe_transport_info *t = vibe_transport();
    double beat = t && t->has ? t->beat : 0.0, per_frame = t && t->has && t->bpm > 0.0f ? (double)t->bpm / 60.0 / (double)rate : 0.0;
    if (!in) in = vibe_input(0);
    if (in && watch_input) {
        float p = 0;
        for (int i=0;i<n;i++) { float v=in[i]<0?-in[i]:in[i]; if(v>p)p=v; }
        unsigned peak=p>=1?1024u:(unsigned)(p*1024);
        if(peak>__atomic_load_n(&input_peak,__ATOMIC_RELAXED)) __atomic_store_n(&input_peak,peak,__ATOMIC_RELAXED);
    }
    for (uint32_t a = asked; answered != a;) { VIBE_ACQUIRE(); answer(&asks[answered % ASKS]); answered = answered + 1; }
    bb_inst_service(&machine);
    if (pack_ask && !pack_len) { unsigned k = bb_store_pack(&machine, ++kept_count, kept, sizeof kept); pack_ask = 0; pack_len = k ? k : 0xFFFFFFFFu; }
    for (int i = 0; i < n; i++) l[i] = r[i] = 0.0f;
    for (unsigned done = 0; done < (unsigned)n;) {
        bb_hit hits[BB_LANES * 2 + 6];
        unsigned count, edge = 64u - frames_run % 64u, want = (unsigned)n - done > edge ? edge : (unsigned)n - done;
        if (t && t->has) host_clock(beat + per_frame * (double)done, t->playing, want);
        unsigned stretch = bb_inst_run(&machine, want, rate, hits, &count);
        for (unsigned i = 0; i < count; i++) if (!smp_hit(&machine, &hits[i])) bb_pads_hit(&voice, &machine, &hits[i]);
        machine.midi = 0; machine.out_notes = 0;
        smp_record(in ? in + done : 0, stretch); smp_render(&machine, in ? in + done : 0, stretch);
        voice.ext_dry = bus_dry; voice.ext_delay = bus_delay; voice.ext_spring = bus_spring; voice.ext_phase = bus_phase;
        bb_pads_render(&voice, &machine, l + done, r + done, stretch);
        live_audio(l + done,r + done,stretch,bb_inst_pos(&machine));
        done += stretch; frames_run += stretch;
    }
    for (int i = 0; i < n; i++) {
        float a = l[i] * 0.8f, b = r[i] * 0.8f;
        l[i] = a > 1.0f ? 1.0f : a < -1.0f ? -1.0f : a == a ? a : 0.0f;
        r[i] = b > 1.0f ? 1.0f : b < -1.0f ? -1.0f : b == b ? b : 0.0f;
    }
}

/* Will's colours: pink sound, blue sequencing, yellow effects, red recording */
enum { INK = 0x111111, PAPER = 0xF2EFE6, SHADE = 0xE2DDCF, PINK = 0xFF5FA2, BLUE = 0x2D6BFF, YELLOW = 0xFFD23F, RED = 0xE5322D, GREY = 0x8A8A86 };
static const char *const HELP[] = {
    "PADS", "F1 steps  F2 sounds  F3 patterns  F4 mutes", "A / B", "sound (press: hear) / preset (press: kind)",
    "DATA", "the pattern, at the next bar", "SHIFT + A / DATA", "the kit / the groove", "ENCODERS 1-4", "the four values on the page",
    "K1-K6", "SOUND ENV LFO EUCLID FX SEQ", "SEQ", "A step, B value, DATA press: on / off",
    "FX", "F1-F5 effect, F6 input (REC there: sample it)", "KEYS", "low: the sounds; from middle C: tuned",
    "- / +", "the bar shown", "RETURN", "the start page: the whole kit" };
static const char *const K_NAME[6] = { "SOUND", "ENV", "LFO", "EUCLID", "FX", "SEQ" };
static const uint32_t K_INK[6] = { PINK, PINK, PINK, BLUE, YELLOW, BLUE };
static const char *const PAD_NAME[PAD_MODES] = { "STEPS", "SOUNDS", "PATTS", "MUTES" };
static const char *const FX_NAME[5] = { "DELAY", "SPRING", "DIST", "PHASER", "PUMP" };

static char *short_name(const char *from, char *to, int room)
{
    int i = 0;
    for (; from && from[i] && i < room; i++) to[i] = from[i];
    to[i] = 0; return to;
}
static void steps_row(const bb_inst *m, unsigned lane, int x, int y, int w, int h, int gap, unsigned now, int chosen)
{
    for (unsigned s = 0; s < 16; s++) {
        const bb_step *st = &m->pattern.lane[lane].step[m->bar * 16u + s];
        int on = st->flags & BB_STEP_ON, sx = x + (int)s * (w + gap);
        uint32_t c = !on ? (s % 4 == 0 ? 0xCFCABB : 0xDDD8CA) : st->flags & BB_STEP_ACCENT ? INK : chosen ? BLUE : 0x7F97D6;
        if (m->pattern.lane[lane].mute && on) c = 0xB9B5A8;
        vg_round(sx, y, w, h, 3, c);
        if (on && st->flags & BB_STEP_FLAM) vg_rect(sx + 2, y + 2, 3, h - 4, PAPER);
        if (now == m->bar * 16u + s) vg_frame(sx - 1, y - 1, w + 2, h + 2, 1, RED);
    }
}

#include "panels.h"

void vibe_on_draw(uint16_t *fb)
{
    const bb_inst *m = &machine; char buf[24];
    int k_now = -1, big = !start && m->page == BB_PAGE_SEQ, grid = start && m->page != BB_PAGE_GLO && m->page != BB_PAGE_EDIT;
    watch_input = !start && m->page == BB_PAGE_FX && fx_in;
    smp_prepare();
    params_tell(); keep(); keep_write(); page_tell(); smp_keep(0);
    if (!bb_inst_pattern_cued(m) && asked == answered) pick = (int)bb_inst_pattern_now(m);
    vg_clear(PAPER);
    if (help) { vg_controls("THE BIG BEAT", HELP, sizeof HELP / sizeof HELP[0] / 2); return; }
    vf_begin();
    if (!start) for (int i = 0; i < 6; i++) if (K_PAGE[i] == m->page) k_now = i;
    unsigned now = m->running ? (bb_inst_pos(m) / BB_STEP_TICKS) % (m->bars * 16u) : 0xFFFFu;
    const bb_engine *eng = bb_engine_at(m->pad[m->selected].engine);

    /* the header: the kit, the pattern and bar, the tempo */
    vg_rect(0, 0, 480, 38, INK);
    vg_text(start ? "THE BIG BEAT" : K_NAME[k_now < 0 ? 0 : k_now], 12, 8, VG_MED, start ? PAPER : K_INK[k_now < 0 ? 0 : k_now], VG_LEFT);
    vg_text(bb_inst_kit_name(m), 240, 8, VG_MED, PAPER, VG_CENTER);
    vg_text(vg_itoa(m->tempo, buf), 468, 8, VG_MED, m->recording ? RED : PAPER, VG_RIGHT);
    buf[0] = 'P'; vg_itoa((int)bb_inst_pattern_now(m) + 1, buf + 1);
    vg_text(buf, 372, 4, VG_SMALL, bb_inst_pattern_cued(m) ? YELLOW : GREY, VG_LEFT);
    buf[0] = 'B'; buf[1] = 'A'; buf[2] = 'R'; buf[3] = ' '; vg_itoa(m->bar + 1, buf + 4);
    vg_text(buf, 372, 20, VG_SMALL, GREY, VG_LEFT);
    if (m->running) vg_tri(350, 12, 350, 26, 362, 19, m->recording ? RED : PAPER);

    /* the tab row: the six colour keys, and they answer a tap */
    for (int i = 0; i < 6; i++) {
        vg_round(2 + i * 80, 41, 76, 26, 5, i == k_now ? K_INK[i] : SHADE);
        vg_text(K_NAME[i], 2 + i * 80 + 38, 46, VG_BOLD, i == k_now ? INK : GREY, VG_CENTER);
        vibe_label(VB_K1 + i, K_NAME[i]); vf_key(VB_K1 + i, 2 + i * 80, 41, 76, 26);
        vibe_led_button(VB_K1 + i, K_INK[i], i == k_now ? 1.0f : 0.25f);
    }

    if (pad_mode == PADS_LIVE && !start && m->page != BB_PAGE_FX) {
        for (int i=0;i<16;i++) {
            int x=6+117*(i%4),y=72+36*(i/4),on=live_mask>>i&1;
            vg_round(x,y,112,32,4,on?INK:i<4?PINK:i<8?YELLOW:i<12?SHADE:BLUE);
            vg_text(live_label[i],x+56,y+6,VG_MED,on||i>=12?PAPER:INK,VG_CENTER);
        }
    } else if (grid) {                                             /* the whole kit: eleven lanes of sixteen steps */
        for (unsigned sound = 0; sound < BB_SOUNDS; sound++) {
            unsigned lane = bb_sound_pad(sound);
            int y = GRID_Y + (int)sound * LANE_H, chosen = lane == m->selected;
            if (chosen) vg_rect(0, y - 1, 480, LANE_H, SHADE);
            vg_text(short_name(bb_engine_at(m->pad[lane].engine)->name, buf, 8), 4, y - 2, VG_SMALL, m->pattern.lane[lane].mute ? 0xB9B5A8 : smp_len[sound] ? PINK : chosen ? INK : GREY, VG_LEFT);
            steps_row(m, lane, GRID_X, y, STEP_W - 4, LANE_H - 3, 4, now, chosen);
        }
    } else if (big) {                                       /* SEQ: the chosen sound's bar as two rows of eight, a finger wide (Codex's study, 25 December) */
        const bb_lane *ln = &m->pattern.lane[m->selected];
        vg_text(eng->name, 12, 72, VG_MED, INK, VG_LEFT);
        if (m->held != BB_NONE) { char t[12] = "STEP "; vg_itoa((int)(m->held % 16u) + 1, t + 5); vg_text(t, 468, 72, VG_MED, PINK, VG_RIGHT); }
        else { char t[12] = "BAR "; vg_itoa(m->bar + 1, t + 4); vg_text(t, 468, 72, VG_MED, GREY, VG_RIGHT); }
        for (int i = 0; i < 16; i++) {
            unsigned at = m->bar * 16u + (unsigned)i; const bb_step *st = &ln->step[at];
            int x = BIG_X + (i % 8) * BIG_W + 3, y = BIG_Y + (i / 8) * BIG_H + 3, w = BIG_W - 6, h = BIG_H - 6, on = st->flags & BB_STEP_ON;
            vg_round(x, y, w, h, 7, !on ? (i % 4 == 0 ? 0xCFCABB : 0xDDD8CA) : ln->mute ? 0xB9B5A8 : st->flags & BB_STEP_ACCENT ? INK : BLUE);
            if (on && st->flags & BB_STEP_FLAM) vg_rect(x + 5, y + 5, 5, h - 10, PAPER);
            vg_text(vg_itoa(i + 1, buf), x + w / 2, y + h / 2 - 8, VG_SMALL, on ? PAPER : GREY, VG_CENTER);
            if (m->held == at) vg_frame(x - 2, y - 2, w + 4, h + 4, 3, PINK);
            else if (cursor == i) vg_frame(x - 2, y - 2, w + 4, h + 4, 2, INK);
            if (now == at) vg_rect(x + 6, y + h - 7, w - 12, 3, RED);
            vf_button(100 + i, x, y, w, h);
        }
    } else {                                                /* a page about the chosen sound */
        int w = name_width(eng->name);                      /* the name in Will's lettering, centred, at his size; else plain */
        if (w > 0 && w <= 470) name_draw(fb, eng->name, (480 - w) / 2, 72, INK);
        else vg_text(eng->name, 240, 84, VG_BIG, INK, VG_CENTER);
        vg_text(eng->from, 12, 130, VG_SMALL, GREY, VG_LEFT);
        vg_text(b_kind ? "B: KIND" : "B: PRESET", 468, 130, VG_SMALL, GREY, VG_RIGHT);
        if (m->page == BB_PAGE_FX) vg_text(fx_in ? "AUDIO IN" : FX_NAME[m->fx_layer > 4 ? 4 : m->fx_layer], 240, 128, VG_BOLD, 0xB8860B, VG_CENTER);
        if (m->page == BB_PAGE_GLO) { char t[8]; vg_itoa(m->tempo, t); w = bpm_width(t); bpm_draw(fb, t, (480 - w) / 2, 150, INK); }
        else if (m->page == BB_PAGE_FX && fx_in) panel_input((unsigned)sound_now());
        else if (m->page == BB_PAGE_FX) panel_sends(m);
        else if (m->page == BB_PAGE_ENV) panel_env(m);
        else if (m->page == BB_PAGE_LFO && !m->lfo_layer) panel_lfo(m);
        else if (m->page == BB_PAGE_ARP) panel_euclid(m,now);
        else if (m->page == BB_PAGE_HOME) panel_sound(m);
        else steps_row(m, m->selected, 12, 150, 24, 40, 5, now, 1);
    }

    /* the four values, in the four columns the host turns by a drag */
    const char *names[BB_PARAMS];
    bb_engine_param_names(m->pad[m->selected].engine, names);
    for (unsigned k = 0; k < 4; k++) {
        int x = 10 + (int)k * 115;
        static const char *const IN_NAME[4] = { "LEVEL", "DELAY", "SPRING", "PHASER" };
        int in_page = fx_in && !start && m->page == BB_PAGE_FX;
        static const char *const SEQ_NAME[4] = { "SWING", "QUANTIZE", "GRID", "" };
        const char *name = in_page ? IN_NAME[k] : m->page == BB_PAGE_SEQ && m->held == BB_NONE ? SEQ_NAME[k] : bb_inst_knob_name(m, k, names), *text = in_page ? 0 : bb_inst_knob_text(m, k);
        unsigned max = in_page ? 127u : bb_inst_knob_max(m, k), v = in_page ? in_set[k] : bb_inst_knob_value(m, k);
        if (m->page == BB_PAGE_LFO && !m->lfo_layer && m->held == BB_NONE) {
            static const char *const shape[] = {"TRI", "SQUARE", "RAMP", "RANDOM"};
            static const char *const dest[] = {"PITCH", "DECAY", "EMPH", "LEVEL", "MORE 1", "MORE 2", "MORE 3", "MORE 4"};
            if (k == 1 && m->lfo_shape < 4) text = shape[m->lfo_shape];
            if (k == 3 && m->pad[m->selected].lfo_to < 8) text = dest[m->pad[m->selected].lfo_to];
        }
        vg_text(name ? name : "", x + 57, 220, VG_SMALL, GREY, VG_CENTER);
        vg_text(text ? text : vg_itoa((int)v, buf), x + 57, 238, VG_BIG, INK, VG_CENTER);
        vibe_led_ring(VE_1 + (int)k, max ? (float)v / (float)max : 0.0f, 0); vf_encoder(VE_1 + (int)k, x + 8, 216, 99, 58);
    }

    /* F1-F6: captions on the display, right above the keys */
    for (int f = 0; f < 6; f++) {
        const char *cap = ""; int lit = 0;
        if (!start && m->page == BB_PAGE_FX) { if (f < 5) { cap = FX_NAME[f]; lit = !fx_in && m->fx_layer == f; } else { cap = "IN"; lit = fx_in; } }
        else if (f < PAD_MODES) { cap = PAD_NAME[f]; lit = pad_mode == f; }
        else if (!start) { cap = f == 4 ? "LIVE" : "RETURN"; lit = f == 4 && pad_mode == PADS_LIVE; }
        else if (start) { cap = f == 4 ? "LEVEL" : "GLOBAL"; lit = f == 4 ? m->page == BB_PAGE_EDIT : m->page == BB_PAGE_GLO; }
        vg_rect(f * 80 + 1, 284, 78, 36, lit ? INK : SHADE);
        vg_text(cap, f * 80 + 40, 294, VG_BOLD, lit ? PAPER : INK, VG_CENTER);
        vibe_label(VB_F1 + f, cap); if (cap[0]) vf_key(VB_F1 + f, f * 80 + 1, 284, 78, 36);
    }

    vf_end(RED);

    /* the pads, however many the panel has */
    for (int i = 0; i < (panel.pads > 16 ? panel.pads : 16) && i < VIBE_PADS_MAX; i++) {
        uint32_t c = 0; float level = 0.0f;
        if (pad_mode == PADS_STEPS) {
            int sound, step;
            if (pad_place(i, &sound, &step)) {
                const bb_step *st = &m->pattern.lane[bb_sound_pad((unsigned)sound)].step[step];
                int on = st->flags & BB_STEP_ON, here = now == (unsigned)step;
                c = here ? 0xFFFFFF : sound == sound_now() ? BLUE : PINK; level = here ? 1.0f : !on ? 0.0f : st->flags & BB_STEP_ACCENT ? 1.0f : 0.4f;
            }
        } else if (pad_mode == PADS_SOUNDS) { if (i < (int)BB_SOUNDS) { c = PINK; level = bb_sound_pad((unsigned)i) == m->selected ? 1.0f : 0.3f; } }
        else if (pad_mode == PADS_PATTERNS && i < 16) {
            unsigned used = bb_inst_pattern_used(m);
            c = bb_inst_pattern_cued(m) == (unsigned)i + 1 ? YELLOW : BLUE;
            level = bb_inst_pattern_now(m) == (unsigned)i || bb_inst_pattern_cued(m) == (unsigned)i + 1 ? 1.0f : used >> i & 1 ? 0.35f : 0.0f;
        } else if (pad_mode == PADS_MUTES && i < (int)BB_SOUNDS) { c = RED; level = m->pattern.lane[bb_sound_pad((unsigned)i)].mute ? 1.0f : 0.15f; }
        else if (pad_mode == PADS_LIVE && i < 16) {
            c = i < 4 ? PINK : i < 8 ? YELLOW : i < 12 ? PAPER : BLUE;
            level = live_mask >> i & 1 ? 1.f : .25f;
        }
        vibe_led_pad(i, c, level);
    }
}

#include "stage.h"
