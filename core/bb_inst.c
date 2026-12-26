/* SPDX-License-Identifier: GPL-3.0-only */
#include "bb_inst.h"
#include <string.h>
#include "bb_patterns.h"
#if BB1
#include "../voice/bb_scene.h"
#include "../voice/bb_pads.h"
#define BASS_CHOSEN(m) ((m)->selected == BB_LANES - 1)   /* BB1 3.0: Dillo's lane, whose steps' fourth value is the resonance */
#else
#define BASS_CHOSEN(m) 0
#endif
#ifdef BB_INST_COMPACT_BANK_PUT
int BB_INST_COMPACT_BANK_PUT(unsigned slot, const bb_pattern *pattern, unsigned loop);
#else
#define BB_INST_COMPACT_BANK_PUT bb_bank_put
#endif

static unsigned kit_count; static void (*kit_apply)(bb_inst *, unsigned); static const char *(*kit_name)(unsigned), *(*kit_family)(unsigned);
static unsigned (*engine_kind)(unsigned);
void bb_inst_set_kinds(unsigned (*kind)(unsigned engine)) { engine_kind = kind; }
static unsigned (*engine_mores)(unsigned engine);
void bb_inst_set_mores(unsigned (*count)(unsigned engine)) { engine_mores = count; }
/* Build 122: after a set is read. An LFO sent to a MORE its sound's engine does not have (a set made by hand, or by
 * a build whose engine had more of them) goes back to PITCH at no amount, as a change of engine leaves it. Only when
 * the engines' own count is known: at start-up the set may be read before the sounds are set up. */
void bb_inst_lfo_tidy(bb_inst *m)
{
    if (!engine_mores) return;
    for (unsigned i = 0; i < BB_PADS; i++)
    {
        if (m->pad[i].lfo_to >= BB_LFO_MORE + bb_inst_mores(m->pad[i].engine)) { m->pad[i].lfo_to = BB_LFO_PITCH; m->pad[i].lfo_amount = 0; }
        if (m->pad[i].follow_to >= BB_LFO_MORE + bb_inst_mores(m->pad[i].engine)) { m->pad[i].follow_to = BB_LFO_PITCH; m->pad[i].follow_amount = 0; }
    }
}
unsigned bb_inst_mores(unsigned engine) { unsigned n = engine_mores ? engine_mores(engine) : 0u; return n > BB_MORE ? BB_MORE : n; }
void bb_inst_set_kits(unsigned count, void (*apply)(bb_inst *, unsigned), const char *(*name)(unsigned), const char *(*family)(unsigned)) { kit_count = count; kit_apply = apply; kit_name = name; kit_family = family; }
unsigned bb_inst_kit_count(void) { return kit_count; }
const char *bb_inst_kit_family(const bb_inst *m) { return kit_family && m->kit < kit_count ? kit_family(m->kit) : ""; }
const char *bb_inst_kit_text(unsigned kit, int family) { return kit >= kit_count ? 0 : family ? (kit_family ? kit_family(kit) : "") : (kit_name ? kit_name(kit) : ""); }
int bb_inst_kit(bb_inst *m, unsigned kit) { if (!kit_apply || kit >= kit_count) return 0; m->touched++; kit_apply(m, kit); return 1; }
const char *bb_inst_kit_name(const bb_inst *m) { return kit_name && m->kit < kit_count ? kit_name(m->kit) : ""; }

/* a held step's own value for each of the four parameters rides in these lock slots */
static const uint8_t LOCK_OF[BB_PARAMS] = {BB_LOCK_TUNE, BB_LOCK_DECAY, BB_LOCK_TONE, BB_LOCK_LEVEL};
static unsigned clamp(int v, int lo, int hi) { return (unsigned)(v < lo ? lo : v > hi ? hi : v); }

void bb_inst_fx_defaults(bb_inst *m)
{
    static const uint8_t more[BB_FXM] = {40, 64, 64, 64, 64, 0, 100, 64};
    m->fx_set[BB_FXSET_TIME] = 97; m->fx_set[BB_FXSET_REPEAT] = 53; m->fx_set[BB_FXSET_SIZE] = 64; m->fx_set[BB_FXSET_RATE] = 40;   /* 375 ms, three or four echoes */
    for (unsigned i = 0; i < BB_FXM; i++) m->fx_more[i] = more[i];
}
static void style_fills_build(void);
#if defined(BB_PATTERN_POOL) && BB_PATTERN_POOL && defined(BB_COMPACT_PLAYBACK) && BB_COMPACT_PLAYBACK
/* The pool owns one immutable, pinned view for the audio reader. While an edit
 * or slot handoff is being committed, the reader falls back to m->pattern;
 * the foreground republishes and pins the compact image before enabling it. */
static void compact_view_disable(bb_inst *m)
{
    m->compact_ready = 0;
    bb_bank_active_clear();
}
static int compact_view_sync(bb_inst *m)
{
    if (m->compact_ready && m->compact_slot == m->pat_now && m->compact_revision == m->pat_edit && bb_bank_active_view())
        return 1;

    uint16_t revision = m->pat_edit;
    int edited_active = m->compact_slot == m->pat_now && m->compact_revision != revision;
    compact_view_disable(m);
    if ((edited_active || !bb_bank_has(m->pat_now)) && !BB_INST_COMPACT_BANK_PUT(m->pat_now, &m->pattern, m->loop))
        return 0;
    /* auto_write() can edit this pattern from the audio interrupt while the
     * foreground packs it. Never label that packed image with the newer
     * revision: leave playback on the expanded pattern and retry next loop. */
    if (m->pat_edit != revision) return 2;
    if (!bb_bank_active_set(m->pat_now)) return 0;
    m->compact_slot = m->pat_now;
    m->compact_revision = revision;
    m->compact_ready = 1;
    if (m->pat_edit != revision) {
        compact_view_disable(m);
        return 2;
    }
    return 1;
}
#endif
void bb_inst_init(bb_inst *m, unsigned engines, unsigned (*engine_for)(unsigned midi_note))
{
    style_fills_build();                         /* Build 88: each style's breaks, once (bb_groove_fill) */
    memset(m, 0, sizeof *m);
    bb_pattern_clear(&m->pattern);
    for (unsigned k = 0; k < BB_PADS; k++) {
        m->pad[k].engine = (uint16_t)(engine_for ? engine_for(bb_key_note(k)) : 0);
        m->pad[k].volume = 100;
        memset(m->pad[k].param, 64, BB_PARAMS);
        m->pad[k].param[BB_PARAM_RANDOM] = 0;
        bb_pad_more_reset(&m->pad[k]);
    }
#if BB1
    bb_pad_bass_defaults(&m->pad[BB_LANES - 1]);
#endif
    m->env[BB_ENV_ATTACK] = 0; m->env[BB_ENV_DECAY] = 64; m->env[BB_ENV_RANDOM] = 0; m->env[BB_ENV_RELEASE] = 64;
    m->quantize = 127;
    m->glow = 3; m->lfo_rate = 40; m->volume = 100; m->polyphony = 8; m->drive = 64; m->punch = 64; m->pump[1] = 64; for (unsigned i = 0; i < BB_PADS; i++) m->pump_it[i] = 127; m->engines = (uint16_t)(engines ? engines : 1);
    bb_inst_fx_defaults(m);
    m->selected = 7;                             /* the first C: the bass drum */
    m->bars = m->want_bars = 1; m->tempo = 120; m->held = BB_NONE;
    m->e_steps = 16;
    m->midi_notes_out = 1;
}

/* From low F, the semitone within the octave says which row a key is in. */
static int key_row(unsigned key, int *index)
{
    static const uint8_t black[12] = {0, 1, 0, 1, 0, 0, 1, 0, 1, 0, 1, 0};
    if (key >= BB_KEYS) return -1;
    int w = 0, b = 0;
    for (unsigned k = 0; k < key; k++) { if (black[(5u + k) % 12u]) b++; else w++; }
    int is_black = black[(5u + key) % 12u];
    *index = is_black ? b : w;
    return is_black;
}
int bb_key_white(unsigned key) { int i; return key_row(key, &i) == 0 ? i : -1; }
int bb_key_black(unsigned key) { int i; return key_row(key, &i) == 1 ? i : -1; }
/* pads are numbered from MIDI note 29: 7 is note 36, the bass drum */
#if BB1
/* BB1 3.0: the eleventh black key is Dillo, the bass line (the last lane, voice/bb_bass.h). The drum that key had
 * (the ride's place) still plays what a groove gives it; it is only no longer on a key. */
static const uint8_t KEYS_BB1[BB_SOUNDS] = {7, 9, 8, 10, 13, 17, 12, 16, 19, 20, 26};
#define SOUND KEYS_BB1
_Static_assert(BB_LANES - 1 == 26, "the bass is the last lane");
#else
static const uint8_t SOUND[BB_SOUNDS] = {7, 9, 8, 10, 13, 17, 12, 16, 19, 20, 22};
#endif
/* Chosen so that no factory groove loses a hit: no two sounds that play on the same step share one of the eleven
 * (Codex's check of 24 November found 13 such steps in three grooves under the first table). Hand drums go to the
 * toms, the tambourine to the ride, the fourth tom up to the high one. */
static const uint8_t SOUND_FOR[BB_PADS] = {12, 12, 19, 8, 10, 8,                    /* notes 29..34: low and high hand drums, a second rim, and whatever else a kit keeps there */
                                           7, 7, 8, 9, 10, 9, 12, 13, 12, 13, 16, 17, 19, 19, 20, 19, 22, 20, 22, 22, 20};
unsigned bb_sound_pad(unsigned sound) { return SOUND[sound < BB_SOUNDS ? sound : 0]; }
int bb_pad_sound(unsigned pad) { for (int i = 0; i < BB_SOUNDS; i++) if (SOUND[i] == pad) return i; return -1; }
unsigned bb_pad_sound_for(unsigned pad) { return pad < BB_PADS ? SOUND_FOR[pad] : SOUND[0]; }
#if BB1
/* the bass as it starts, and as it stays when a kit is chosen: a kit is the drums */
void bb_pad_bass_defaults(bb_pad *p)
{
    p->volume = 110; p->param[BB_PARAM_PITCH] = 64; p->param[BB_PARAM_DECAY] = 50; p->param[BB_PARAM_EMPHASIS] = 44; p->param[BB_PARAM_RANDOM] = 96;
    p->more[0] = 84; p->more[1] = 100; p->more[2] = 0; p->more[3] = 30;
}
#endif
unsigned bb_sound_key(unsigned sound) { unsigned k = 0; while (k < BB_KEYS && bb_key_black(k) != (int)sound) k++; return k; }
/* Build 48, Will, 25 November: "decay parameters on all sounds should go much lower - the envelope decay and
 * release parameters should only affect the sound when set above or below 50." A sound's DECAY now reaches a
 * twentieth of its length where it reached three tenths; RELEASE is a bias about its middle where it was a gate
 * that only let go at the top. Kits and sets kept before this hold the old numbers: these give the new number for
 * the same sound. */
uint8_t bb_decay_was(uint8_t old) { return old >= 64 ? old : (uint8_t)(64 - ((64 - (int)old) * 4019 + 5000) / 10000); }   /* ln 0.3 / ln 0.05 = 0.4019 */
uint8_t bb_release_was(uint8_t old) { return old >= 127 ? 64 : (uint8_t)(((unsigned)old * 63u + 63u) / 126u); }
/* The effects are global (Will, 25 November: "fx should be global"): every sound has the amount `from` has. */
void bb_inst_fx_global(bb_inst *m, unsigned from)
{
    if (from >= BB_PADS) return;
    for (unsigned p = 0; p < BB_PADS; p++) for (unsigned f = 0; f < BB_FX; f++) m->fx[p][f] = m->fx[from][f];
}
int bb_inst_locking(const bb_inst *m) { return m->held != BB_NONE && m->page == BB_PAGE_HOME; }     /* the effects are the whole machine's (Will, 25 November): no step has its own */
static const uint8_t LOCK_OF_KNOB[4] = {BB_LOCK_TUNE, BB_LOCK_DECAY, BB_LOCK_TONE, BB_LOCK_LEVEL};
int bb_inst_locks(const bb_inst *m, unsigned knob)
{
    if (m->held == BB_NONE || knob >= 4) return -1;
    if (m->page == BB_PAGE_HOME) return LOCK_OF_KNOB[knob];
    return -1;
}
/* Stepped automation (Will, 25 November, 21:31: "i want it to allow me to record stepped automation when holding rec
 * while in home"). REC held on Home while it plays: a turn of Pitch, Decay or the third knob does not move the sound
 * itself; the value it reaches is written, step by step as the bar goes by, onto each step the chosen sound plays,
 * as that step's own. Let REC go and the writing stops; what was written stays. A REC that was only tapped is still
 * the record switch. The fourth knob (Random) has no value a step can carry, so it is left alone. */
int bb_inst_automating(const bb_inst *m) { return m->rec_held && m->running && m->page == BB_PAGE_HOME; }
static void auto_write(bb_inst *m, unsigned step_count)
{
    bb_lane *l = &m->pattern.lane[m->selected];
    unsigned len = l->length ? l->length : 16u, at = step_count % len;
    if (!(l->step[at].flags & BB_STEP_ON)) return;
    m->pat_edit++; /* a queued pattern must retain this write before the bar line */
    for (unsigned k = 0; k < 3; k++) if (m->auto_mask >> k & 1u) bb_step_lock(&m->pattern, m->selected, at, LOCK_OF_KNOB[k], m->auto_val[k]);
}
static unsigned (*kit_now)(unsigned);
void bb_inst_set_kit_was(unsigned (*now)(unsigned was)) { kit_now = now; }
unsigned bb_inst_kit_was(unsigned was) { return kit_now ? kit_now(was) : was; }

/* The pattern is as long as the last bar with a step in it (Will: further bars are used only if steps have been
 * recorded to them); every sound loops over that. While it plays, a change of length waits for the next bar line. */
static unsigned groove_len(unsigned groove);      /* Build 81: a factory groove's own loop in steps; 0: none */
/* A groove with its own loop (a 3/4 rhythm of 48 steps, a triplet one of 24) keeps it (m->loop) until a hit is put
 * past it; then the pattern is whole bars again. Build 82: decided by the step, not by the bar it falls in (Codex,
 * issue 6: a hit on step 25 of a 24-step loop is in the same second bar, and was left outside the loop). */
/* Build 128: where the pattern being played is: ticks since it began (the transport's tick until a pattern is changed) */
static inline uint32_t pos(const bb_inst *m) { return bb_inst_pos(m); }
static unsigned loop_len(const bb_inst *m)
{
    return m->loop && (m->loop + 15u) / 16u == m->bars ? m->loop : m->bars * 16u;
}
static void take_bars(bb_inst *m)
{
    m->bars = m->want_bars;
    unsigned len = loop_len(m), changed = 0;
    for (unsigned l = 0; l < BB_PADS; l++) {
        if (m->pattern.lane[l].length != (uint8_t)len) changed = 1;
        m->pattern.lane[l].length = (uint8_t)len;
    }
    /* Build 144: the lengths are the pattern's. This runs at a bar line, from the audio side, after the edit that
     * asked for the bar was already packed: without a new revision the packed pattern kept its old length and the
     * new bar was not played (and a pattern kept for a change of pattern lost it). */
    if (changed) m->pat_edit++;
}
static void recount(bb_inst *m)
{
    unsigned bars = 1;
    if (m->loop) {
        for (unsigned l = 0; l < BB_PADS && m->loop; l++)
            for (unsigned s = m->loop; s < BB_STEPS; s++)
                if (m->pattern.lane[l].step[s].flags & BB_STEP_ON) { m->loop = 0; break; }
        if (m->loop) bars = (m->loop + 15u) / 16u;
    }
    for (unsigned l = 0; l < BB_PADS; l++)
        for (unsigned s = 16; s < BB_STEPS; s++)
            if ((m->pattern.lane[l].step[s].flags & BB_STEP_ON) && s / 16u + 1u > bars) bars = s / 16u + 1u;
    m->want_bars = (uint8_t)bars;
    if (!m->running) take_bars(m);
}

void bb_inst_steps_edited(bb_inst *m) { m->pat_edit++; recount(m); }

/* velocity 0 is a key: the sound's own level. from_midi marks a hit that must not be sent out as a note again. */
static void strike(bb_inst *m, unsigned pad, unsigned velocity, int from_midi)
{
    if (m->auditions >= sizeof m->audition / sizeof m->audition[0]) return;
    m->audition_velocity[m->auditions] = (uint8_t)velocity;
    m->audition_midi[m->auditions] = (uint8_t)(from_midi != 0);
    bb_hit *h = &m->audition[m->auditions++];
    h->lane = (uint8_t)pad; h->accent = 0; h->ratchet_hit = 0; h->strike = 0; h->velocity = 0; h->slide = 0; h->slide_pitch = BB_LOCK_KEEP;
    memset(h->lock, BB_LOCK_KEEP, sizeof h->lock);
}
int bb_inst_hear_step(bb_inst *m, unsigned pad, unsigned step)
{
    if (pad >= BB_PADS || step >= BB_STEPS || m->auditions >= sizeof m->audition / sizeof m->audition[0]) return 0;
    const bb_step *s = &m->pattern.lane[pad].step[step];
    strike(m, pad, 0, 1);                                        /* heard only: an editor's preview is not sent out as a MIDI note (a DAW routed back would play it too) */
    bb_hit *h = &m->audition[m->auditions - 1u];
    h->accent = (uint8_t)!!(s->flags & BB_STEP_ACCENT);
    if (s->flags & BB_STEP_ON) { h->strike = (uint8_t)bb_step_strike(s); h->velocity = (uint8_t)bb_lane_velocity(&m->pattern.lane[pad], step); }
    if (s->lock) memcpy(h->lock, m->pattern.lock[s->lock - 1u], sizeof h->lock);
    return 1;
}
/* A sound played by hand, from a key or a MIDI note: heard, and recorded to the nearest step if REC is on while playing. */
/* Build 153: the steps played by hand, bar by bar. A hit is of the bar its nearest step is in, so one played a
 * moment early for the downbeat is the next bar's first step, and one on the bar line itself is not the last bar's. */
static void heard_roll(bb_inst *m, uint32_t bar)
{
    if (bar == m->heard_bar) return;
    m->heard_last = bar == m->heard_bar + 1u ? m->heard_now : 0u; m->heard_now = 0; m->heard_bar = bar;
}
static void play(bb_inst *m, unsigned pad, unsigned velocity, int from_midi)
{
    if (m->running) { uint32_t at = (m->tick + BB_STEP_TICKS / 2u) / BB_STEP_TICKS; heard_roll(m, at / 16u); m->heard_now |= (uint16_t)(1u << at % 16u); }
    if (m->running && m->recording) {
        m->pat_edit++;
        bb_lane *l = &m->pattern.lane[pad];
        unsigned len = l->length ? l->length : 16u, at = (unsigned)(((pos(m) + BB_STEP_TICKS / 2u) / BB_STEP_TICKS) % len);
        uint32_t grid = (pos(m) + BB_STEP_TICKS / 2u) / BB_STEP_TICKS * BB_STEP_TICKS;
        /* Build 100: where it was played is kept (the step's nudge, marked played); QUANTIZE decides how much of it is
         * heard, and turning it back and forth never loses the take */
        int off = (int)pos(m) - (int)grid; off = off < -BB_NUDGE ? -BB_NUDGE : off > BB_NUDGE ? BB_NUDGE : off;
        /* Build 117: and how hard, as one of three strengths (a key, which has no velocity, is a normal step) */
        if (!(l->step[at].flags & BB_STEP_ON)) { l->step[at] = (bb_step){.flags = BB_STEP_ON | BB_STEP_PLAYED, .nudge = (int8_t)off}; bb_lane_set_strike(l, at, 0); if (from_midi && velocity) bb_lane_set_velocity(l, at, velocity > 127u ? 127u : velocity); }   /* Build 121: and exactly how hard */
        int heard = (l->step[at].flags & BB_STEP_PLAYED) ? l->step[at].nudge * (127 - (int)m->quantize) / 127 : l->step[at].nudge;
        if ((int32_t)grid + heard > (int32_t)pos(m)) return;   /* that step is about to sound it */
    }
    strike(m, pad, velocity, from_midi);
}
static void euclid_read(bb_inst *m)
{
    /* Build 132: the knobs show the chosen sound's own figure, which is the pattern's (until then they counted the
     * hits in the bar shown and wrote over it) */
    const uint8_t *e = m->pattern.euclid[m->selected];
    m->e_steps = (uint8_t)bb_euclid_steps(&m->pattern, m->selected);
    m->e_hits = e[BB_EUCLID_HITS] > m->e_steps ? m->e_steps : e[BB_EUCLID_HITS];
    m->e_rotate = (uint8_t)(e[BB_EUCLID_TURN] % m->e_steps);
}
/* Build 132: the figure is laid over the sound as it plays and no step is written (bb_seq.h). The steps that were
 * put in by hand or played in stay, and are heard as they are. */
static void euclid_write(bb_inst *m)
{
    m->pat_edit++;
    uint8_t *e = m->pattern.euclid[m->selected];
    e[BB_EUCLID_HITS] = m->e_hits; e[BB_EUCLID_STEPS] = m->e_steps; e[BB_EUCLID_TURN] = m->e_rotate;
    m->touched++;
}
static void undo_keep(bb_inst *m);
/* EUCLID pressed again on its own page: the figure is written into the sound's steps (plain hits where there was
 * none, as far as the lane is long) and taken off. SELECT + OCT- puts the steps back as they were. */
static void euclid_keep(bb_inst *m)
{
    bb_lane *l = &m->pattern.lane[m->selected];
    if (!m->pattern.euclid[m->selected][BB_EUCLID_HITS]) return;
    m->pat_edit++;
    undo_keep(m);
    unsigned length = l->length && l->length <= BB_STEPS ? l->length : 16u;
    for (unsigned s = 0; s < length; s++)
        if (!(l->step[s].flags & BB_STEP_ON) && bb_euclid_over(&m->pattern, m->selected, s)) {
            bb_step_unlock(&m->pattern, m->selected, s); l->step[s] = (bb_step){.flags = BB_STEP_ON}; l->velocity[s] = 0;
        }
    m->pattern.euclid[m->selected][BB_EUCLID_HITS] = 0;
    recount(m); euclid_read(m);
}
int bb_inst_euclid_glow(const bb_inst *m, unsigned white)
{
    const bb_lane *l = &m->pattern.lane[m->selected];
    unsigned s = m->bar * 16u + white, length = l->length && l->length <= BB_STEPS ? l->length : 16u;
    return m->page == BB_PAGE_ARP && white < 16u && s < length && bb_euclid_over(&m->pattern, m->selected, s);
}
static void select_pad(bb_inst *m, unsigned pad)
{
    m->selected = (uint8_t)pad; m->held = BB_NONE;
    if (m->page == BB_PAGE_ARP) euclid_read(m);
}
/* Choose a sound without striking it: for a panel that has a control for it (the VIBE's encoder A). */
void bb_inst_select(bb_inst *m, unsigned pad) { if (pad < BB_PADS) select_pad(m, pad); }

/* What SELECT + OCT- puts back: the chosen sound's lane, and the pattern's table of steps' own values with which
 * step of every lane points where (a step's own values are shared storage, so they go back as a whole). */
static void undo_keep(bb_inst *m)
{
    m->undo.have = 1; m->undo.pad = m->selected; m->undo.lane = m->pattern.lane[m->selected];
    memcpy(m->undo.lock, m->pattern.lock, sizeof m->undo.lock); memcpy(m->undo.lock_used, m->pattern.lock_used, sizeof m->undo.lock_used);
    for (unsigned l = 0; l < BB_LANES; l++) for (unsigned st = 0; st < BB_STEPS; st++) m->undo.lanes_lock[l][st] = m->pattern.lane[l].step[st].lock;
}
static void undo_swap(bb_inst *m)
{
    if (!m->undo.have || m->undo.pad >= BB_PADS) return;
    m->pat_edit++;
    unsigned pad = m->undo.pad;
    bb_lane was = m->pattern.lane[pad]; static uint8_t lock[BB_LOCKS][BB_LOCK_PARAMS], used[BB_LOCKS / 8], lanes[BB_LANES][BB_STEPS];
    memcpy(lock, m->pattern.lock, sizeof lock); memcpy(used, m->pattern.lock_used, sizeof used);
    for (unsigned l = 0; l < BB_LANES; l++) for (unsigned st = 0; st < BB_STEPS; st++) lanes[l][st] = m->pattern.lane[l].step[st].lock;
    uint8_t mute = m->pattern.lane[pad].mute;
    m->pattern.lane[pad] = m->undo.lane; m->pattern.lane[pad].mute = mute;      /* a mute is not an edit */
    memcpy(m->pattern.lock, m->undo.lock, sizeof lock); memcpy(m->pattern.lock_used, m->undo.lock_used, sizeof used);
    for (unsigned l = 0; l < BB_LANES; l++) for (unsigned st = 0; st < BB_STEPS; st++) if (l != pad) m->pattern.lane[l].step[st].lock = m->undo.lanes_lock[l][st];
    m->undo.lane = was; memcpy(m->undo.lock, lock, sizeof lock); memcpy(m->undo.lock_used, used, sizeof used); memcpy(m->undo.lanes_lock, lanes, sizeof lanes);
    m->held = BB_NONE; m->selected = (uint8_t)pad; recount(m); take_bars(m);
}
int bb_inst_muted(const bb_inst *m, unsigned pad) { return pad < BB_PADS && m->pattern.lane[pad].mute; }
int bb_inst_filling(const bb_inst *m) { return m->fill; }
/* Will, 25 November, 21:21: "holding seq should bring the clear screen up after 3 seconds of being held". Until then
 * SEQ held is only SEQ, and the knobs are the page's own. */
int bb_inst_clearing(const bb_inst *m) { return m->clear_on; }
unsigned bb_inst_clear_spokes(const bb_inst *m) { return m->clear_on ? m->clear_n : 0u; }
unsigned bb_inst_clear_knob(const bb_inst *m) { return m->clear_on ? m->clear_knob : 0u; }
/* The beats of the bar glow on the keys (Will, 25 November: "we should get the 1,5,9 and 13 steps lit up at 25% when
 * in home and seq"): white key `white` (0..15), when its step is not lit for anything else. */
int bb_inst_beat_glow(const bb_inst *m, unsigned white) { return (m->page == BB_PAGE_HOME || m->page == BB_PAGE_SEQ) && white < 16u && (white & 3u) == 0; }

/* pat_edit tracks bytes owned by the pattern bank, not every panel touch.
 * Page/modifier/voice/FX changes leave a staged pattern valid for its bar line.
 * Pattern-writing paths invalidate before mutation; touched separately keeps
 * the editor's existing every-event revision policy. */
void bb_inst_key(bb_inst *m, unsigned key, int down)
{
    m->touched++;
    if (key >= BB_KEYS) return;
    int white = bb_key_white(key), black = bb_key_black(key);
#if BB1
    if (m->home_down && !m->sel) {
        if (!down) return;
        if (black == 0 || black == 1) {
            m->b_focus = (uint8_t)black;
            m->held = BB_NONE; m->repeat = 0;
            if (black && !m->second.level && !m->second.muted) {
                unsigned any = 0;
                for (unsigned i = 0; i < BB_STEPS; i++) any |= m->second.on[i];
                if (!any) m->second.level = 100;
            }
        } else if (white >= 0 && (unsigned)white < bb_scene_count()) {
            m->pat_edit++; /* reserve a whole-pattern replacement, including its deferred foreground path */
            m->held = BB_NONE; m->repeat = 0; m->b_preview = 0;
            if (m->scene_defer) { m->scene_want = (uint8_t)(white + 1); m->scene_shown = m->scene_want; }
            else bb_scene_load(m, (unsigned)white);
        }
        return;
    }
    if (m->b_focus) {
        if (!down) return;
        if (black == BB_SOUNDS - 1) {
            m->b_focus = 0;  /* Dillo is always the last black key. */
        } else {
            if (black >= 0 && black < BB_SOUNDS - 1) {
                m->b_row = (uint8_t)black;
                m->b_preview |= (uint16_t)(1u << black);
            } else if (white >= 0) {
                unsigned s = 16u * m->bar + (unsigned)white;
                if (s >= BB_STEPS) return;
                uint16_t bit = (uint16_t)(1u << m->b_row);
                if (!(m->second.on[s] & bit)) {
                    m->second.on[s] |= bit;   /* written, not heard: a white key is silent, as on A (Will's rule; a black key auditions) */
                } else if (!(m->second.accent[s] & bit)) m->second.accent[s] |= bit;
                else { m->second.on[s] &= ~bit; m->second.accent[s] &= ~bit; }
            }
            return;
        }
    }
#endif
    if (white < 0) {                             /* a black key: one of the eleven sounds. Heard, chosen, and recorded if REC is on while playing */
        if (black < 0 || black >= BB_SOUNDS) return;
        /* Mute (Build 43) and solo (Build 46) on SELECT + a black key are gone (Will, 25 November: "solo and mute will
         * be reworked and needs more deliberate UX"). A black key chooses its sound and plays it, SELECT held or not. */
        /* Build 100, the ratchet (Will, 25 November: "a dedicated ratchet function"; Joe, 2 December: go ahead): while
         * it plays, SELECT + a black key held repeats that sound on every sixteenth, on the grid, until the key is let
         * go; with REC on, each repeat is written as a step. */
        if (!down) { if (m->repeat == SOUND[black] + 1u) m->repeat = 0; return; }
        select_pad(m, SOUND[black]);
        if (m->sel && m->running) { m->repeat = (uint8_t)(SOUND[black] + 1u); return; }
        play(m, SOUND[black], 0, 0);
        return;
    }
    /* on every page the sixteen white keys are the chosen sound's steps in this bar */
    unsigned step = m->bar * 16u + (unsigned)white;
    bb_lane *l = &m->pattern.lane[m->selected];
    /* Build 128: SELECT + one of the first eight white keys on HOME: that pattern of the set, from the next bar line */
    if (m->sel && m->page == BB_PAGE_HOME && m->held == BB_NONE) { if (down && white < (int)BB_PANEL_PATTERNS) bb_inst_pattern(m, (unsigned)white); return; }
    if (down && m->sel && m->page == BB_PAGE_SEQ) {   /* Build 100: SELECT + a step: its flam on or off (a step put in if none) */
        m->pat_edit++;
        undo_keep(m);
        bb_step *f = &l->step[step];
        if (!(f->flags & BB_STEP_ON)) { bb_step_unlock(&m->pattern, m->selected, step); *f = (bb_step){.flags = BB_STEP_ON | BB_STEP_FLAM}; l->velocity[step] = 0; recount(m); }
        else f->flags ^= BB_STEP_FLAM;
        return;
    }
    if (down) undo_keep(m);
    if (!down) {
        if (m->held != step) return;
        /* a tap on a step that was already on: a plain hit becomes an accent, an accent goes out. So a step goes
         * off, on, accent, off; holding it to turn a knob changes nothing but that knob. */
        if (m->held_was_on && !m->held_edited) {
            m->pat_edit++;
            if (!(l->step[step].flags & BB_STEP_ACCENT)) l->step[step].flags |= BB_STEP_ACCENT;      /* silent: Will, 25 November */
            else { bb_step_unlock(&m->pattern, m->selected, step); l->step[step] = (bb_step){0}; l->velocity[step] = 0; recount(m); }
        }
        m->held = BB_NONE;
        if (m->page == BB_PAGE_ARP) euclid_read(m);
        return;
    }
    bb_step *s = &l->step[step];
    m->held = (uint8_t)step; m->held_edited = 0; m->held_was_on = (uint8_t)(s->flags & BB_STEP_ON);
    if (!m->held_was_on) {
        m->pat_edit++;
        bb_step_unlock(&m->pattern, m->selected, step);
        *s = (bb_step){.flags = BB_STEP_ON}; l->velocity[step] = 0;
        recount(m);                                 /* a step put in makes no sound (Will, 25 November): the black keys are for hearing it */
    }
}

void bb_inst_note(bb_inst *m, unsigned note, unsigned velocity)
{
    m->touched++;
    if (note < BB_LOW_NOTE || note >= BB_LOW_NOTE + BB_KEYS || !velocity) return;
    /* a kit has eleven sounds (Joe, 24 November): a note for any of the other places plays the nearest of the eleven */
    play(m, SOUND_FOR[note - BB_LOW_NOTE], velocity > 127 ? 127u : velocity, 1);
}

#include "bb_factory.inc"
/* key l of groove g (0-based): its 64 steps of hits and of accents (tools/gen_factory.py: the sparse layout) */
static void factory_lane(unsigned g, unsigned l, uint64_t *on, uint64_t *accent)
{
    const uint8_t *p = FACTORY_DATA + FACTORY_AT[g];
    uint32_t on_mask = (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
    uint32_t acc_mask = (uint32_t)p[4] | (uint32_t)p[5] << 8 | (uint32_t)p[6] << 16 | (uint32_t)p[7] << 24;
    unsigned ons = (unsigned)__builtin_popcount(on_mask);
    *on = *accent = 0;
    if (on_mask >> l & 1u) {
        const uint8_t *b = p + 8u + 8u * (unsigned)__builtin_popcount(on_mask & ((1u << l) - 1u));
        for (unsigned i = 0; i < 8u; i++) *on |= (uint64_t)b[i] << (8u * i);
    }
    if (acc_mask >> l & 1u) {
        const uint8_t *b = p + 8u + 8u * ons + 8u * (unsigned)__builtin_popcount(acc_mask & ((1u << l) - 1u));
        for (unsigned i = 0; i < 8u; i++) *accent |= (uint64_t)b[i] << (8u * i);
    }
}
static unsigned groove_len(unsigned groove) { return groove >= 1u && groove <= BB_FACTORY ? FACTORY_LEN[groove - 1u] : 0u; }
_Static_assert(BB_FACTORY <= 65535, "the groove number is 16 bits (a saved set keeps it in one byte: core/bb_store.c)");
unsigned bb_factory_count(void) { return BB_FACTORY; }
static unsigned shelf_of(unsigned groove)
{
    unsigned sh = 0;
    while (sh + 1u < FACTORY_SHELVES && groove >= FACTORY_SHELF[sh + 1u]) sh++;
    return sh;
}
static unsigned shelf_end(unsigned sh) { return sh + 1u < FACTORY_SHELVES ? FACTORY_SHELF[sh + 1u] - 1u : BB_FACTORY; }
unsigned bb_factory_shelf(unsigned groove) { return shelf_of(groove); }
const char *bb_factory_shelf_name(unsigned shelf) { return shelf < FACTORY_SHELVES ? FACTORY_SHELF_NAME[shelf] : ""; }
const char *bb_factory_name(unsigned groove) { return groove >= 1u && groove <= BB_FACTORY ? FACTORY_NAME[groove - 1u] : ""; }
unsigned bb_factory_hits(unsigned groove)
{
    unsigned n = 0;
    if (groove < 1u || groove > BB_FACTORY) return 0;
    for (unsigned l = 0; l < BB_PADS; l++) { uint64_t on, acc; factory_lane(groove - 1u, l, &on, &acc); for (unsigned s = 0; s < 64u; s++) n += (unsigned)(on >> s & 1u); }
    return n;
}
/* Build 85: the fills (Bardet's breaks and endings; Build 86 plays the breaks). A groove's fills are
 * first..first+count-1; the endings are the whole machine's. fill_steps gives one sound's bar of a fill, with the
 * fill's length and rate: the 27 keys folded onto the eleven sounds as a groove is (SOUND_FOR) */
unsigned bb_factory_fills(unsigned groove, unsigned *first)
{
    unsigned n = groove >= 1u && groove <= BB_FACTORY ? FACTORY_FILL_COUNT[groove - 1u] : 0u;
    if (first) *first = n ? FACTORY_FILL_FIRST[groove - 1u] : 0u;
    return n;
}
unsigned bb_factory_endings(unsigned *first) { if (first) *first = FACTORY_ENDING_FIRST; return FACTORY_ENDINGS; }
unsigned bb_factory_fill_count(void) { return BB_FILLS; }
const char *bb_factory_fill_name(unsigned fill) { return fill >= 1u && fill <= BB_FILLS ? FILL_NAME[fill - 1u] : ""; }
int bb_factory_fill_steps(unsigned fill, unsigned sound, uint64_t *on, uint64_t *accent, unsigned *length, unsigned *rate)
{
    *on = *accent = 0;
    if (fill < 1u || fill > BB_FILLS || sound >= BB_PADS) return 0;
    unsigned e = BB_FACTORY + fill - 1u;
    for (unsigned l = 0; l < BB_PADS; l++) {
        if (SOUND_FOR[l] != sound) continue;
        uint64_t o, a; factory_lane(e, l, &o, &a); *on |= o; *accent |= a;
    }
    if (length) *length = FACTORY_LEN[e];
    if (rate) *rate = FACTORY_RATE[e];
    return 1;
}
static void clear_steps(bb_inst *m)
{
    m->undo.have = 0; /* a factory groove replaces the pattern; undo must not cross that boundary */
    memset(m->pattern.euclid, 0, sizeof m->pattern.euclid);
    for (unsigned l = 0; l < BB_PADS; l++)
        for (unsigned s = 0; s < 64u; s++) { bb_step_unlock(&m->pattern, l, s); m->pattern.lane[l].step[s] = (bb_step){0}; m->pattern.lane[l].velocity[s] = 0; }
}
unsigned bb_inst_groove_count(void) { return BB_FACTORY; }
void bb_inst_groove(bb_inst *m, unsigned groove)
{
    m->pat_edit++;
    m->touched++;
    if (groove < 1u || groove > BB_FACTORY) return;
    clear_steps(m);
    m->gen_from = (uint16_t)groove; m->gen_roll = 0;
    /* the grooves were written for 27 sounds; a step for one that has no key goes to the nearest of the eleven */
    for (unsigned l = 0; l < BB_PADS; l++) {
        m->pattern.lane[l].rate = FACTORY_RATE[groove - 1u];   /* Build 81: sixteenths, or sixteenth-note triplets */
        uint64_t on, acc; factory_lane(groove - 1u, l, &on, &acc);
        for (unsigned s = 0; s < 64u; s++)
            if (on >> s & 1u) m->pattern.lane[SOUND_FOR[l]].step[s].flags |= (uint8_t)(BB_STEP_ON | ((acc >> s & 1u) ? BB_STEP_ACCENT : 0));
    }
    m->groove = (uint16_t)groove; m->bar = 0; m->held = BB_NONE; m->loop = (uint8_t)groove_len(groove);
    recount(m); take_bars(m);
}

/* Build 86: the pattern generator (Joe, 29 November: "I like the generator ... I like the feature"; 30 November, 00:07:
 * SELECT + PRESETS rolls a new groove). The rules of tools/gen/gen_proto.py, on tables learned from the library by
 * tools/gen/gen_tables.py (core/bb_gen.inc): for each style, how likely each sound is to hit on each step and to be
 * accented there. A roll takes one of the style's grooves as its frame (which sounds play, how many hits each),
 * places each sound's hits by the odds (sharpened when tight, flattened when loose, and drawn to the frame's own steps
 * when tight), keeps the downbeat kick where the style always has one and kick and snare apart where the style keeps
 * them apart, and is rolled again if bar one is within 0.25 (Jaccard) of any factory groove in its meter. Every bar
 * but the last is the roll; the last a small change in its second half, or one of the style's breaks. */
#include "bb_gen.inc"
_Static_assert((int)GEN_GROOVES == (int)BB_FACTORY, "core/bb_gen.inc is out of date: make gen-tables");
/* Each style has its meter: 16 steps a bar of sixteenths in four bars (4/4); 24 triplet steps a bar in two bars
 * (swing, shuffle); 12 sixteenths a bar in four bars (3/4). A bar is a mask of up to 24 steps. */
enum { GEN_MOST = 24 };
static uint32_t gen_next(uint32_t *s) { uint32_t x = *s; x ^= x << 13; x ^= x >> 17; x ^= x << 5; return *s = x; }
static unsigned gen_below(uint32_t *s, unsigned n) { return (unsigned)(((uint64_t)gen_next(s) * n) >> 32); }
static int gen_index(unsigned key) { for (unsigned k = 0; k < GEN_SOUNDS; k++) if (GEN_SOUND[k] == key) return (int)k; return -1; }
static unsigned gen_odds(unsigned st, unsigned k, unsigned t) { return GEN_ODDS[GEN_STYLE_AT[st] + k * GEN_STYLE_STEPS[st] + t]; }
static unsigned gen_accent(unsigned st, unsigned k, unsigned t) { return GEN_ACCENT[GEN_STYLE_AT[st] + k * GEN_STYLE_STEPS[st] + t]; }
static uint32_t gen_mask(unsigned steps) { return steps >= 32u ? 0xFFFFFFFFu : (1u << steps) - 1u; }
/* bar `bar` of `steps` steps of factory entry e (0-based: grooves, then fills), folded onto the eleven sounds */
static void gen_bar(unsigned e, unsigned bar, unsigned steps, uint32_t on[GEN_SOUNDS], uint32_t acc[GEN_SOUNDS])
{
    memset(on, 0, GEN_SOUNDS * sizeof on[0]); memset(acc, 0, GEN_SOUNDS * sizeof acc[0]);
    for (unsigned l = 0; l < BB_PADS; l++) {
        int k = gen_index(SOUND_FOR[l]); if (k < 0) continue;
        uint64_t o, a; factory_lane(e, l, &o, &a);
        on[k] |= (uint32_t)(o >> (steps * bar)) & gen_mask(steps); acc[k] |= (uint32_t)(a >> (steps * bar)) & gen_mask(steps);
    }
}
static int gen_near(unsigned st, const uint32_t on[GEN_SOUNDS])     /* within 0.25 of bar one of a factory groove in its meter */
{
    const unsigned steps = GEN_STYLE_STEPS[st], rate = GEN_STYLE_RATE[st], loop = GEN_STYLE_LOOP[st];
    for (unsigned g = 0; g < BB_FACTORY; g++) {
        if (FACTORY_RATE[g] != rate || (FACTORY_LEN[g] != loop && !(loop == 0u && FACTORY_LEN[g] == 64u))) continue;
        uint32_t o[GEN_SOUNDS], a[GEN_SOUNDS]; gen_bar(g, 0, steps, o, a);
        unsigned both = 0, any = 0;
        for (unsigned k = 0; k < GEN_SOUNDS; k++) { both += (unsigned)__builtin_popcount(on[k] & o[k]); any += (unsigned)__builtin_popcount(on[k] | o[k]); }
        if (4u * both > 3u * any) return 1;
    }
    return 0;
}
static unsigned gen_sqrt(unsigned v) { unsigned r = 0; while ((r + 1u) * (r + 1u) <= v) r++; return r; }
static void gen_bar_roll(unsigned st, unsigned loose, uint32_t *rs, uint32_t on[GEN_SOUNDS], uint32_t acc[GEN_SOUNDS])
{
    const unsigned steps = GEN_STYLE_STEPS[st];
    unsigned frames = 0, pick;
    for (unsigned g = 0; g < BB_FACTORY; g++) frames += GEN_STYLE_OF[g] == st;
    pick = gen_below(rs, frames);
    unsigned g = 0;
    for (;; g++) if (GEN_STYLE_OF[g] == st && !pick--) break;
    uint32_t fo[GEN_SOUNDS], fa[GEN_SOUNDS]; gen_bar(g, 0, steps, fo, fa);
    const int kick = gen_index(SOUND_FOR[36 - BB_LOW_NOTE]), snare = gen_index(SOUND_FOR[38 - BB_LOW_NOTE]);
    for (unsigned k = 0; k < GEN_SOUNDS; k++) {
        on[k] = acc[k] = 0;
        int n = __builtin_popcount(fo[k]);
        if (!n) continue;
        if (gen_below(rs, 100) < loose * 6u / 10u) { static const int8_t by[4] = {-2, -1, 1, 2}; n += by[gen_below(rs, 4)]; n = n < 1 ? 1 : n > (int)steps ? (int)steps : n; }
        unsigned w[GEN_MOST];
        for (unsigned t = 0; t < steps; t++) {
            unsigned b = gen_odds(st, k, t) + 5u, tight = b * b / 255u, loosest = gen_sqrt(b * 255u);
            w[t] = loose <= 50u ? tight + (b - tight) * loose / 50u : b + (loosest - b) * (loose - 50u) / 50u;
            if (fo[k] >> t & 1u) w[t] += 382u * (100u - loose) / 100u;      /* tight: drawn to the frame's own steps */
        }
        if ((int)k == kick && gen_odds(st, k, 0) > 178u) on[k] |= 1u;    /* the downbeat kick, where the style always has one */
        while (__builtin_popcount(on[k]) < n) {
            unsigned sum = 0; for (unsigned t = 0; t < steps; t++) if (!(on[k] >> t & 1u)) sum += w[t];
            unsigned r = gen_below(rs, sum), t = 0;
            for (;; t++) { if (on[k] >> t & 1u) continue; if (r < w[t]) break; r -= w[t]; }
            on[k] |= 1u << t;
        }
        for (unsigned t = 0; t < steps; t++) if ((on[k] >> t & 1u) && gen_below(rs, 255) < gen_accent(st, k, t)) acc[k] |= 1u << t;
    }
    if (GEN_APART[st] && kick >= 0 && snare >= 0)
        for (unsigned t = 1; t < steps; t++) {
            if (!((on[kick] & on[snare]) >> t & 1u)) continue;
            unsigned a = acc[snare] >> t & 1u, best = 99, at = 0;
            on[snare] &= ~(1u << t); acc[snare] &= ~(1u << t);
            for (unsigned u = 0; u < steps; u++) {
                if ((on[kick] | on[snare]) >> u & 1u) continue;
                unsigned d = u > t ? u - t : t - u;
                if (d < best || (d == best && gen_odds(st, (unsigned)snare, u) > gen_odds(st, (unsigned)snare, at))) { best = d; at = u; }
            }
            if (best < 99) { on[snare] |= 1u << at; acc[snare] |= a << at; }
        }
}
int bb_gen_roll(unsigned from, unsigned loose, unsigned roll, uint64_t on[BB_PADS], uint64_t accent[BB_PADS])
{
    if (from < 1u || from > BB_FACTORY || GEN_STYLE_OF[from - 1u] == GEN_NONE) return 0;
    const unsigned st = GEN_STYLE_OF[from - 1u], steps = GEN_STYLE_STEPS[st], bars = (GEN_STYLE_LOOP[st] ? GEN_STYLE_LOOP[st] : 64u) / steps;
    if (loose > 100u) loose = 100u;
    uint32_t rs = (from * 2654435761u) ^ (roll * 2246822519u) ^ (loose * 3266489917u) ^ 0x9E3779B9u;
    if (!rs) rs = 1;
    for (unsigned i = 0; i < 8u; i++) gen_next(&rs);
    uint32_t o[GEN_SOUNDS], a[GEN_SOUNDS], fo[GEN_SOUNDS], fa[GEN_SOUNDS];
    for (unsigned tries = 0; tries < 32u; tries++) { gen_bar_roll(st, loose, &rs, o, a); if (!gen_near(st, o)) break; }
    /* the last bar: one of the style's breaks (a bar long, at its rate), or the bar with a little change in its second half */
    uint16_t fills[BB_FILLS]; unsigned nf = 0;
    for (unsigned g = 1; g <= BB_FACTORY; g++) {
        if (GEN_STYLE_OF[g - 1u] != st) continue;
        unsigned first, n = bb_factory_fills(g, &first);
        for (unsigned f = first; f < first + n; f++) {
            unsigned e = BB_FACTORY + f - 1u, seen = 0;
            if (FACTORY_RATE[e] != GEN_STYLE_RATE[st] || FACTORY_LEN[e] != steps) continue;
            for (unsigned i = 0; i < nf; i++) seen |= fills[i] == f;
            if (!seen && nf < BB_FILLS) fills[nf++] = (uint16_t)f;
        }
    }
    if (nf && gen_below(&rs, 2)) gen_bar(BB_FACTORY + fills[gen_below(&rs, nf)] - 1u, 0, steps, fo, fa);
    else {
        memcpy(fo, o, sizeof fo); memcpy(fa, a, sizeof fa);
        for (unsigned c = 0, changes = 1u + 3u * loose / 100u; c < changes; c++) {
            unsigned k = gen_below(&rs, GEN_SOUNDS), t = steps / 2u + gen_below(&rs, steps - steps / 2u);
            if (!fo[k]) continue;
            if ((fo[k] >> t & 1u) && __builtin_popcount(fo[k]) > 1) { fo[k] &= ~(1u << t); fa[k] &= ~(1u << t); }
            else fo[k] |= 1u << t;
        }
    }
    for (unsigned l = 0; l < BB_PADS; l++) on[l] = accent[l] = 0;
    for (unsigned k = 0; k < GEN_SOUNDS; k++) {
        unsigned l = GEN_SOUND[k];
        for (unsigned b = 0; b + 1u < bars; b++) { on[l] |= (uint64_t)o[k] << (steps * b); accent[l] |= (uint64_t)a[k] << (steps * b); }
        on[l] |= (uint64_t)fo[k] << (steps * (bars - 1u)); accent[l] |= (uint64_t)fa[k] << (steps * (bars - 1u));
    }
    return 1;
}
int bb_inst_rolls(const bb_inst *m) { return (m->page == BB_PAGE_SEQ || m->page == BB_PAGE_ARP) && m->sel; }
const char *bb_gen_style(unsigned groove)
{
    return groove >= 1u && groove <= BB_FACTORY && GEN_STYLE_OF[groove - 1u] != GEN_NONE ? GEN_STYLE_NAME[GEN_STYLE_OF[groove - 1u]] : "";
}
/* Build 88: a groove with no breaks of its own borrows its style's (the generator's styles, so in its own meter):
 * CR-78's ROCK1 2 plays Bardet's rock breaks. Only a named style lends: not a whole shelf (CORE, LAB, TR-77 ...).
 * Song grooves keep no fills (Joe, 29 November: song grooves use their
 * main groove, no fills). The lists are made once at start-up, so the bar line (inside the audio interrupt) only
 * reads them. */
enum { STYLE_FILLS_MAX = 512 };
static uint8_t style_fill[STYLE_FILLS_MAX];                 /* fill numbers (1..BB_FILLS <= 255), style by style */
static uint16_t style_fill_at[GEN_STYLES + 1];
static uint8_t style_fills_made;
_Static_assert(BB_FILLS <= 255, "style_fill holds a fill number in a byte");
static void style_fills_build(void)
{
    if (style_fills_made) return;
    unsigned k = 0;
    for (unsigned st = 0; st < GEN_STYLES; st++) {
        style_fill_at[st] = (uint16_t)k;
        for (unsigned g = 1; g <= BB_FACTORY; g++) {
            if (GEN_STYLE_OF[g - 1u] != st) continue;
            unsigned first, n = bb_factory_fills(g, &first);
            for (unsigned f = first; f < first + n; f++) {
                unsigned e = BB_FACTORY + f - 1u, seen = 0;
                if (FACTORY_RATE[e] != GEN_STYLE_RATE[st] || FACTORY_LEN[e] != GEN_STYLE_STEPS[st]) continue;   /* a bar, at the style's rate */
                for (unsigned i = style_fill_at[st]; i < k; i++) seen |= style_fill[i] == f;
                if (!seen && k < STYLE_FILLS_MAX) style_fill[k++] = (uint8_t)f;
            }
        }
    }
    style_fill_at[GEN_STYLES] = (uint16_t)k;
    style_fills_made = 1;
}
static int song_groove(unsigned groove)        /* on the SONGS shelf (no strcmp on the board: its runtime has none) */
{
    const char *n = bb_factory_shelf_name(shelf_of(groove));
    return n[0] == 'S' && n[1] == 'O' && n[2] == 'N' && n[3] == 'G' && n[4] == 'S' && n[5] == 0;
}
/* a style that is a whole shelf (CORE, LAB, or what a small machine shelf falls back to) is no musical style: a CORE
 * groove does not take BACKBEAT's ska break */
static int shelf_style(unsigned groove)
{
    const char *a = GEN_STYLE_NAME[GEN_STYLE_OF[groove - 1u]], *b = bb_factory_shelf_name(shelf_of(groove));
    while (*a && *a == *b) { a++; b++; }
    return *b == 0 && (*a == 0 || *a == ' ');      /* "TR-77", "BARDET 2", or the shelf with its meter (" T", " 3/4") */
}
unsigned bb_groove_fill_count(unsigned groove)
{
    unsigned first, n = bb_factory_fills(groove, &first);
    if (n || groove < 1u || groove > BB_FACTORY || GEN_STYLE_OF[groove - 1u] == GEN_NONE || song_groove(groove) || shelf_style(groove)) return n;
    style_fills_build();
    unsigned st = GEN_STYLE_OF[groove - 1u];
    return (unsigned)(style_fill_at[st + 1u] - style_fill_at[st]);
}
unsigned bb_groove_fill(unsigned groove, unsigned k)
{
    unsigned first, n = bb_factory_fills(groove, &first), all = bb_groove_fill_count(groove);
    if (!all) return 0;
    if (n) return first + k % n;
    unsigned st = GEN_STYLE_OF[groove - 1u];
    return style_fill[style_fill_at[st] + k % all];
}
/* SELECT + PRESETS on SEQ and ARP. The board rolls between plan and take with the interrupts on (a roll reads the
 * whole library); bb_inst_roll does all three. */
int bb_inst_roll_plan(const bb_inst *m, int clicks, unsigned *from, unsigned *roll)
{
    int r = (int)m->gen_roll + clicks;
    *from = m->gen_from ? m->gen_from : m->groove;
    *roll = (unsigned)(r < 0 ? 0 : r > 65535 ? 65535 : r);
    return clicks && *from && (*roll == 0u || bb_gen_style(*from)[0]);
}
void bb_inst_roll_take(bb_inst *m, unsigned from, unsigned roll, const uint64_t on[BB_PADS], const uint64_t acc[BB_PADS])
{
    m->pat_edit++;
    if (!roll) bb_inst_groove(m, from);                             /* back past the first roll: the groove itself */
    else {
        clear_steps(m);
        const unsigned st = GEN_STYLE_OF[from - 1u];
        for (unsigned l = 0; l < BB_PADS; l++) {
            m->pattern.lane[l].rate = GEN_STYLE_RATE[st];     /* sixteenths, or sixteenth-note triplets */
            for (unsigned s = 0; s < 64u; s++)
                if (on[l] >> s & 1u) m->pattern.lane[l].step[s].flags |= (uint8_t)(BB_STEP_ON | ((acc[l] >> s & 1u) ? BB_STEP_ACCENT : 0));
        }
        m->groove = (uint16_t)from; m->gen_from = (uint16_t)from; m->gen_roll = (uint16_t)roll;   /* still the groove's style, its shelf and its breaks */
        m->bar = 0; m->held = BB_NONE; m->loop = GEN_STYLE_LOOP[st];   /* the style's own loop, as bb_inst_groove gives a groove */
        recount(m); take_bars(m);
    }
    if (m->page == BB_PAGE_ARP) euclid_read(m);
}
void bb_inst_roll(bb_inst *m, int clicks)
{
    m->touched++;
    unsigned from, roll; uint64_t on[BB_PADS], acc[BB_PADS];
    if (bb_inst_roll_plan(m, clicks, &from, &roll) && (!roll || bb_gen_roll(from, BB_GEN_LOOSE, roll, on, acc))) bb_inst_roll_take(m, from, roll, on, acc);
}

/* Will, 25 November, 19:22: "the algorithm knob is confusing. it should just be selecting between kick, snare, hat,
 * etc etc. then you can choose a preset within that".
 * ALGO, on every page: what kind of drum the chosen sound is: kick, snare, tom, rim, clap, bell, cymbal, open hat,
 * hat, block, round and round. It takes the engine of that kind nearest the one it had, which is the same machine's
 * where that machine has one.
 * PRESETS (Build 55): the chosen sound's preset within that kind, the same drum from the next machine that has
 * one, on every page but SEQ and ARP, where it is a factory groove (the pattern). SELECT + PRESETS: a kit. */
/* an engine the lists no longer offer (Build 75: alternatives Joe heard and turned down): BB_ENGINE_RETIRED as its
 * kind. It keeps its number and still plays where a saved set or kit holds it; ALGO and PRESETS step past it. */
static int listed(int e) { return !engine_kind || engine_kind((unsigned)e) != BB_ENGINE_RETIRED; }
static void engine_step(bb_inst *m, int clicks)
{
    if (!m->engines) return;
    int e = (int)m->pad[m->selected].engine, n = (int)m->engines, step = clicks < 0 ? -1 : 1;
    if (e >= n) e = 0;
    unsigned kind = engine_kind ? engine_kind((unsigned)e) : 0;
    int any = kind == BB_ENGINE_RETIRED;                  /* from a retired one: the next listed engine of any kind */
    for (int left = clicks < 0 ? -clicks : clicks; left > 0; left--) {
        int tried = 0;
        do { e = (e + step + n) % n; } while (engine_kind && (!listed(e) || (!any && engine_kind((unsigned)e) != kind)) && ++tried < n);
    }
    if (m->pad[m->selected].engine != (uint16_t)e) bb_pad_more_reset(&m->pad[m->selected]);
    m->pad[m->selected].engine = (uint16_t)e;
}
#if BB1
#include "bb_bassgen.h"
/* The bass line rolled from the panel. Roll 0 is the line as it was: kept, with each step's own values, when the
 * first roll is asked for, and put back when the roll comes back to 0. */
/* Build 10: a rolled line the player has since changed by hand is the player's line. It is no longer a roll: the
 * next turn of PRESETS keeps it as the line to come back to, and rolls on from there. */
static uint32_t bass_sum(const bb_inst *m)
{
    const bb_lane *l = &m->pattern.lane[BB_LANES - 1]; uint32_t c = 2166136261u;
#define SUM(x) do { c = (c ^ (uint32_t)(x)) * 16777619u; } while (0)
    for (unsigned s = 0; s < BB_STEPS; s++) {
        SUM(l->step[s].flags); SUM(l->velocity[s]);
        if (l->step[s].lock) for (unsigned k = 0; k < BB_LOCK_PARAMS; k++) SUM(m->pattern.lock[l->step[s].lock - 1u][k]); else SUM(0x100u);
    }
#undef SUM
    return c;
}
unsigned bb_inst_bass_rolled(const bb_inst *m) { return m->bass_roll && bass_sum(m) == m->bass_sum ? m->bass_roll : 0u; }
static void bass_write(bb_inst *m)
{
    enum { LANE = BB_LANES - 1 };
    bb_lane *l = &m->pattern.lane[LANE];
    if (!m->bass_roll) {
        for (unsigned s = 0; s < BB_STEPS; s++) bb_step_unlock(&m->pattern, LANE, s);
        uint8_t rate = l->rate;
        *l = m->bass_kept; l->rate = rate;
        for (unsigned s = 0; s < BB_STEPS; s++) {
            l->step[s].lock = 0;
            for (unsigned k = 0; k < BB_LOCK_PARAMS; k++)
                if (m->bass_kept_lock[s][k] != BB_LOCK_KEEP) {
                    bb_step_lock(&m->pattern, LANE, s, BB_LOCK_TUNE, 64);                      /* a place for it */
                    if (l->step[s].lock) memcpy(m->pattern.lock[l->step[s].lock - 1u], m->bass_kept_lock[s], BB_LOCK_PARAMS);
                    break;
                }
        }
    } else {
        uint8_t rate = l->rate;
        bb_bass_gen(&m->pattern, LANE, m->bass_roll, m->bass_shape, m->bass_scale, m->pad[LANE].param[BB_PARAM_PITCH], m->bass_busy ? m->bass_busy : 50u, &m->pattern.lane[SOUND[0]]);
        l->rate = rate;
    }
    bb_inst_steps_edited(m);
    m->bass_sum = bass_sum(m);
}
static void bass_roll(bb_inst *m, int clicks)
{
    enum { LANE = BB_LANES - 1 };
    if (!bb_inst_bass_rolled(m)) m->bass_roll = 0;
    int to = (int)m->bass_roll + clicks; to = to < 0 ? 0 : to > 255 ? 255 : to;
    if (to == m->bass_roll) return;
    if (!m->bass_roll) {                         /* leaving the line that is there: keep it */
        const bb_lane *l = &m->pattern.lane[LANE];
        m->bass_kept = *l;
        for (unsigned s = 0; s < BB_STEPS; s++) {
            if (l->step[s].lock) memcpy(m->bass_kept_lock[s], m->pattern.lock[l->step[s].lock - 1u], BB_LOCK_PARAMS);
            else memset(m->bass_kept_lock[s], BB_LOCK_KEEP, BB_LOCK_PARAMS);
        }
    }
    m->bass_roll = (uint8_t)to;
    bass_write(m);
}
void bb_inst_bass_line(bb_inst *m, unsigned roll, unsigned shape, unsigned scale, unsigned busy)
{
    m->bass_shape = (uint8_t)(shape % BB_BASS_SHAPES); m->bass_scale = (uint8_t)scale; m->bass_busy = (uint8_t)(busy > 127u ? 127u : busy);
    if (!roll) return;
    if (bb_inst_bass_rolled(m)) { m->bass_roll = 0; bass_write(m); }      /* back to the line that was there, so that is what is kept */
    bass_roll(m, (int)(roll > 255u ? 255u : roll));
}
void bb_inst_bass_unroll(bb_inst *m) { if (bb_inst_bass_rolled(m)) { m->bass_roll = 0; bass_write(m); } }
static void bass_shape(bb_inst *m, int clicks)
{
    int sh = ((int)m->bass_shape + clicks) % BB_BASS_SHAPES; if (sh < 0) sh += BB_BASS_SHAPES;
    m->bass_shape = (uint8_t)sh;
    if (bb_inst_bass_rolled(m)) bass_write(m);   /* the roll that is playing, in its new shape (a line changed by hand is left alone) */
}
#endif
#if BB1
static void second_kit(bb_inst *m, int clicks)
{
    unsigned total = bb_inst_kit_count(), synth = bb_kit_count();
    if (!clicks || total <= synth) return;
    int kits = (int)(total - synth);
    int k = m->second.kit < kits ? m->second.kit : (clicks > 0 ? -1 : 0);
    m->second.kit = (uint8_t)((k + clicks % kits + kits) % kits);
    m->touched++;
}
#endif
void bb_inst_preset(bb_inst *m, int clicks)
{
#if BB1
    if (m->b_focus) { second_kit(m, clicks); return; }
#endif
    m->touched++;
    if (!clicks) return;
    if (bb_inst_rolls(m)) { bb_inst_roll(m, clicks); return; }      /* Build 86: SELECT + PRESETS rolls a new groove in its style */
    if (m->page == BB_PAGE_SEQ || m->page == BB_PAGE_ARP) {          /* within the groove's shelf, round and round */
        unsigned sh = shelf_of(m->groove), first = FACTORY_SHELF[sh] - 1u, n = shelf_end(sh) - first;
        int g = (m->groove ? (int)(m->groove - 1u - first) : (clicks > 0 ? -1 : 0)) + clicks; g %= (int)n; if (g < 0) g += (int)n;
        bb_inst_groove(m, first + (unsigned)g + 1u);
        if (m->page == BB_PAGE_ARP) euclid_read(m);
        return;
    }
    /* Will, 25 November, 21:19: "presets should be per engine. so you can change the algorithm and then the preset
     * within it on a per sound basis. no groups". On every page but SEQ and ARP, PRESETS is the chosen sound's preset
     * within the kind ALGO chose. A kit is a group of sounds and is no longer what PRESETS calls up; so that the
     * kits are not lost from the panel while that is settled, SELECT held + PRESETS still steps them. */
#if BB1
    if (!m->sel && m->selected == BB_LANES - 1) { bass_roll(m, clicks); return; }   /* the bass: PRESETS rolls a line */
#endif
    if (!m->sel) { engine_step(m, clicks); return; }
    if (!kit_count || !kit_apply) return;
    int k = ((m->kit < kit_count ? (int)m->kit : 0) + clicks) % (int)kit_count; if (k < 0) k += (int)kit_count;
    kit_apply(m, (unsigned)k);
}
/* Joe, 29 November: "I approve that sequence algo shelf concept". On SEQ and ARP, ALGO steps the shelves of grooves
 * (CORE, SONGS, EXPERIMENTS, then each machine's factory rhythms: data/factory-shelves.txt) and calls up the first
 * groove of the shelf; PRESETS steps the grooves within it. On every other page ALGO is the sound's kind of drum. */
void bb_inst_algo(bb_inst *m, int clicks)
{
#if BB1
    if (m->b_focus) { second_kit(m, clicks); return; }
#endif
    m->touched++;
    if (!clicks) return;
    if (m->page == BB_PAGE_SEQ || m->page == BB_PAGE_ARP) {
        int sh = ((int)shelf_of(m->groove) + clicks) % (int)FACTORY_SHELVES; if (sh < 0) sh += (int)FACTORY_SHELVES;
        if (!m->groove && clicks > 0) sh = (clicks - 1) % (int)FACTORY_SHELVES;   /* none yet: the first click is CORE */
        bb_inst_groove(m, FACTORY_SHELF[sh]); m->shelf_turns++;
        if (m->page == BB_PAGE_ARP) euclid_read(m);
        return;
    }
#if BB1
    if (m->selected == BB_LANES - 1) { bass_shape(m, clicks); return; }          /* the bass: ALGO is the line's shape */
#endif
    if (!m->engines || !engine_kind) return;
    int n = (int)m->engines, e = (int)m->pad[m->selected].engine, kinds = 0;
    if (e >= n) e = 0;
    for (int i = 0; i < n; i++) if (listed(i) && (int)engine_kind((unsigned)i) >= kinds) kinds = (int)engine_kind((unsigned)i) + 1;
    int from = listed(e) ? (int)engine_kind((unsigned)e) : 0;
    int kind = (from + clicks) % kinds; if (kind < 0) kind += kinds;
    for (int d = 1; d < n; d++) {                        /* the nearest engine of that kind, later first */
        int up = e + d, down = e - d;
        if (up < n && (int)engine_kind((unsigned)up) == kind) { e = up; break; }
        if (down >= 0 && (int)engine_kind((unsigned)down) == kind) { e = down; break; }
    }
    if (m->pad[m->selected].engine != (uint16_t)e) bb_pad_more_reset(&m->pad[m->selected]);
    m->pad[m->selected].engine = (uint16_t)e; m->algo_turns++;
}

/* Build 127: scenes. Keep: what is set now, as A (0) or B (1); BLEND then stands at that end. Blend: everything
 * continuous, between the two; nothing till both are kept. */
static bb_scene scenes[2];
void bb_inst_scene_keep(bb_inst *m, unsigned which)
{
    bb_scene *s = &scenes[which & 1u];
    m->scene_have |= (uint8_t)(1u << (which & 1u)); s->drive = m->drive; s->punch = m->punch; s->lfo_rate = m->lfo_rate;
    memcpy(s->env, m->env, 4); memcpy(s->fx_set, m->fx_set, 4); memcpy(s->fx_more, m->fx_more, 8);
    for (unsigned i = 0; i < BB_PADS; i++) {
        const bb_pad *p = &m->pad[i];
        s->pad[i].engine = p->engine; s->pad[i].volume = p->volume; s->pad[i].lfo_amount = p->lfo_amount; s->pad[i].follow = p->follow_amount;
        memcpy(s->pad[i].param, p->param, 4); memcpy(s->pad[i].more, p->more, 4); memcpy(s->pad[i].fx, m->fx[i], 4);
    }
    m->scene_at = (uint8_t)(which & 1u ? 100 : 0);
}
static uint8_t scene_mix(int a, int b, int at) { int d = (b - a) * at; return (uint8_t)(a + (d >= 0 ? d + 50 : d - 50) / 100); }
void bb_inst_blend(bb_inst *m, unsigned at)
{
    const bb_scene *a = &scenes[0], *b = &scenes[1];
    if (at > 100) at = 100;
    m->scene_at = (uint8_t)at;
    if (m->scene_have != 3) return;
    int t = (int)at;
    m->drive = scene_mix(a->drive, b->drive, t); m->punch = scene_mix(a->punch, b->punch, t); m->lfo_rate = scene_mix(a->lfo_rate, b->lfo_rate, t);
    for (unsigned k = 0; k < 4; k++) { m->env[k] = scene_mix(a->env[k], b->env[k], t); m->fx_set[k] = scene_mix(a->fx_set[k], b->fx_set[k], t); }
    for (unsigned k = 0; k < 8; k++) m->fx_more[k] = scene_mix(a->fx_more[k], b->fx_more[k], t);
    for (unsigned i = 0; i < BB_PADS; i++) {
        bb_pad *p = &m->pad[i];
        p->volume = scene_mix(a->pad[i].volume, b->pad[i].volume, t); p->lfo_amount = scene_mix(a->pad[i].lfo_amount, b->pad[i].lfo_amount, t);
        p->follow_amount = (int8_t)((int)scene_mix(a->pad[i].follow + 64, b->pad[i].follow + 64, t) - 64);
        for (unsigned k = 0; k < 4; k++) m->fx[i][k] = scene_mix(a->pad[i].fx[k], b->pad[i].fx[k], t);
        if (a->pad[i].engine != p->engine || b->pad[i].engine != p->engine) continue;      /* another drum now: its knobs are its own */
        for (unsigned k = 0; k < 4; k++) { p->param[k] = scene_mix(a->pad[i].param[k], b->pad[i].param[k], t); p->more[k] = scene_mix(a->pad[i].more[k], b->pad[i].more[k], t); }
    }
}

void bb_inst_button(bb_inst *m, unsigned button, int down)
{
    m->touched++;
#if BB1
    if (button == BB_BTN_HOME) m->home_down = (uint8_t)(down != 0);
    if (down && m->b_focus && button != BB_BTN_HOME && button != BB_BTN_PLAY &&
        button != BB_BTN_BAR_UP && button != BB_BTN_BAR_DOWN && button != BB_BTN_SEL) m->b_focus = 0;
    if (m->b_focus && m->sel && button == BB_BTN_BAR_DOWN) return;
#endif
    if (button == BB_BTN_SEL) { m->sel = (uint8_t)(down != 0); return; }
    if (button == BB_BTN_GLO) {
        /* Build 127: GLO again is BLEND's page, and back. GLO held is the tempo, so it moves as GLO is let go, and
         * only if no knob was turned while it was down. */
        if (down) { m->glo_again = (uint8_t)(m->page == BB_PAGE_GLO); m->glo_turned = 0; }
        else if (m->glo_held && m->glo_again && !m->glo_turned && m->page == BB_PAGE_GLO) m->glo_layer ^= 1u;
    }
    if (button == BB_BTN_GLO) m->glo_held = (uint8_t)(down != 0);     /* held: any of the four knobs is the tempo (bb_inst_knob) */
    if (button == BB_BTN_REC) {
        if (down && m->page == BB_PAGE_HOME) { m->rec_held = 1; m->rec_used = 0; m->auto_mask = 0; return; }   /* held: automation; what a tap does waits for the let-go */
        if (!down) {
            if (!m->rec_held) return;
            m->rec_held = 0; m->auto_mask = 0;
            if (m->rec_used) return;                    /* it was held to automate: not also the record switch */
            down = 1;                                   /* only tapped: the record switch, as ever */
        }
    }
    if (button == BB_BTN_SEQ) { m->seq_held = (uint8_t)(down != 0); m->seq_frames = 0; m->clear_on = 0; m->cleared = 0; m->clear_knob = 0; m->clear_n = 0; if (!down) return; }      /* held: the first three knobs clear (bb_inst_knob) */
    /* PLAY starts and stops as it goes down, always (Will, 25 November: "stop doesn't always seem to stop"). The FILL
     * of Builds 43 to 48 is gone (Will, 25 November: "remove fill for now we will replace it with a dedicated ratchet
     * function"). */
    /* Build 86: SELECT + PLAY while it plays is the fill again (Joe, 30 November, until Will's dedicated ratchet
     * function): the groove's next break at the next bar line. Held a second, it also turns auto fill (the last bar
     * of every four) on or off. It stops nothing; PLAY alone starts and stops as before. */
    if (button == BB_BTN_PLAY && down && m->sel && m->running) { m->fill_cue = 1; m->play_held = 1; m->play_frames = 0; return; }
    if (button == BB_BTN_PLAY && !down) { m->play_held = 0; return; }
    if (!down) return;
    if (m->sel && button == BB_BTN_BAR_DOWN) { undo_swap(m); return; }      /* SELECT + OCT-: one step back, and forward again */
    switch (button) {
    case BB_BTN_PLAY:
        m->running = (uint8_t)!m->running; m->ext = 0;
        m->pinned = 0;                               /* each start follows the bar heard again; stopped, the bar shown stays where it was */
        if (m->running) { m->tick = 0; m->pat_base = 0; m->phase = 0; m->due = 1; m->midi |= BB_MIDI_START; if (m->held == BB_NONE && m->page != BB_PAGE_ARP) m->bar = 0; }
        else { m->midi |= BB_MIDI_STOP; m->fill_now = 0; take_bars(m); }
        if (m->running) { m->fill_now = 0; m->fill_cue = 0; m->bars_heard = 0; m->heard_now = m->heard_last = 0; m->heard_bar = 0; }
        break;
    case BB_BTN_REC:
        /* REC on shows SEQ, the page of the chosen sound's sixteen steps, filling as it is played. REC off goes
         * back to where it was pressed. Another page's button leaves it recording, with the top line red. */
        m->recording ^= 1u; m->held = BB_NONE;
        if (m->recording) { m->back = m->page; m->page = BB_PAGE_SEQ; }
        else if (m->page == BB_PAGE_SEQ) { m->page = m->back < BB_PAGES ? m->back : BB_PAGE_HOME; if (m->page == BB_PAGE_ARP) euclid_read(m); }
        break;
    case BB_BTN_HOME: m->page = BB_PAGE_HOME; m->held = BB_NONE; break;
    case BB_BTN_SEQ: m->page = BB_PAGE_SEQ; m->back = BB_PAGE_SEQ; m->held = BB_NONE; break;   /* chosen by hand: REC off leaves it here */
    case BB_BTN_ARP:
        if (m->page == BB_PAGE_ARP && !m->sel) { euclid_keep(m); break; }
        m->page = BB_PAGE_ARP; m->held = BB_NONE; euclid_read(m); break;
    case BB_BTN_ENV: m->page = BB_PAGE_ENV; m->held = BB_NONE; break;
    case BB_BTN_LFO: if (m->page == BB_PAGE_LFO) m->lfo_layer ^= 1u; m->page = BB_PAGE_LFO; m->held = BB_NONE; break;   /* Build 127: again: FOLLOW, and back; from elsewhere: the one last shown */
    case BB_BTN_EDIT: m->page = BB_PAGE_EDIT; m->held = BB_NONE; break;
    case BB_BTN_GLO: m->page = BB_PAGE_GLO; m->held = BB_NONE; break;
    case BB_BTN_FX: if (m->page == BB_PAGE_FX) m->fx_layer = (uint8_t)((m->fx_layer + 1u) % (BB_FX + 1u)); m->page = BB_PAGE_FX; m->held = BB_NONE; break;   /* again: the next effect; from elsewhere: the one last shown */
    case BB_BTN_BAR_DOWN: m->pinned = m->running; if (m->bar) { m->bar--; m->held = BB_NONE; if (m->page == BB_PAGE_ARP) euclid_read(m); } break;
    case BB_BTN_BAR_UP: m->pinned = m->running; if (m->bar + 1u < BB_BARS) { m->bar++; m->held = BB_NONE; if (m->page == BB_PAGE_ARP) euclid_read(m); } break;
    }
}

/* where each page's four knobs point: a byte and its range */
static uint8_t *knob_slot(bb_inst *m, unsigned knob, unsigned *max)
{
    bb_pad *p = &m->pad[m->selected];
    *max = 127;
    switch (m->page) {
    case BB_PAGE_HOME: return &p->param[knob];
    case BB_PAGE_SEQ: if (knob == 2) { *max = 1; return &m->swing_grid; } return knob == 0 ? &m->swing : knob == 1 ? &m->quantize : 0;   /* Will's sequencer page: swing; (Build 100) QUANTIZE */
    case BB_PAGE_ARP:
        if (knob == 0) { *max = m->e_steps; return &m->e_hits; }
        if (knob == 1) { *max = 16; return &m->e_steps; }
        if (knob == 2) { *max = m->e_steps ? m->e_steps - 1u : 0u; return &m->e_rotate; }
        return 0;
    case BB_PAGE_ENV: return &m->env[knob];
    case BB_PAGE_LFO:
        if (m->lfo_layer) {                                  /* Build 127: FOLLOW: how much (its own way, below) and where */
            if (knob != 1) return 0;
            *max = BB_LFO_TARGETS - 1 + bb_inst_mores(p->engine); return &p->follow_to;
        }
        if (knob == 0) return &m->lfo_rate;
        if (knob == 1) { *max = BB_SHAPES - 1; return &m->lfo_shape; }
        if (knob == 2) return &p->lfo_amount;
        *max = BB_LFO_TARGETS - 1 + bb_inst_mores(p->engine); return &p->lfo_to;   /* Build 120: on through the MORE this sound has */
    case BB_PAGE_EDIT:
        if (knob == 0) { *max = m->engines - 1u; return 0; } /* engine is a 16-bit slot */
        if (knob == 1) return &p->volume;
        return 0;
    case BB_PAGE_GLO:
        if (m->glo_layer) return 0;                          /* Build 127: BLEND, A, B: their own way (scene_knob) */
        if (knob == 0) return &m->volume;
        if (knob == 1) { *max = BB_PADS; return &m->polyphony; }
        if (knob == 2) return &m->drive;
        if (knob == 3) return &m->punch;
        return 0;
    case BB_PAGE_FX: {
        if (m->fx_layer == BB_FX) return knob == 1 ? &m->pump_it[m->selected] : &m->pump[knob ? knob - 1u : 0u];   /* DRAFT: PUMP, IT, REAL, GOOD */
        unsigned fx = m->fx_layer < BB_FX ? m->fx_layer : 0;
        static const uint8_t first[BB_FX] = {BB_FXSET_TIME, BB_FXSET_SIZE, 0xFF, BB_FXSET_RATE};       /* knob 1: fx_set, or fx_more */
        static const uint8_t more[BB_FX][3] = {{0xFF, BB_FXM_DELAY_AGE, 0xFE}, {0xFF, BB_FXM_SPRING_DEPTH, BB_FXM_SPRING_SPACE},
                                               {BB_FXM_DIST_CLIP, BB_FXM_DIST_SAT, BB_FXM_DIST_AGE}, {0xFF, BB_FXM_PHASE_DEPTH, BB_FXM_PHASE_FBK}};
        if (knob == 3) return &m->fx[m->selected][fx];                                                /* MIX: one amount for every sound; bb_inst_knob copies it to all */
        if (more[fx][knob] == 0xFF) return &m->fx_set[first[fx]];
        if (more[fx][knob] == 0xFE) return &m->fx_set[BB_FXSET_REPEAT];                               /* the delay's Fdbk.: how much of each repeat goes round again */
        return &m->fx_more[more[fx][knob]];
    }
    }
    return 0;
}

/* The knobs are encoders, and a setting reads 0 to 100. It is kept as 0 to 127, as the kits and the sound engines
 * have it; one click is one on the screen, and every number from 0 to 100 has a value of its own. */
unsigned bb_shown(unsigned kept) { return (kept * 100u + 63u) / 127u; }
unsigned bb_kept(unsigned shown) { return (shown * 127u + 50u) / 100u; }
/* A knob turned fast goes further for each click (Joe, 25 November: "improve knob velocity. one turn now currently
 * takes multiple rotations"). The board says how fast, 1 to 6, before each turn; it applies to the 0..100 values and
 * the tempo, never to a knob that steps through a few choices or to the clear. */
static uint8_t knob_speed = 1;
void bb_inst_knob_speed(unsigned times) { knob_speed = (uint8_t)(times < 1 ? 1 : times > 6 ? 6 : times); }
static unsigned turned(unsigned kept, int clicks) { return bb_kept((unsigned)clamp((int)bb_shown(kept) + clicks * (int)knob_speed, 0, 100)); }

static int seq_step_knob(const bb_inst *m, unsigned knob);
static int follow_knob(const bb_inst *m, unsigned knob);
enum { ODDS_CYCLES = 9 };
static const uint8_t CYCLE_A[ODDS_CYCLES] = {1, 2, 1, 2, 3, 1, 2, 3, 4}, CYCLE_B[ODDS_CYCLES] = {2, 2, 3, 3, 3, 4, 4, 4, 4};
static const char *const CYCLE_NAME[ODDS_CYCLES] = {"1:2", "2:2", "1:3", "2:3", "3:3", "1:4", "2:4", "3:4", "4:4"};
/* where the Odds knob stands for a step's condition: 1..31 a chance, 32 every pass, 33.. a cycle */
static int odds_at(uint8_t cond)
{
    if ((cond & 0xE0u) == BB_COND_CHANCE) return (int)(cond & 31u);
    for (int i = 0; i < ODDS_CYCLES; i++) if (cond == bb_cond_cycle(CYCLE_A[i], CYCLE_B[i])) return 33 + i;
    return 32;
}
const char *bb_inst_knob_text(const bb_inst *m, unsigned knob)
{
    if (m->clear_on) return " ";                    /* no number: a turn clears */
    if (!seq_step_knob(m, knob) || knob != 2) return 0;
    int at = odds_at(m->pattern.lane[m->selected].step[m->held].cond);
    return at > 32 ? CYCLE_NAME[at - 33] : 0;
}
void bb_inst_knob(bb_inst *m, unsigned knob, int clicks)
{
    m->touched++;
    if (knob >= BB_PARAMS || !clicks) return;
#if BB1
    if (m->b_focus) {
        int value = (knob ? (int)bb_inst_second_swing(m) : m->second.level) + clicks;
        if (!knob) m->second.level = (uint8_t)(value < 0 ? 0 : value > 127 ? 127 : value);
        else if (knob == 1) m->second.swing = (uint8_t)(value < 0 ? 0 : value > BB_SWING ? BB_SWING : value);
        else if (knob == 2) {
            unsigned bit = 1u << m->b_row;
            if (clicks > 0) m->second.mute |= bit;
            else m->second.mute &= ~bit;
        } else m->second.muted = clicks > 0;
        return;
    }
#endif
    /* Will, 25 November, 21:48: "i would like to free up the select knob. let's move bpm to glo. hold glo to edit bpm
     * with any of the four knobs." */
    if (m->glo_held) { m->glo_turned = 1; bb_inst_tempo(m, clicks * (knob_speed > 3 ? 3 : (int)knob_speed)); return; }
    /* SEQ held, a knob turned either way (25 November: "currently there is nowhere that you can clear … hold seq and
     * rotate knob 1 to clear bar sequence, knob 2 to clear sound sequence and knob 3 to clear all sequences").
     * Bar: the chosen sound's steps in the bar shown. Sound: the chosen sound, every bar. All: every sound.
     * The first two can be stepped back with SELECT + OCT-; all cannot (one sound is kept, not twenty-seven). */
    if (m->clear_on) {
        /* Will, 25 November, 18:22: a burst of sixteen spokes; the knob under Bar, Sound or All lights them one at a
         * time, and the clear happens when all sixteen are lit. Another knob starts again on that knob; turning back
         * puts spokes out; letting SEQ go before the sixteenth cancels. His study has Clear, Bar, Sound, All over the
         * four knobs, so the first knob does nothing. */
        if (knob < 1) return;
        if (m->clear_knob != knob) { m->clear_knob = (uint8_t)knob; m->clear_n = 0; m->cleared = 0; }
        if (m->cleared) return;                          /* done: nothing more till SEQ is let go or another knob is turned */
        int n = (int)m->clear_n + clicks; m->clear_n = (uint8_t)(n < 0 ? 0 : n > 16 ? 16 : n);
        if (m->clear_n < 16) return;
        m->pat_edit++;
        knob--;
        if (knob < 2) undo_keep(m); else m->undo.have = 0;
        for (unsigned l = knob == 2 ? 0u : m->selected; l < (knob == 2 ? (unsigned)BB_LANES : m->selected + 1u); l++)
            for (unsigned st = knob == 0 ? m->bar * 16u : 0u; st < (knob == 0 ? m->bar * 16u + 16u : (unsigned)BB_STEPS); st++) {
                bb_step_unlock(&m->pattern, l, st); m->pattern.lane[l].step[st] = (bb_step){0}; m->pattern.lane[l].velocity[st] = 0;
            }
        if (knob == 1) memset(m->pattern.euclid[m->selected], 0, BB_EUCLID);      /* Build 132: a sound cleared loses its figure; */
        if (knob == 2) memset(m->pattern.euclid, 0, sizeof m->pattern.euclid);      /* all, every figure. A bar: the figure is not the bar's */
        if (m->page == BB_PAGE_ARP) euclid_read(m);
        m->held = BB_NONE; m->cleared = (uint8_t)(knob + 1u); recount(m);
        return;
    }
    if (seq_step_knob(m, knob)) {                                /* SEQ, a step held: how that step is played */
        m->pat_edit++;
        bb_step *st = &m->pattern.lane[m->selected].step[m->held];
        m->held_edited = 1;
        if (knob == 0) { if (clicks) bb_lane_set_slide(&m->pattern.lane[m->selected], m->held, clicks > 0); }   /* Build 125: SLIDE, in the place SWING leaves while a step is held */
        else if (knob == 1) bb_step_set_ratchet(st, clamp((int)bb_step_ratchet(st) + clicks, 1, 4));
        else if (knob == 2) {                                    /* 32 = every pass: no condition at all */
            /* Build 45: past every pass the same knob goes on into the cycles: 1:2 is the first pass of every two,
             * 4:4 the last of every four. One knob for "sometimes" and for "every fourth time". */
            int was = odds_at(st->cond), now = (int)clamp(was + clicks, 1, 32 + ODDS_CYCLES);
            if ((was < 32 && now > 32) || (was > 32 && now < 32)) now = 32;      /* every pass is a stop: one turn does not carry through it */
            st->cond = now < 32 ? bb_cond_chance((unsigned)now) : now == 32 ? BB_COND_ALWAYS : bb_cond_cycle(CYCLE_A[now - 33], CYCLE_B[now - 33]);
        } else st->nudge = (int8_t)(clicks > 0 ? (st->nudge + clicks > BB_NUDGE ? BB_NUDGE : st->nudge + clicks) : (st->nudge + clicks < -BB_NUDGE ? -BB_NUDGE : st->nudge + clicks));
        return;
    }
    if (bb_inst_automating(m) && m->held == BB_NONE) {
        if (knob >= 3) return;
        if (!(m->auto_mask >> knob & 1u)) m->auto_val[knob] = m->pad[m->selected].param[knob];
        m->auto_val[knob] = (uint8_t)turned(m->auto_val[knob], clicks); m->auto_mask |= (uint8_t)(1u << knob); m->rec_used = 1;
        auto_write(m, (pos(m) ? pos(m) - 1u : 0u) / BB_STEP_TICKS);        /* the step sounding now takes it too */
        return;
    }
    int own = bb_inst_locks(m, knob);
    if (m->held != BB_NONE && own < 0) m->held_edited = 1;       /* a knob of the whole instrument, turned with a step held: it is not also a tap on that step */
    if (own >= 0) {                                              /* a held step: this hit alone */
        m->pat_edit++;
        const bb_step *s = &m->pattern.lane[m->selected].step[m->held];
        unsigned now = s->lock ? m->pattern.lock[s->lock - 1u][own] : BB_LOCK_KEEP;
        if (now == BB_LOCK_KEEP) now = own == BB_LOCK_LEVEL && !BASS_CHOSEN(m) ? m->pad[m->selected].volume : m->pad[m->selected].param[knob];
        if (bb_step_lock(&m->pattern, m->selected, m->held, (unsigned)own, turned(now, clicks))) m->held_edited = 1;
        return;
    }
    if (m->page == BB_PAGE_EDIT && knob == 0) {
        bb_pad *pad = &m->pad[m->selected];
        uint16_t was = pad->engine;
        pad->engine = (uint16_t)clamp((int)pad->engine + clicks, 0, (int)m->engines - 1);
        if (pad->engine != was) bb_pad_more_reset(pad);
        return;
    }
    if (m->page == BB_PAGE_GLO && m->glo_layer) {                /* Build 127: BLEND; A and B: right keeps what is set now, left lets it go */
        if (knob == 0) bb_inst_blend(m, (unsigned)clamp((int)m->scene_at + clicks, 0, 100));
        else if (knob <= 2) { if (clicks > 0) bb_inst_scene_keep(m, knob - 1u); else m->scene_have &= (uint8_t)~knob; }
        else m->glow = (uint8_t)clamp((int)m->glow + clicks, 0, 3);   /* Build 140: the buttons' glow, unnamed: its place is Will's to give */
        return;
    }
    if (follow_knob(m, knob)) {                                  /* Build 127: FOLLOW's amount: -63..63, shown 0..100 with 50 none */
        bb_pad *pad = &m->pad[m->selected];
        pad->follow_amount = (int8_t)clamp((int)pad->follow_amount + clicks, -63, 63);
        return;
    }
    unsigned max;
    uint8_t *slot = knob_slot(m, knob, &max);
    if (!slot) return;
    unsigned min = m->page == BB_PAGE_ARP && knob == 1 ? 1u : m->page == BB_PAGE_GLO && knob == 1 ? 1u : 0u;
    *slot = max == 127 ? (uint8_t)turned(*slot, clicks) : (uint8_t)clamp((int)*slot + clicks, (int)min, (int)max);
    if (m->page == BB_PAGE_FX && knob == 3 && m->fx_layer < BB_FX) bb_inst_fx_global(m, m->selected);          /* MIX is the whole machine's */
    if (m->page == BB_PAGE_ARP) {
        if (m->e_hits > m->e_steps) m->e_hits = m->e_steps;
        if (m->e_rotate >= m->e_steps) m->e_rotate = 0;
        euclid_write(m);
    }
}

/* TIME was one of eight lengths counted in the tempo until Build 16; it is now the length itself. What each of the
 * eight was at 120 to the minute, as a TIME of today: 62, 83, 125, 167, 250, 375, 500 and 750 ms (see bb_fx_time_seconds). */
unsigned bb_fx_time_of_division(unsigned division) { static const uint8_t T[8] = {15, 28, 47, 60, 79, 97, 110, 127}; return T[division < 8 ? division : 7]; }

const char *bb_inst_page_name(const bb_inst *m)
{
    static const char *const name[BB_PAGES] = {"HOME", "SEQ", "EUCLID", "ENV", "LFO", "EDIT", "GLOBAL", "FX"};
    return name[m->page < BB_PAGES ? m->page : 0];
}
const char *bb_inst_knob_name(const bb_inst *m, unsigned knob, const char *const param_names[BB_PARAMS])
{
    static const char *const names[BB_PAGES][BB_PARAMS] = {
        {0, 0, 0, 0}, {"SWING", ".", ".", "."}, {"HITS", "STEPS", "ROTATE", ""}, {"ATTACK", "DECAY", "RANDOM", "RELEASE"},
        {"RATE", "SHAPE", "AMOUNT", "TO"}, {"ENGINE", "VOLUME", "", ""}, {"VOLUME", "VOICES", "DRIVE", "PUNCH"},
        {0, 0, 0, 0}};
    static const char *const effect[BB_FX][BB_PARAMS] = {{"TIME", "LENGTH", "FDBK", "MIX"}, {"SIZE", "DEPTH", "SPACE", "MIX"}, {"CLIP", "SAT", "AGE", "MIX"}, {"RATE", "DEPTH", "FBK", "MIX"}};
    if (knob < BB_PARAMS && m->page == BB_PAGE_FX && m->fx_layer == BB_FX) { static const char *const pump[4] = {"PUMP", "IT", "REAL", "GOOD"}; return pump[knob]; }
    if (knob < BB_PARAMS && m->page == BB_PAGE_FX) return effect[m->fx_layer < BB_FX ? m->fx_layer : 0][knob];
    if (knob >= BB_PARAMS) return "";
    if (m->clear_on) { static const char *const clear[4] = {"CLEAR", "BAR", "SOUND", "ALL"}; return clear[knob]; }      /* what each would clear */
    if (seq_step_knob(m, knob)) { static const char *const held[4] = {"SLIDE", "ROLL", "ODDS", "NUDGE"}; return held[knob]; }
    if (m->page == BB_PAGE_GLO && m->glo_layer) { static const char *const scene[4] = {"BLEND", "A", "B", "."}; return scene[knob]; }   /* Build 127 */
    if (m->page == BB_PAGE_LFO && m->lfo_layer) { static const char *const follow[4] = {"FOLLOW", "TO", ".", "."}; return follow[knob]; }   /* Build 127 */
#if BB1
    if (m->page == BB_PAGE_HOME && m->held != BB_NONE && knob == 3 && m->selected == BB_LANES - 1) return "RESO";   /* the bass: a step's fourth value is its resonance */
#endif
    if (m->page == BB_PAGE_HOME && m->held != BB_NONE && knob == 3) return "LEVEL";
    if (m->page == BB_PAGE_HOME) return param_names && param_names[knob] ? param_names[knob] : "";
    return names[m->page][knob];
}
/* Build 42: on SEQ, with a step held, the three knobs that page leaves empty are how that one step is played: ROLL
 * (1 to 4 hits in the step's time), CHANCE (how many passes in a hundred it plays; which ones is fixed by the
 * pattern, so it is the same every time round) and NUDGE (50 is on the grid; under 50 early, over 50 late, by up
 * to just under half a step). The sequencer has had all three since BB1; this is the first way to reach them. */
static int follow_knob(const bb_inst *m, unsigned knob) { return m->page == BB_PAGE_LFO && m->lfo_layer && knob == 0 && m->held == BB_NONE; }
static int seq_step_knob(const bb_inst *m, unsigned knob) { return m->page == BB_PAGE_SEQ && m->held != BB_NONE && knob <= 3; }   /* Build 125: the first knob too (SLIDE) */
unsigned bb_inst_knob_max(const bb_inst *m, unsigned knob)
{
    if (seq_step_knob(m, knob)) return knob == 0 ? 1 : knob == 1 ? 4 : 100;
    if (follow_knob(m, knob)) return 100;
    if (m->page == BB_PAGE_GLO && m->glo_layer) return knob == 0 ? 100 : knob == 3 ? 3 : 1;
    unsigned max = 127;
    if (knob < BB_PARAMS) knob_slot((bb_inst *)m, knob, &max);
    return max == 127 ? 100 : max;
}
unsigned bb_inst_knob_value(const bb_inst *m, unsigned knob)
{
    unsigned max;
    if (knob >= BB_PARAMS) return 0;
    if (m->page == BB_PAGE_EDIT && knob == 0) return m->pad[m->selected].engine;
    if (m->page == BB_PAGE_GLO && m->glo_layer) return knob == 0 ? m->scene_at : knob <= 2 ? (m->scene_have >> (knob - 1u) & 1u) : m->glow;
    if (follow_knob(m, knob)) return (unsigned)(((int)m->pad[m->selected].follow_amount + 63) * 100 + 63) / 126u;   /* 50: none */
    if (seq_step_knob(m, knob)) {
        const bb_step *st = &m->pattern.lane[m->selected].step[m->held];
        if (knob == 0) return bb_lane_slide(&m->pattern.lane[m->selected], m->held);   /* Build 125: 1 it slides to the next hit's pitch, 0 it does not */
        if (knob == 1) return bb_step_ratchet(st);
        if (knob == 2) return (st->cond & 0xE0u) == BB_COND_CHANCE ? ((st->cond & 31u) * 100u + 16u) / 32u : 100u;
        return (unsigned)(50 + st->nudge * 4);
    }
if (bb_inst_automating(m) && m->held == BB_NONE && knob < 3 && (m->auto_mask >> knob & 1u)) return m->auto_val[knob];   /* the value being written */
        int own = bb_inst_locks(m, knob);
    if (own >= 0) {
        bb_hit probe = {.lane = m->selected};
        const bb_step *s = &m->pattern.lane[m->selected].step[m->held];
        memset(probe.lock, BB_LOCK_KEEP, sizeof probe.lock);
        if (s->lock) memcpy(probe.lock, m->pattern.lock[s->lock - 1u], sizeof probe.lock);
        if (m->page == BB_PAGE_HOME && own == BB_LOCK_LEVEL) {
            unsigned level = probe.lock[BB_LOCK_LEVEL];
            if (level == BB_LOCK_KEEP) level = BASS_CHOSEN(m) ? m->pad[m->selected].param[BB_PARAM_RANDOM] : m->pad[m->selected].volume;
            return bb_shown(level);
        }
        return bb_shown(own >= BB_LOCK_FX ? bb_inst_hit_fx(m, &probe, (unsigned)own - BB_LOCK_FX) : bb_inst_hit_param(m, &probe, knob));
    }
    const uint8_t *slot = knob_slot((bb_inst *)m, knob, &max);
    return !slot ? 0 : max == 127 ? bb_shown(*slot) : *slot;
}
unsigned bb_inst_hit_param(const bb_inst *m, const bb_hit *h, unsigned param)
{
    if (param >= BB_PARAMS || h->lane >= BB_PADS) return 64;
    unsigned own = h->lock[LOCK_OF[param]];
    return own != BB_LOCK_KEEP ? own : m->pad[h->lane].param[param];
}
/* Build 154: the scale for tuned percussion. Notes of each scale, a bit a semitone from the root.
 * A sound's PITCH is an octave in 64 steps (voice/bb_pads.c ratio): 18.75 cents a step, 64 the engine as it is.
 * Build 155: where the engine's own pitch is known (voice/bb_tuning.inc, given here by bb_inst_tuning) every hit
 * of it is brought to the nearest note of the scale in the chosen key, whatever sound it is on, so two sounds in
 * one scale are in tune with each other: the PITCH to the nearest step and the rest as cents (bb_inst_hit_cents).
 * An engine with no pitch of its own (255) is as in Build 154: its steps' own pitches, counted from its PITCH. */
static const uint16_t TUNED[BB_TUNED_SCALES] = {0xFFF, 0xAB5, 0x5AD, 0x4A9, 0x295, 0x6AD, 0x5AB};
static const uint8_t *engine_tune; static unsigned engine_tunes;
void bb_inst_tuning(const uint8_t *table, unsigned engines) { engine_tune = table; engine_tunes = engines; }
unsigned bb_inst_pitch_snap(unsigned scale, unsigned base, unsigned value)
{
    if (scale >= BB_TUNED_SCALES || value > 127u || base > 127u) return value;
    int want = ((int)value - (int)base) * 3, best = 0, far = 1 << 30;        /* in sixteenths of a semitone (a step is 3/16) */
    for (int n = -24; n <= 24; n++) {
        if (!(TUNED[scale] >> (unsigned)((n % 12 + 12) % 12) & 1u)) continue;
        int at = (int)base + (n * 16 + (n < 0 ? -1 : 1)) / 3;
        if (at < 0 || at > 127) continue;
        int d = n * 16 - want; if (d < 0) d = -d;
        if (d < far || (d == far && (n < 0 ? -n : n) < (best < 0 ? -best : best))) { far = d; best = n; }
    }
    return (unsigned)((int)base + (best * 16 + (best < 0 ? -1 : 1)) / 3);
}
/* the engine's own pitch in cents above C (0..1199), or -1 */
static int engine_cents(const bb_inst *m, unsigned lane)
{
    unsigned e = m->pad[lane].engine;
    return engine_tune && e < engine_tunes && engine_tune[e] < 240u ? (int)engine_tune[e] * 5 : -1;
}
/* PITCH `value` of an engine at `own` cents above C: the nearest note of the scale in `key`, as a PITCH and the
 * cents still to go (-10..10). Hundredths of a cent throughout: a step is 1875. */
static unsigned absolute_snap(unsigned scale, unsigned key, int own, unsigned value, int *cents)
{
    int at = own * 100 + ((int)value - 64) * 1875, best = at, far = 1 << 30;   /* hundredths of a cent above some C */
    for (int n = -60; n <= 60; n++) {
        if (!(TUNED[scale] >> (unsigned)(((n - (int)key) % 12 + 12) % 12) & 1u)) continue;
        int note = n * 10000, to = 64 * 1875 + note - own * 100;               /* the PITCH that note needs, x1875 */
        if (to < 0 || to > 127 * 1875) continue;
        int d = note - at; if (d < 0) d = -d;
        if (d < far) { far = d; best = note; }
    }
    if (far == 1 << 30) { *cents = 0; return value; }
    int need = 64 * 1875 + best - own * 100, v = (need + 937) / 1875;
    if (v > 127) v = 127;
    *cents = (need - v * 1875 + (need - v * 1875 < 0 ? -50 : 50)) / 100;
    return (unsigned)v;
}
static unsigned tuned_pitch(const bb_inst *m, const bb_hit *h, unsigned v, int own_pitch, int *cents)
{
    *cents = 0;
    if (!m->tuned || h->lane >= BB_PADS || v > 127u) return v;
    int own = engine_cents(m, h->lane);
    if (own >= 0) return absolute_snap(m->tuned - 1u, m->tuned_key, own, v, cents);
    return own_pitch ? bb_inst_pitch_snap(m->tuned - 1u, m->pad[h->lane].param[BB_PARAM_PITCH], v) : v;
}
unsigned bb_inst_hit_pitch(const bb_inst *m, const bb_hit *h)
{
    int cents; return tuned_pitch(m, h, bb_inst_hit_param(m, h, BB_PARAM_PITCH), h->lane < BB_PADS && h->lock[BB_LOCK_TUNE] != BB_LOCK_KEEP, &cents);
}
int bb_inst_hit_cents(const bb_inst *m, const bb_hit *h)
{
    int cents; tuned_pitch(m, h, bb_inst_hit_param(m, h, BB_PARAM_PITCH), h->lane < BB_PADS && h->lock[BB_LOCK_TUNE] != BB_LOCK_KEEP, &cents); return cents;
}
unsigned bb_inst_slide_pitch(const bb_inst *m, const bb_hit *h)
{
    if (h->lane >= BB_PADS) return 64;
    int cents; unsigned own = h->slide_pitch != BB_LOCK_KEEP;
    return tuned_pitch(m, h, own ? h->slide_pitch : m->pad[h->lane].param[BB_PARAM_PITCH], (int)own, &cents);
}
void bb_inst_tuned(bb_inst *m, unsigned scale, unsigned key) { m->tuned = (uint8_t)(scale > BB_TUNED_SCALES ? 0u : scale); if (key < 12u) m->tuned_key = (uint8_t)key; }
unsigned bb_inst_hit_fx(const bb_inst *m, const bb_hit *h, unsigned effect)
{
    if (effect >= BB_FX || h->lane >= BB_PADS) return 0;
    unsigned own = bb_lock_fx(h->lock, effect);
    return own != BB_LOCK_KEEP ? own : m->fx[h->lane][effect];
}
/* The hits carry no velocity of their own, so it is looked up by sound among the played hits just handed out;
 * the latest strike of a sound is the one that counts. */
unsigned bb_inst_hit_velocity(const bb_inst *m, const bb_hit *h)
{
    if (h->ratchet_hit == BB_HIT_GRACE) return 64u;   /* a flam's grace stroke: about half as hard, rounder */
    for (unsigned i = m->played; i--;)
        if (m->audition[i].lane == h->lane && m->audition_velocity[i]) return m->audition_velocity[i];
    if (h->accent) return 0;
    if (h->velocity) return h->velocity;                         /* a step's exact velocity (Build 121) */
    return h->strike == BB_STRIKE_SOFT ? BB_VELOCITY_SOFT : h->strike == BB_STRIKE_GHOST ? BB_VELOCITY_GHOST : 0;   /* a step's own strength (Build 117) */
}

int bb_inst_tempo_held(const bb_inst *m) { return m->glo_held; }
void bb_inst_tempo(bb_inst *m, int clicks) { m->touched++; m->tempo = (uint8_t)clamp(m->tempo + clicks, BB_TEMPO_MIN, BB_TEMPO_MAX); }

void bb_inst_ext_start(bb_inst *m) { m->heard_now = m->heard_last = 0; m->heard_bar = 0; m->ext = 1; m->ext_clocks = 0; m->running = 1; m->tick = 0; m->pat_base = 0; m->phase = 0; m->ext_frames = 0; m->ext_phase_q8 = 0; m->ext_rebase = 1; m->ext_discard = 0; m->due = 1; }
int bb_inst_solo(const bb_inst *m) { return m->live.solo != 0; }
void bb_inst_ext_stop(bb_inst *m)
{
    if (!m->ext) return;
    m->running = 0;
    m->ext_rebase = 1;
    m->ext_discard = 0;
    m->play_held = 0;
    m->fill = 0;
    m->live.fill = 0;
}
void bb_inst_ext_continue(bb_inst *m)
{
    if (m->ext && !m->running) { m->running = 1; m->ext_rebase = 0u; m->ext_discard = 1; }
    /* Build 99: a DAW started mid-song sends Song Position and Continue with no Start before them. Continue then
     * takes the clock from here (where Song Position put the steps, or where they stood), its first clock rebasing */
    else if (!m->ext && !m->running) { m->ext = 1; m->running = 1; m->ext_rebase = 1u; m->ext_discard = 0; m->ext_frames = 0; m->ext_phase_q8 = 0; m->due = 1; m->ext_clocks = m->tick / 4u; }
}
/* Build 99: MIDI Song Position Pointer (F2): beats are sixteenths from the song's start (six clocks each). Obeyed
 * only while stopped, as the MIDI specification asks; the steps move there and Continue picks up from that place. */
void bb_inst_ext_position(bb_inst *m, unsigned beats)
{
    if (m->running) return;
    m->tick = beats * BB_STEP_TICKS; m->pat_base = 0;
    m->ext_clocks = beats * 6u;
    m->phase = 0;
}
void bb_inst_ext_clock(bb_inst *m, uint32_t frames_since_last)
{
    if (!m->ext) return;
    if (m->running) m->ext_clocks++;
    if (m->ext_rebase) {
        m->ext_rebase = 0u;
        m->ext_discard = 0u;
        m->ext_frames = 0u;
        m->ext_phase_q8 = 0u;
        return;
    }
    if (m->ext_discard) {
        m->ext_discard = 0u;
        /* Continue can follow a short clock pause. Ignore that interval, but retain the last valid tempo. */
        if (!frames_since_last) m->ext_frames = 0u;
        m->ext_phase_q8 = 0u;
        return;
    }
    if (frames_since_last) {
        uint64_t period_q8 = (uint64_t)frames_since_last << 8;
        m->ext_frames = m->ext_frames ? (uint32_t)(((uint64_t)m->ext_frames * 3u + period_q8 + 2u) / 4u) : (uint32_t)period_q8;
    } else {
        /* The board passes zero after an untrustworthy gap. Do not carry a stale tempo estimate or fractional phase. */
        m->ext_frames = 0u;
        m->ext_phase_q8 = 0u;
    }
}

/* A hit the instrument made itself, listed as a note to send: the key's note, 100, or 127 with an accent. */
static void note_out(bb_inst *m, const bb_hit *h)
{
    if (!m->midi_notes_out || h->lane >= BB_KEYS || m->out_notes >= sizeof m->out_note) return;
    m->out_note[m->out_notes] = (uint8_t)bb_key_note(h->lane);
    m->out_velocity[m->out_notes++] = h->ratchet_hit == BB_HIT_GRACE ? 64 : h->accent ? 127 : h->velocity ? h->velocity : h->strike == BB_STRIKE_SOFT ? BB_VELOCITY_SOFT : h->strike == BB_STRIKE_GHOST ? BB_VELOCITY_GHOST : 100;   /* a flam's grace stroke goes out softer too (Build 102) */
}

/* The target runtime has no 64-bit divide helper. Compute rem/denominator in Q10
 * by ten overflow-safe binary fraction steps. */
static uint32_t ext_fraction_q10(uint32_t rem, uint32_t denominator)
{
    uint32_t fraction = 0;
    for (unsigned i = 0; i < 10u; i++) {
        fraction <<= 1;
        uint32_t other = denominator - rem;
        if (rem >= other) { rem -= other; fraction |= 1u; }
        else rem += rem;
    }
    return fraction;
}

/* floor((rate * 60 * 256) * 1024 / period_q8), using only 32-bit divides. */
static uint32_t ext_step_q8(uint32_t rate_hz, uint32_t period_q8)
{
    uint32_t per_tick_q8 = rate_hz * 60u * 256u;
    uint32_t whole = per_tick_q8 / period_q8;
    uint32_t rem = per_tick_q8 % period_q8;
    return whole * 1024u + ext_fraction_q10(rem, period_q8);
}

/* One tick is 1/96 of a beat: every frame adds tempo x 96 to the phase, and a tick is rate x 60 of it. */
/* Build 86: fills. At a bar line: a fill cued or due by the auto count
 * (the last bar of every fill_every), taken in turn from the groove's own; a fill plays in place of the pattern for
 * its own length (a bar; the 200 book's ending two), then the pattern goes on from where the clock is. */
static unsigned fill_bar(const bb_inst *m)       /* a bar's ticks: twelve sixteenths for a 3/4 groove (48 steps of 24) */
{
    return m->loop == 48u && m->pattern.lane[0].rate == BB_STEP_TICKS ? 12u * BB_STEP_TICKS : 16u * BB_STEP_TICKS;
}
/* Build 89: a fill made from the groove, for a 4/4 groove with no breaks of its own or of its style (CORE, LAB, the
 * small machine shelves, a pattern of one's own). The bar plays as written until the fill starts; from there the
 * snare and the toms (the keys of notes 38, 48, 45, 41) take over. Five shapes, a different one at each cue. Song
 * grooves still have none. It spans the whole bar, as a break does, so a fill ends at the bar line as one does. */
enum { MADE_FILL = 0x8000u, MADE_SHAPES = 5, MADE_SD = 38 - BB_LOW_NOTE, MADE_HT = 48 - BB_LOW_NOTE, MADE_MT = 45 - BB_LOW_NOTE, MADE_LT = 41 - BB_LOW_NOTE };
#define B(t) (1u << (t))
static const struct { uint8_t start; uint16_t on[4], acc[4]; } MADE[MADE_SHAPES] = {          /* snare, high, mid, low tom */
    {12, {B(12) | B(13) | B(14) | B(15), 0, 0, 0}, {B(12), 0, 0, 0}},                                     /* the last beat on the snare */
    { 8, {B(8) | B(9), B(10) | B(11), B(12) | B(13), B(14) | B(15)}, {B(8), B(10), B(12), B(14)}},       /* half a bar down the toms */
    { 8, {B(8) | B(10) | B(12) | B(13) | B(14) | B(15), 0, 0, 0}, {B(8) | B(12), 0, 0, 0}},                 /* the snare, eighths into sixteenths */
    {12, {0, B(12) | B(13), B(14), B(15)}, {0, B(12), 0, 0}},                                             /* the last beat down the toms */
    { 8, {B(8) | B(11) | B(14), 0, B(15), B(10) | B(13)}, {B(8) | B(11) | B(14), 0, 0, 0}},                /* three, three and two */
};
/* Build 90: the same in sixteenth-note triplets (24 a bar, two bars: SLOW on CR-8000 and POPS), on their own grid */
enum { MADE_ANSWER = 0x2000u };       /* Build 153: the pattern as written, with answer_on's steps added on the snare's sound */
enum { MADE_TRIP = 0x4000u, MADE_T_SHAPES = 3, TRIP_TICKS = 16 };
static const struct { uint8_t start; uint32_t on[4], acc[4]; } MADE_T[MADE_T_SHAPES] = {
    {18, {B(18) | B(19) | B(20) | B(21) | B(22) | B(23), 0, 0, 0}, {B(18) | B(21), 0, 0, 0}},                    /* the last beat on the snare */
    {12, {B(12) | B(13) | B(14), B(15) | B(16) | B(17), B(18) | B(19) | B(20), B(21) | B(22) | B(23)},
         {B(12), B(15), B(18), B(21)}},                                                                          /* half a bar down the toms */
    {18, {0, B(18) | B(19), B(20) | B(21), B(22) | B(23)}, {0, B(18), 0, 0}},                                    /* the last beat down the toms */
};
#undef B
static unsigned made_fills(const bb_inst *m)    /* 1: whole 4/4 bars of sixteenths; 2: two bars of triplets; 0: none (or a song) */
{
    if (m->groove >= 1u && m->groove <= BB_FACTORY && song_groove(m->groove)) return 0;
    if (m->pattern.lane[0].rate == BB_STEP_TICKS && !m->loop) return 1;
    if (m->pattern.lane[0].rate == TRIP_TICKS && m->loop == 48u) return 2;
    return 0;
}
static int fill_steps(unsigned fill, unsigned sound, uint64_t *on, uint64_t *acc, unsigned *len, unsigned *rate)
{
    if (!(fill & MADE_FILL)) return bb_factory_fill_steps(fill, sound, on, acc, len, rate);
    unsigned k = sound == MADE_SD ? 0u : sound == MADE_HT ? 1u : sound == MADE_MT ? 2u : sound == MADE_LT ? 3u : 4u;
    if (fill & MADE_TRIP) {
        unsigned sh = (fill & 0xFFu) % MADE_T_SHAPES;
        *on = k < 4u ? MADE_T[sh].on[k] : 0u; *acc = k < 4u ? MADE_T[sh].acc[k] : 0u;
        if (len) *len = 24u;
        if (rate) *rate = TRIP_TICKS;
        return 1;
    }
    unsigned sh = (fill & 0xFFu) % MADE_SHAPES;
    *on = k < 4u ? MADE[sh].on[k] : 0u; *acc = k < 4u ? MADE[sh].acc[k] : 0u;
    if (len) *len = 16u;
    if (rate) *rate = BB_STEP_TICKS;
    return 1;
}
unsigned bb_made_fill_start(unsigned fill)
{
    if (!(fill & MADE_FILL)) return 0u;
    return fill & MADE_TRIP ? MADE_T[(fill & 0xFFu) % MADE_T_SHAPES].start : MADE[(fill & 0xFFu) % MADE_SHAPES].start;
}
/* Build 127: a made fill is played on the pattern's own sounds. Where the pattern has no snare, the snare's part
 * goes to its busiest sound that is not the kick, a hat or a tom (a clap, a rim, a block); a pattern with none of
 * those keeps the snare. Found once, as the fill begins. */
static unsigned made_snare(const bb_inst *m)
{
    enum { KICK = 36 - BB_LOW_NOTE, CH = 42 - BB_LOW_NOTE, OH = 46 - BB_LOW_NOTE };
    unsigned best = MADE_SD, most = 0;
    for (unsigned l = 0; l < BB_PADS; l++) {
        if (SOUND_FOR[l] != l || l == KICK || l == CH || l == OH || l == MADE_HT || l == MADE_MT || l == MADE_LT) continue;
        unsigned n = 0;
        for (unsigned s = 0; s < BB_STEPS; s++) n += (m->pattern.lane[l].step[s].flags & BB_STEP_ON) != 0;
        if (l == MADE_SD && n) return MADE_SD;
        if (n > most) { most = n; best = l; }
    }
    return best;
}
static unsigned made_fill_ticks(unsigned fill) { return fill & MADE_TRIP ? TRIP_TICKS : BB_STEP_TICKS; }
static void fill_bar_line(bb_inst *m)
{
    unsigned n = 0;
    if (m->tick) m->bars_heard++;
    int made = 0;
    if (m->fill_cue || (m->fill_every && m->bars_heard % m->fill_every == m->fill_every - 1u)) {
        n = bb_groove_fill_count(m->groove);
        if (!n && made_fills(m)) { made = (int)made_fills(m); n = made == 2 ? MADE_T_SHAPES : MADE_SHAPES; }   /* Build 89: one made from the groove (90: in triplets too) */
    }
    if (n && m->answer && made_fills(m) == 1 && m->heard_last) {          /* Build 153: answer what was just played */
        m->fill_cue = 0;
        if (__builtin_popcount(m->heard_last) >= 9) return;               /* a busy bar: stay out of the way */
        unsigned r = (m->heard_last | (unsigned)m->heard_last >> 8) & 0xFFu, on = (r << 8) & ~(unsigned)m->heard_last;
        if (!on) on = ~(unsigned)m->heard_last & 0xAA00u;                 /* the same in both halves: the off sixteenths left free */
        if (m->answer == 2u) {                                            /* with room: never on a step the bass drum or the snare already has in this bar */
            unsigned occ = 0, base = (pos(m) / BB_STEP_TICKS) % loop_len(m) / 16u * 16u, sn = made_snare(m);
            for (unsigned st = 8; st < 16u && base + st < BB_STEPS; st++)
                if ((m->pattern.lane[36 - BB_LOW_NOTE].step[base + st].flags | m->pattern.lane[sn].step[base + st].flags) & BB_STEP_ON) occ |= 1u << st;
            if (!(on & ~occ)) on = ~(unsigned)m->heard_last & 0xAA00u;    /* nothing left of the echo: the off sixteenths */
            on &= ~occ;
        }
        if (on) {
            m->answer_on = (uint16_t)on; m->fill_now = (uint16_t)(MADE_FILL + MADE_ANSWER); m->fill_from = m->tick; m->fill_snare = (uint8_t)made_snare(m);
            return;
        }
    }
    m->fill_cue = 0;
    if (!n) return;
    m->fill_now = (uint16_t)(made ? (unsigned)MADE_FILL + (made == 2 ? (unsigned)MADE_TRIP : 0u) + m->fill_next % n : bb_groove_fill(m->groove, m->fill_next)); m->fill_next++;   /* its own breaks, or its style's (Build 88) */
    m->fill_from = m->tick;
    m->fill_snare = (uint8_t)(made ? made_snare(m) : MADE_SD);
}
static unsigned fill_tick(bb_inst *m, bb_hit *out)
{
    unsigned len, rate, k = 0, rel = m->tick - m->fill_from;
    uint64_t on, acc;
    fill_steps(m->fill_now, 0, &on, &acc, &len, &rate);
    if (m->fill_now & MADE_ANSWER) {
        k = bb_seq_tick(&m->pattern, pos(m), &m->live, out);
        unsigned at = rel / BB_STEP_TICKS, l = m->fill_snare;
        if (rel % BB_STEP_TICKS || at >= 16u || !(m->answer_on >> at & 1u) || m->pattern.lane[l].mute) return k;
        for (unsigned i = 0; i < k; i++) if (out[i].lane == l) return k;          /* the pattern has it there already */
        unsigned first = (unsigned)__builtin_ctz(m->answer_on);
        out[k].lane = (uint8_t)l; out[k].accent = (uint8_t)(at == first); out[k].ratchet_hit = 0; out[k].strike = 0; out[k].slide = 0; out[k].slide_pitch = BB_LOCK_KEEP;
        out[k].velocity = (uint8_t)(at == first ? 0u : 72u + (at - first) * 55u / (15u - first));
        memset(out[k].lock, BB_LOCK_KEEP, BB_LOCK_PARAMS);
        return k + 1u;
    }
    if (rel < bb_made_fill_start(m->fill_now) * made_fill_ticks(m->fill_now)) return bb_seq_tick(&m->pattern, pos(m), &m->live, out);   /* a made fill: the bar as written until it starts */
    if (rel % rate || rel >= len * rate) return 0;
    for (unsigned l = 0; l < BB_PADS; l++) {
        if (SOUND_FOR[l] != l) continue;          /* each of the eleven sounds once (fill_steps folds the keys) */
        /* Build 127: in a made fill the snare's part is played by the sound found for it */
        fill_steps(m->fill_now, !(m->fill_now & MADE_FILL) ? l : l == m->fill_snare ? (unsigned)MADE_SD : l == MADE_SD ? (unsigned)BB_PADS : l, &on, &acc, 0, 0);
        if (!(on >> (rel / rate) & 1u) || m->pattern.lane[l].mute) continue;
        out[k].lane = (uint8_t)l; out[k].accent = (uint8_t)(acc >> (rel / rate) & 1u); out[k].ratchet_hit = 0; out[k].strike = 0; out[k].velocity = 0; out[k].slide = 0; out[k].slide_pitch = BB_LOCK_KEEP;
        if ((m->fill_now & MADE_FILL) && !out[k].accent) {       /* Build 127: a made fill grows to the bar line: 72 as it starts, 127 on its last step */
            unsigned at = rel / rate, from = bb_made_fill_start(m->fill_now);
            out[k].velocity = (uint8_t)(len - 1u > from ? 72u + (at - from) * 55u / (len - 1u - from) : 127u);
        }
        memset(out[k].lock, BB_LOCK_KEEP, BB_LOCK_PARAMS); k++;
    }
    return k;
}
void bb_inst_fill_cue(bb_inst *m) { m->fill_cue = 1; }
void bb_inst_answer(bb_inst *m, unsigned on) { m->answer = (uint8_t)(on > 2u ? 1u : on); }   /* 2: with room (the VIBE's) */
void bb_inst_heard(bb_inst *m)
{
    if (!m->running) return;
    uint32_t at = (m->tick + BB_STEP_TICKS / 2u) / BB_STEP_TICKS; heard_roll(m, at / 16u); m->heard_now |= (uint16_t)(1u << at % 16u);
}
int bb_inst_answer_ready(const bb_inst *m)
{
    unsigned n = (unsigned)__builtin_popcount(m->heard_now);
    return m->running && m->answer && made_fills(m) == 1 && m->heard_bar == m->tick / (16u * BB_STEP_TICKS) && n >= 1u && n < 9u;
}
void bb_inst_fill_auto(bb_inst *m, unsigned every) { m->fill_every = (uint8_t)(every > 64u ? 64u : every); }
/* Build 128: the set's patterns. The one being played is m->pattern; the next stands ready in the bank's spare pattern
 * and the two are traded at a bar line, here in the audio interrupt (10 KB moved: no unpacking, no bank). What was
 * playing is then in the spare, and the foreground keeps it (bb_inst_service). */
static void pattern_take(bb_inst *m)
{
    uint8_t *a = (uint8_t *)&m->pattern, *b = (uint8_t *)bb_bank_stage(), t[64];
    for (unsigned i = 0; i < sizeof m->pattern; i += sizeof t) {
        unsigned n = sizeof m->pattern - i < sizeof t ? (unsigned)(sizeof m->pattern - i) : (unsigned)sizeof t;
        memcpy(t, a + i, n); memcpy(a + i, b + i, n); memcpy(b + i, t, n);
    }
    m->pat_old = m->pat_now; m->pat_old_loop = m->loop;
    m->pat_now = (uint8_t)(m->pat_cue - 1u); m->pat_cue = 0; m->loop = m->pat_loop;
#if defined(BB_PATTERN_POOL) && BB_PATTERN_POOL && defined(BB_COMPACT_PLAYBACK) && BB_COMPACT_PLAYBACK
    m->compact_slot = m->pat_now;               /* the stage came from this slot; later edits make its revision dirty */
    m->compact_ready = 0;                       /* foreground re-pins the new slot after this IRQ */
#endif
    m->pat_base = m->tick;                         /* from its first bar */
    m->undo.have = 0; m->held = BB_NONE; m->auto_mask = 0;
    recount(m); take_bars(m);
    if (m->bar >= m->bars) m->bar = 0;
    if (m->page == BB_PAGE_ARP) euclid_read(m);
    m->pat_state = 2;
}
static void pattern_keep_last(bb_inst *m)
{
    if (m->pat_state != 2) return;
    bb_bank_put(m->pat_old, bb_bank_stage(), m->pat_old_loop);   /* no room (it grew since it was cued): the copy kept at the cue stands */
    m->pat_state = 0;
    m->touched++;                                  /* another pattern under an editor's hands: what it read is stale */
}
/* Asked for from a key or the editor (cheap: the FM-1 handles a key with the interrupts off); done here, in the
 * foreground with the interrupts on: packing one pattern and unpacking another is too long to hold the sound up. */
int bb_inst_pattern(bb_inst *m, unsigned place) { if (place >= BB_PATTERNS) return 0; m->pat_want = (uint8_t)(place + 1u); return 1; }
void bb_inst_service(bb_inst *m)
{
#if defined(BB_PATTERN_POOL) && BB_PATTERN_POOL && defined(BB_COMPACT_PLAYBACK) && BB_COMPACT_PLAYBACK
    if (m->pat_state == 2) compact_view_disable(m); /* release the old view before keeping its last edits */
#endif
    pattern_keep_last(m);
    /* The player can edit after a change was cued. Re-keep the live pattern
     * before allowing the bar-line swap. The interrupt also checks the
     * revision, so it cannot take a stale copy during foreground packing. */
    if (m->pat_state == 1 && (!m->pat_go || m->pat_rev != m->pat_edit)) {
        m->pat_go = 0;
        uint16_t rev = m->pat_edit;
#if defined(BB_PATTERN_POOL) && BB_PATTERN_POOL && defined(BB_COMPACT_PLAYBACK) && BB_COMPACT_PLAYBACK
        int kept = compact_view_sync(m);
#else
        int kept = bb_bank_put(m->pat_now, &m->pattern, m->loop);
#endif
        if (!kept) {
            m->pat_state = 0; m->pat_cue = 0; /* keep playing the edited pattern */
        } else {
            m->pat_rev = rev;
            if (kept == 1 && m->pat_edit == rev) m->pat_go = 1;
        }
    }
    if (!m->pat_want) {
#if defined(BB_PATTERN_POOL) && BB_PATTERN_POOL && defined(BB_COMPACT_PLAYBACK) && BB_COMPACT_PLAYBACK
        (void)compact_view_sync(m);
#endif
        return;
    }
    unsigned place = m->pat_want - 1u;
    m->pat_want = 0;
    m->pat_go = 0;                                 /* the bar line takes nothing from here on; if it just has, keep what it left */
    pattern_keep_last(m);
    m->pat_state = 0; m->pat_cue = 0;
    if (place >= BB_PATTERNS || place == m->pat_now) {
#if defined(BB_PATTERN_POOL) && BB_PATTERN_POOL && defined(BB_COMPACT_PLAYBACK) && BB_COMPACT_PLAYBACK
        (void)compact_view_sync(m);
#endif
        return;        /* the one playing: only the change that was waiting is called off */
    }
    uint16_t rev = m->pat_edit;
#if defined(BB_PATTERN_POOL) && BB_PATTERN_POOL && defined(BB_COMPACT_PLAYBACK) && BB_COMPACT_PLAYBACK
    int current = compact_view_sync(m);
    if (current != 1) {
        if (current == 2) m->pat_want = (uint8_t)(place + 1u);
        return;
    }
#else
    if (!bb_bank_put(m->pat_now, &m->pattern, m->loop)) return;
#endif
    bb_pattern *next = bb_bank_stage();
    unsigned loop = m->loop;
    if (!bb_bank_has(place)) memcpy(next, &m->pattern, sizeof *next);   /* never used: a copy of this one, to vary */
    else if (!bb_bank_get(place, next, &loop)) return;
    m->pat_loop = (uint8_t)loop; m->pat_cue = (uint8_t)(place + 1u); m->pat_state = 1;
    if (m->running) { m->pat_rev = rev; m->pat_go = m->pat_edit == rev; return; }
    pattern_take(m); m->pat_base = 0;
#if defined(BB_PATTERN_POOL) && BB_PATTERN_POOL && defined(BB_COMPACT_PLAYBACK) && BB_COMPACT_PLAYBACK
    compact_view_disable(m);
#endif
    pattern_keep_last(m);
#if defined(BB_PATTERN_POOL) && BB_PATTERN_POOL && defined(BB_COMPACT_PLAYBACK) && BB_COMPACT_PLAYBACK
    (void)compact_view_sync(m);
#endif
}
/* While SELECT is held on HOME the first eight white keys are the eight places: 1 lit (the one playing; the one
 * waiting, winking on the beat), 2 the quarter light (a place that holds a pattern), 0 dark; -1: not now. */
int bb_inst_pattern_light(const bb_inst *m, unsigned white)
{
#if BB1
    if (m->home_down && !m->sel) return white < bb_scene_count() ? (white + 1 == m->scene_shown ? 1 : 2) : 0;
    if (m->b_focus) return -1;
#endif
    if (!m->sel || m->page != BB_PAGE_HOME || white >= 16u) return -1;
    if (white >= BB_PANEL_PATTERNS) return 0;
    if (m->pat_want ? white + 1u == m->pat_want : m->pat_state == 1 && white + 1u == m->pat_cue) return (m->tick / 48u & 1u) == 0;
    if (white == m->pat_now) return 1;
    return bb_bank_has(white) ? 2 : 0;
}
unsigned bb_inst_pattern_now(const bb_inst *m) { return m->pat_now; }
unsigned bb_inst_pattern_cued(const bb_inst *m) { return m->pat_want ? m->pat_want : m->pat_state == 1 ? m->pat_cue : 0u; }
unsigned bb_inst_pattern_used(const bb_inst *m)
{
    unsigned used = 1u << m->pat_now;
    for (unsigned i = 0; i < BB_PATTERNS; i++) if (bb_bank_has(i)) used |= 1u << i;
    return used;
}

unsigned bb_inst_run(bb_inst *m, unsigned frames, unsigned rate_hz, bb_hit out[BB_LANES * 2 + BB_AUDITIONS], unsigned *hits)
{
    unsigned n = 0;
    m->out_notes = 0;
#if BB1
    m->second.fire = m->b_preview;
    m->b_preview = 0;
#endif
    if (m->pump[0] && frames > 64u) frames = 64u;   /* Build 131: while PUMP is on the level is moved every 1.5 ms at the most, not once a block */
    if (m->seq_held && !m->clear_on) { m->seq_frames += frames; if (m->seq_frames >= rate_hz) m->clear_on = 1; }   /* SEQ held one second: the clear screen (Will, 26 November: three "just takes too long to access") */
    if (m->repeat && (!m->running || !m->sel)) m->repeat = 0;   /* the ratchet ends with the transport or SELECT */
    if (m->repeat && m->due && m->tick % BB_STEP_TICKS == 0 && (!m->ext || m->tick < m->ext_clocks * 4u)) play(m, m->repeat - 1u, 0, 0);
    for (unsigned i = 0; i < m->auditions; i++) {
        if (!m->audition_midi[i]) note_out(m, &m->audition[i]);
        out[n++] = m->audition[i];
    }
    m->played = m->auditions; m->auditions = 0;
    if (m->play_held && m->running) { m->play_frames += frames; if (m->play_frames >= rate_hz) { m->play_held = 0; m->fill_every = m->fill_every ? 0u : 4u; } }   /* SELECT + PLAY held a second: auto fill on or off */
    if (!m->running || !frames) { *hits = n; return frames; }
    /* A boundary tick is not eligible until its corresponding F8 edge arrives. */
    if (m->ext && m->due && m->tick >= m->ext_clocks * 4u) { *hits = n; return frames; }
    const uint32_t per_tick = rate_hz * 60u;
    uint32_t step = (uint32_t)m->tempo * 96u;
    if (m->due) {
        m->due = 0;
        if (pos(m) % (16u * BB_STEP_TICKS) == 0 && (m->want_bars != m->bars || m->pattern.lane[0].length != loop_len(m))) take_bars(m);
        if (m->auto_mask && bb_inst_automating(m) && pos(m) % BB_STEP_TICKS == 0) auto_write(m, pos(m) / BB_STEP_TICKS);   /* each step as it comes */
        /* The keys and the SEQ page show the bar that is being heard (Joe, 24 November: a groove is four bars long and
         * only the first could be seen, so steps put in seemed to play one time in four). OCT- or OCT+ while it plays
         * holds the bar shown where it is put, until the next start. Not while a step is held (its key belongs to the
         * bar it was pressed in) and not on the Euclid page, whose knobs are read from the bar shown. */
        if (!m->pinned && m->held == BB_NONE && m->page != BB_PAGE_ARP && m->bars) {
            unsigned heard = pos(m) / (16u * BB_STEP_TICKS) % m->bars;
            if (heard != m->bar) m->bar = (uint8_t)heard;
        }
        if (m->tick % 4u == 0 && !m->ext) m->midi |= BB_MIDI_CLOCK;
        unsigned first = n;
        m->live.swing = (uint8_t)(((unsigned)m->swing * BB_SWING + 63u) / 127u); m->live.swing_eighths = m->swing_grid;
        m->live.played = (uint8_t)(127u - (m->quantize > 127u ? 127u : m->quantize));
        if (m->fill_now) {                        /* a fill over: the pattern again */
            unsigned len, rate; uint64_t on, acc;
            fill_steps(m->fill_now, 0, &on, &acc, &len, &rate);
            if (m->tick - m->fill_from >= len * rate) {
                m->fill_now = 0;
            }
        }
        if (m->pat_state == 1 && m->pat_go && !m->fill_now && !m->fill_cue && pos(m) % fill_bar(m) == 0) {
            if (m->pat_rev == m->pat_edit) pattern_take(m);
            else m->pat_go = 0; /* foreground must keep the edits first */
        }   /* Build 128: the next pattern, from its first bar */
        if (m->tick % (16u * BB_STEP_TICKS) == 0) heard_roll(m, m->tick / (16u * BB_STEP_TICKS));   /* Build 153 */
        if (pos(m) % fill_bar(m) == 0 && !m->fill_now) fill_bar_line(m);
#if BB1
        if (m->second.level && !m->second.muted) {
            unsigned t = pos(m), step = t / BB_STEP_TICKS % BB_STEPS;
            bb_live timing = {0};
            timing.swing = (uint8_t)bb_inst_second_swing(m);
            timing.swing_eighths = m->swing_grid;
            if (t % BB_STEP_TICKS == (unsigned)bb_swing_at(&timing, step)) {
                m->second.step = (uint8_t)step;
                m->second.fire |= m->second.on[step] & ~m->second.mute & ((1u << (BB_SOUNDS - 1)) - 1u);
            }
        }
#endif
        if (m->fill_now) n += fill_tick(m, &out[n]);
        else {
#if defined(BB_PATTERN_POOL) && BB_PATTERN_POOL && defined(BB_COMPACT_PLAYBACK) && BB_COMPACT_PLAYBACK
            const bb_pattern_compact_view *view = m->compact_ready && m->compact_slot == m->pat_now &&
                m->compact_revision == m->pat_edit ? bb_bank_active_view() : 0;
            if (view) n += bb_seq_tick_compact(view, pos(m), &m->live, &out[n]);
            else n += bb_seq_tick(&m->pattern, pos(m), &m->live, &out[n]);
#else
            n += bb_seq_tick(&m->pattern, pos(m), &m->live, &out[n]);
#endif
        }
        for (unsigned i = first; i < n; i++) {
            note_out(m, &out[i]);
            /* a step sounding the same sound at this moment is heard at its own level, not at a played note's */
            for (unsigned a = 0; a < m->played; a++) if (m->audition[a].lane == out[i].lane) m->audition_velocity[a] = 0;
        }
    }
    *hits = n;
    if (m->ext) {
        uint32_t let = m->ext_clocks * 4u;
        if (m->tick >= let) return frames;
        if (m->tick + 5u < let) { m->tick++; m->due = 1; m->ext_phase_q8 = 0; return 1; }
        const uint32_t per_tick_q8 = rate_hz * 60u * 256u;
        uint32_t step_q8 = (uint32_t)m->tempo * 96u * 256u;
        if (m->ext_frames) step_q8 = ext_step_q8(rate_hz, m->ext_frames);
        /* Corrupt or implausibly fast F8 input cannot schedule more than one tick per audio frame. */
        if (step_q8 > per_tick_q8) {
            step_q8 = per_tick_q8;
            m->ext_phase_q8 = 0u;
        }
        uint32_t remaining_q8 = per_tick_q8 - m->ext_phase_q8;
        uint32_t need_q8 = remaining_q8 / step_q8 + (remaining_q8 % step_q8 != 0u);
        if (need_q8 > frames) { m->ext_phase_q8 = (uint32_t)((uint64_t)m->ext_phase_q8 + (uint64_t)frames * step_q8); return frames; }
        m->ext_phase_q8 = (uint32_t)((uint64_t)m->ext_phase_q8 + (uint64_t)need_q8 * step_q8 - per_tick_q8);
        m->tick++; m->due = 1;
        return (unsigned)need_q8;
    }
    uint32_t need = (per_tick - m->phase + step - 1u) / step;
    if (need > frames) { m->phase += frames * step; return frames; }
    m->phase = m->phase + need * step - per_tick;
    m->tick++; m->due = 1;
    return need;
}
