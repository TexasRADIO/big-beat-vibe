/* SPDX-License-Identifier: GPL-3.0-only */
/* Big Beat: the instrument's rules, with no hardware in them (Will's direction, 23 November 2026).
 *
 * The internal sequencer/MIDI model has 27 sound lanes. On the physical panel, eleven black keys select sounds and the
 * sixteen white keys edit steps for the selected sound. The default lane map follows General MIDI percussion order (some
 * sounds are stand-ins), with the keyboard's first C as note 36. A sound has exactly four parameters, one per knob. Eight pages:
 *   HOME  play and choose sounds; the four knobs are the chosen sound's four parameters
 *   SEQ   808-style: the sixteen white keys are the chosen sound's steps in the bar shown
 *   ARP   Euclidean: three knobs lay the chosen sound's hits over the bar shown
 *   ENV   one envelope for all sounds: attack, decay, RANDOM (where sustain would be), release
 *   LFO   one LFO; the chosen sound takes its own amount of it, to one of its parameters
 *   EDIT  the chosen key's engine and volume
 *   GLO   overall volume, polyphony, and the output stage: DRIVE and PUNCH
 *   FX    four controls for the selected effect, including that sound's effect amount
 * A sound is chosen by its key on any page but SEQ and ARP (there the black keys still choose). OCT- and OCT+ move
 * through four bars; the pattern is as long as the last bar that has a step in it. REC with PLAY records what is
 * played onto the steps.
 *
 * MIDI notes: a note-on for notes 29..55 strikes that key's sound at the note's velocity, choosing nothing and
 * turning no page; with REC and PLAY it is recorded as a played key is. Every hit the instrument makes itself
 * (a step or a played key) is listed as a note to send; a note that came in over MIDI is not sent back. */
#ifndef BB_INST_H
#define BB_INST_H
#include "bb_seq.h"
#include "bb_euclid.h"

/* Maximum live strikes queued before one audio turn. Keep the FM-1 layout. */
#ifndef BB_AUDITIONS
#define BB_AUDITIONS 6
#endif

enum { BB_PADS = BB_LANES, BB_KEYS = 27, BB_PARAMS = 4, BB_BARS = 4, BB_LOW_NOTE = 29,
       BB_TEMPO_MIN = 40, BB_TEMPO_MAX = 240, BB_NONE = 0xFF };
enum { BB_PAGE_HOME, BB_PAGE_SEQ, BB_PAGE_ARP, BB_PAGE_ENV, BB_PAGE_LFO, BB_PAGE_EDIT, BB_PAGE_GLO, BB_PAGE_FX, BB_PAGES };
/* The effects. Each sound has its own amount of each (bb_inst.fx[sound][...]); the four settings are the kit's. */
enum { BB_FX_DELAY, BB_FX_SPRING, BB_FX_DIST, BB_FX_PHASE, BB_FX };
enum { BB_FXSET_TIME, BB_FXSET_REPEAT, BB_FXSET_SIZE, BB_FXSET_RATE };
/* Each effect has a page of four: three settings shared by the kit and, last, MIX: how much of the CHOSEN SOUND goes
 * to it (fx[sound][effect]).   DELAY: Time, Length, Age, Mix    REVERB (the spring): Size, Depth, Space, Mix
 *                              DISTORTION: Clip, Sat., Age, Mix  PHASER: Rate, Depth, Fbk., Mix
 * Time, Length, Size and Rate are fx_set[]; the other eight are fx_more[]. */
enum { BB_FXM_DELAY_AGE, BB_FXM_SPRING_DEPTH, BB_FXM_SPRING_SPACE, BB_FXM_DIST_CLIP, BB_FXM_DIST_SAT, BB_FXM_DIST_AGE, BB_FXM_PHASE_DEPTH, BB_FXM_PHASE_FBK, BB_FXM };
enum { BB_PARAM_PITCH, BB_PARAM_DECAY, BB_PARAM_EMPHASIS, BB_PARAM_RANDOM };
enum { BB_ENV_ATTACK, BB_ENV_DECAY, BB_ENV_RANDOM, BB_ENV_RELEASE };
enum { BB_LFO_PITCH, BB_LFO_DECAY, BB_LFO_EMPHASIS, BB_LFO_LEVEL, BB_LFO_TARGETS,
       /* Build 120: and to one of the sound's MORE controls (below), the first to the fourth. Which of them a sound
        * has is its engine's (bb_inst_set_mores); one it has not does nothing. Struck, like DECAY: the control is where
        * the LFO is as the hit starts. */
       BB_LFO_MORE = BB_LFO_TARGETS, BB_LFO_ALL = BB_LFO_MORE + 4 };
enum { BB_SHAPE_TRIANGLE, BB_SHAPE_SQUARE, BB_SHAPE_RAMP, BB_SHAPE_RANDOM, BB_SHAPES };
enum { BB_BTN_PLAY, BB_BTN_REC, BB_BTN_HOME, BB_BTN_SEQ, BB_BTN_ARP, BB_BTN_ENV, BB_BTN_LFO, BB_BTN_EDIT, BB_BTN_GLO,
       BB_BTN_BAR_DOWN, BB_BTN_BAR_UP, BB_BTN_SEL, BB_BTN_FX, BB_BUTTONS };
enum { BB_MIDI_CLOCK = 1, BB_MIDI_START = 2, BB_MIDI_STOP = 4 };

typedef struct {
    uint16_t engine;                              /* stable index into the voice layer's catalogue (0..511) */
    uint8_t volume;                               /* 0..127 */
    uint8_t param[BB_PARAMS];                     /* the four, 0..127, 64 = the engine as designed */
    uint8_t lfo_amount, lfo_to;                   /* how much of the LFO this sound takes, and where */
    /* Build 111 (the SHRUB audit's second study): MORE, up to four further controls of the sound's own model, from its
     * circuit's expanded page (bb_engine_more): a kick's ATTACK and SWEEP, a tom's COLOR, a clap's SIZE and TAIL.
     * 0..127, 64 = the engine as designed. Set from the editor; the FM-1's four knobs and its screen do not show them.
     * They mean something only for the engine they were set on, so a new engine starts them again at 64. */
    uint8_t more[4];
    /* Build 126: FOLLOW, a second route. The follower is one envelope for the whole machine: every hit of the pattern
     * lifts it to how hard that hit was struck (an accent all the way) and it falls by half every half beat. A sound
     * takes it, in its own amount and to its own choice of the LFO's destinations, as each of its hits starts: so a
     * hat opens after the accented kick, a tom drops after a busy bar. -63..63; 0 none. */
    int8_t follow_amount; uint8_t follow_to;
} bb_pad;
enum { BB_MORE = 4 };
/* Build 127: a scene, one of two (A and B): what the machine's and every sound's continuous settings were when it was
 * kept. The two are the one machine's (bb_inst.c keeps them outside bb_inst: the FM-1's pool has no room for them).
 * BLEND on GLOBAL's second page moves everything between the two. Not in the saved set; the editor's Scenes
 * (Build 123) do the same from the page. A sound's four knobs and MORE blend only while it is the engine both hold. */
typedef struct {
    uint8_t drive, punch, lfo_rate, env[4], fx_set[4], fx_more[8];
    struct { uint16_t engine; uint8_t volume, param[4], more[4], lfo_amount, fx[4]; int8_t follow; } pad[BB_PADS];
} bb_scene;
/* A sound given another engine: its MORE are the new engine's, at the patch as written; an LFO that went to one of
 * the old engine's goes nowhere (PITCH, at no amount) until it is sent again. */
static inline void bb_pad_more_reset(bb_pad *p)
{
    for (unsigned i = 0; i < BB_MORE; i++) p->more[i] = 64;
    if (p->lfo_to >= BB_LFO_MORE) { p->lfo_to = BB_LFO_PITCH; p->lfo_amount = 0; }
    if (p->follow_to >= BB_LFO_MORE) { p->follow_to = BB_LFO_PITCH; p->follow_amount = 0; }
}
_Static_assert(BB_LFO_ALL == BB_LFO_MORE + BB_MORE, "one LFO destination for each MORE");

typedef struct {
    bb_pattern pattern;
#if BB1
    /* One sampled companion, following the current bar. Bit i is black drum key i.
     * Zero initialisation is silent. No second transport, hit list, or editor. */
    struct {
        uint16_t on[BB_STEPS], accent[BB_STEPS];
        uint16_t mute, fire;
        uint8_t kit, level, swing, muted, step;
    } second;
    /* Panel and one-shot audition only. These never enter the BB1S save. */
    uint8_t b_focus, b_row, home_down, scene_shown;
    uint8_t scene_defer, scene_want;               /* build 24: the board loads a scene in parts (bb_scene_part); scene_want is the scene + 1 */
    uint16_t b_preview;
#endif
    bb_pad pad[BB_PADS];
    uint8_t env[4];                               /* attack, decay, random, release: for every sound */
    uint8_t lfo_rate, lfo_shape;
    uint8_t drive, punch;                         /* the output stage: how hard it is driven; how much the hits are pushed forward */
    uint8_t volume, polyphony;                    /* overall level; how many sounds may ring at once (1..BB_PADS) */
    uint16_t engines;                             /* how many engines the voice layer offers (EDIT's range) */
    uint8_t page, selected, bar, bars;            /* bars: how many the pattern uses now (1..4) */
    uint8_t kit;                                  /* which kit was last called up on EDIT, 0.. */
    uint16_t groove;                              /* which factory groove was last called up, 1..; 0 if none (Build 84: past 255) */
    uint8_t fx[BB_PADS][BB_FX];                    /* how much of each sound goes to the delay, the spring, the distortion, the phaser: 0..127 */
    uint8_t swing;                                 /* 0..127: how late every second sixteenth is; 127 is half a step */
    uint8_t swing_grid;                            /* Build 137: 0 the sixteenths swing, 1 the eighths (SEQ, the third knob) */
    uint8_t glow;                                  /* Build 140: the printed buttons' low light: 0 off, 1 faint, 2 low, 3 as Build 129 (BLEND's fourth knob) */
    uint8_t usb_rec;                               /* Build 139: the unit's recording over USB is on, to be kept by SAVE. The board's: it sets this
                                                    * from what it started with before every SAVE, so a loaded set's own value is never kept */
    uint8_t quantize;                              /* Build 100, SEQ knob 2: 127 played steps on the grid (as before) .. 0 as played */
    uint8_t back;                                  /* the page REC was pressed on: where it returns to */
    uint8_t fx_set[BB_FX];                         /* TIME, REPEAT, SIZE, RATE */
    /* DRAFT (16 December, for Will): PUMP, a fifth layer of the FX page. PUMP how deep the bass drum presses the
     * rest down, REAL how long they take to come back, GOOD how long they are held down first; IT is the chosen
     * sound's share of it (a bass drum takes none). Build 131: it sounds (voice/bb_pads.c pump_now) and is kept with a set. */
    uint8_t pump[3], pump_it[BB_PADS];
    uint8_t fx_more[8];                            /* the rest of each effect's settings: see BB_FXM_... */
    /* Build 128: the set's patterns (core/bb_patterns.h). pat_now: the place of the one being played. pat_cue: 1 + the
     * place that takes over at the next bar line, or 0. pat_state: 0 nothing waiting; 1 the next one stands ready in the
     * spare pattern (pat_go: the bar line may take it); 2 taken: the spare now holds the one before (place pat_old,
     * its loop pat_old_loop), to be kept by bb_inst_service. pat_base: the tick the pattern being played began at. */
    uint8_t pat_now, pat_cue, pat_state, pat_go, pat_loop, pat_old, pat_old_loop, pat_want;   /* pat_want: 1 + the place asked for, till bb_inst_service */
    uint32_t pat_base;
    uint16_t pat_rev, pat_edit; /* kept revision and live pattern-bank edit revision; unrelated controls do not invalidate */
#if defined(BB_PATTERN_POOL) && BB_PATTERN_POOL && defined(BB_COMPACT_PLAYBACK) && BB_COMPACT_PLAYBACK
    uint16_t compact_revision;                  /* revision represented by the pinned compact playback view */
    uint8_t compact_slot, compact_ready;        /* ready is cleared before any foreground mutation or bar-boundary handoff */
#endif
    uint8_t scene_have, scene_at;                  /* Build 127: which of A (1) and B (2) are kept, and where BLEND stands between them, 0..100 */
    uint8_t glo_layer, glo_again, glo_turned;      /* GLOBAL shows its four (0) or BLEND, A, B (1): GLO again, let go without a knob turned, moves between them */
    uint8_t lfo_layer;                             /* Build 127: the LFO page shows the LFO (0) or FOLLOW (1); LFO again moves between them */
    uint8_t fx_layer;                              /* the FX page shows one effect at a time (BB_FX_DELAY ...); FX again moves to the next */
    uint16_t touched;                              /* counts every key, button and knob: an editor's change made before one of them is stale after it (core/bb_edit.c) */
    /* Build 43. PLAY held while it plays is the FILL: the chosen sound rolls in sixteenths for as long as it is held,
     * and steps marked for the fill play (bb_live.fill). A short press still stops. */
    uint8_t play_held, fill; uint32_t play_frames;
    uint8_t rec_held, rec_used, auto_mask, auto_val[3];   /* Build 56: REC held on Home; a knob was turned under it; which knobs; the values being written */
    uint8_t glo_held;                             /* Build 57: GLO is down: the four knobs are the tempo */
    uint8_t algo_turns;                           /* Build 52: counts ALGO's turns, so the screen names the kind and not the engine */
    uint8_t shelf_turns;                          /* Build 80: counts ALGO's turns on SEQ and ARP, so the screen names the shelf */
    uint32_t seq_frames; uint8_t clear_on;        /* Build 55: how long SEQ has been held; the clear screen is up (after three seconds) */
    uint8_t clear_knob, clear_n;                  /* Build 49: which knob is clearing (1..3, 0 none) and how many of sixteen spokes it has lit */
    uint8_t seq_held, cleared;                    /* Build 48: SEQ down: the first three knobs clear; which did, till it is let go */
    uint8_t solo_key; uint32_t solo_frames;        /* Build 46: SELECT + a black key held: 1 + the sound, and how long */
    /* One step back: the chosen sound's steps and every step's own values, as they were before the last white key
     * went down. SELECT + OCT- puts them back; the same again puts the change back. */
    struct { uint8_t have, pad; bb_lane lane; uint8_t lock[BB_LOCKS][BB_LOCK_PARAMS]; uint8_t lock_used[BB_LOCKS / 8]; uint8_t lanes_lock[BB_LANES][BB_STEPS]; } undo;
    uint8_t pinned;                               /* while it plays: OCT- or OCT+ was pressed, so the bar shown stays put and does not follow the one heard */
    uint8_t want_bars, sel;                       /* the count to take up at the next bar line; SEL held */
    uint8_t repeat;                               /* Build 100, the ratchet: the sound + 1 that SELECT + a held black key repeats, 0 none */
    uint8_t loop;                                 /* Build 82: a factory groove's own loop in steps (0: whole bars), until a hit past it */
    /* Build 86: fills (Bardet's breaks, linked to the groove last called up). Joe, 29 November: a fill
     * on cue (the next bar) and an auto fill that is turned on or off (Joe, 23:48: no ending on every stop). Not saved in a set;
     * no button yet (Will's to place: Builds 43-48 had a FILL he removed, 25 November) */
    uint8_t fill_snare;                           /* Build 127: the sound that takes the snare's part in a made fill */
    uint8_t fill_cue, fill_every, fill_next;     /* fill_every 0: auto fill off (the default) */
    uint16_t fill_now;                            /* the fill playing (1..; 0x8000 + shape: one made from the groove, Build 89), 0 none */
    /* Build 153, a study (off unless the editor turns it on; not on the panel, not saved): a fill that answers the player.
     * heard_now / heard_last: the steps of this bar and the last on which a sound was played by hand (a key or a MIDI
     * note; never the pattern's or a fill's own hits). At a fill's bar line, with `answer` on and the player heard in the
     * bar before, the fill is the pattern as written with the player's rhythm echoed in the half bar's steps they left
     * free; nine hits or more in that bar and there is no fill at all (the player is busy). Our own design; the idea
     * of keeping the player's phrase apart and answering in its gaps is LOCAL 1.0's (docs/research/local-1.0-...). */
    uint16_t heard_now, heard_last, answer_on; uint8_t answer;
    /* Build 154, a study (Joe, 24 December, after Shrub 2.71's review: "start it"): a scale for tuned percussion.
     * 0 off, else 1 + a BB_TUNED scale. A step with a pitch of its own is played at the nearest note of that scale,
     * counted in semitones from its sound's own PITCH (a sound's PITCH runs two octaves: 127 is 24 semitones). The
     * sound's own PITCH is the root and is never moved, the steps are not rewritten, and off they play as written.
     * Off unless the editor turns it on; not on the panel, not saved. */
    uint8_t tuned, tuned_key;                    /* Build 155: the key, 0 C .. 11 B, for engines whose own pitch is known */
    uint32_t heard_bar;                           /* the bar (of sixteen steps, from the start) heard_now is of */
    uint32_t fill_from, bars_heard;               /* the tick it started; bar lines passed since the start */
    /* Build 86: the generator (Joe, 30 November, 00:07: SELECT + PRESETS rolls a new groove). gen_from: the groove whose
     * style it rolls in (the groove last called up); gen_roll: which roll is on the steps, 0 the groove itself. Not saved:
     * the rolled steps are, as any pattern's */
    uint16_t gen_from, gen_roll;
    uint8_t running, recording, tempo;
    uint8_t held, held_was_on, held_edited;       /* SEQ: the step under a held white key */
    uint8_t e_hits, e_steps, e_rotate;            /* ARP: the figure's three knobs for the chosen sound */
    uint8_t due, midi, ext, ext_rebase, ext_discard; /* Start/Stop reset timing; Continue skips one interval but preserves rate */
    uint32_t tick, phase, ext_clocks, ext_frames, ext_phase_q8; /* external-clock period and phase use Q8 */
    bb_live live;
    bb_hit audition[BB_AUDITIONS]; uint8_t auditions;
    uint8_t audition_velocity[BB_AUDITIONS];                 /* beside audition[]: how hard each was struck, 1..127; 0 = a key, at the sound's own level */
    uint8_t audition_midi[BB_AUDITIONS];                     /* beside audition[]: not sent out as a MIDI note (it came in as one, or it is an editor's HEAR) */
    uint8_t played;                               /* how many of audition[] the last bb_inst_run handed out */
    uint8_t midi_notes_out;                       /* 1 (as it starts): hits are listed in out_note[] to be sent; 0: none are */
    uint8_t out_note[BB_LANES * 2 + BB_AUDITIONS], out_velocity[BB_LANES * 2 + BB_AUDITIONS], out_notes;   /* the notes of the last bb_inst_run */
#if BB1
    /* BB1 3.0: the bass line's generator on the panel. With the bass chosen (off SEQ and ARP), ALGO is the line's
     * shape and PRESETS the roll: each click another line; back at 0, the line that was there before the first. */
    uint8_t bass_roll, bass_shape, bass_scale, bass_busy;
    uint32_t bass_sum;                           /* the line as the roll wrote it: a line since changed by hand is the player's, and kept */
    bb_lane bass_kept; uint8_t bass_kept_lock[BB_STEPS][BB_LOCK_PARAMS];
#endif
} bb_inst;

/* engine_for(note) gives each key's default engine: the voice layer knows what it can make. */
void bb_inst_init(bb_inst *m, unsigned engines, unsigned (*engine_for)(unsigned midi_note));
int bb_key_white(unsigned key);                   /* 0..15, or -1 */
int bb_key_black(unsigned key);                   /* 0..10, or -1 */
static inline unsigned bb_key_note(unsigned key) { return BB_LOW_NOTE + key; }
/* The keyboard does the same thing on every page (Will, 24 November): the eleven black keys are the eleven sounds,
 * the sixteen white keys are the chosen sound's sixteen steps. A sound is one of the 27 a kit holds, the one the
 * General MIDI layout calls: bass drum, snare, rim, clap, closed hat, open hat, low, mid and high tom, crash, ride.
 * A kit has those eleven sounds and no others (Joe, 24 November): a MIDI note or a factory groove's step for any of
 * the other sixteen places goes to the nearest of the eleven (bb_pad_sound_for). */
enum { BB_SOUNDS = 11 };
unsigned bb_sound_pad(unsigned sound);             /* which of the 27 the black key `sound` (0 = leftmost) plays */
int bb_pad_sound(unsigned pad);                    /* and back: -1 if that one is not on a black key */
#if BB1
void bb_pad_bass_defaults(bb_pad *p);           /* BB1 3.0: Dillo's lane as it starts; a kit leaves it be */
#endif
unsigned bb_pad_sound_for(unsigned pad);           /* the one of the eleven nearest in kind to any of the 27, as a pad */
unsigned bb_sound_key(unsigned sound);             /* the key itself */
int bb_inst_locking(const bb_inst *m);             /* a step is held on HOME, where the four knobs set that hit's values */
int bb_inst_locks(const bb_inst *m, unsigned knob); /* this knob, now, sets the held step alone; which of the step's own values it is, or -1 */
unsigned bb_inst_hit_fx(const bb_inst *m, const bb_hit *h, unsigned effect);   /* how much of this hit goes to the effect, 0..127: its own, or its sound's */
void bb_inst_set_kit_was(unsigned (*now)(unsigned was));   /* a kit's number as sets kept before Build 27 knew it -> its number now */
unsigned bb_inst_kit_was(unsigned was);
void bb_inst_key(bb_inst *m, unsigned key, int down);
void bb_inst_select(bb_inst *m, unsigned pad);    /* choose a sound (0..BB_PADS-1) without striking it */
/* A MIDI note-on: notes 29..55 strike their key's sound at this velocity (1..127). The chosen sound and the page
 * stay as they are. Other notes, and velocity 0, do nothing. */
void bb_inst_note(bb_inst *m, unsigned note, unsigned velocity);
/* Step `step` of sound `pad` struck once now, as the sequencer strikes it: its accent and its own values (locks), not
 * its odds, roll or flam. A sound heard, not the set: nothing is recorded. A step that is not on is heard as its
 * sound stands (no accent, nothing of its own), as its key would strike it. 0 if pad or step is out of range or six
 * hits already wait. */
int bb_inst_hear_step(bb_inst *m, unsigned pad, unsigned step);
/* Build 128: play the pattern in place 0..7 of the set: from the next bar line while it plays, at once while it does
 * not. A place never used starts as a copy of the one playing. Only asks: bb_inst_service does it (and keeps the
 * pattern just left), in the foreground, each time round the main loop and before a save. With no room in the bank
 * to keep the one playing, it stays on that one. */
int bb_inst_pattern(bb_inst *m, unsigned place);
void bb_inst_service(bb_inst *m);
int bb_inst_pattern_light(const bb_inst *m, unsigned white);   /* SELECT held on HOME: 1 lit, 2 quarter light, 0 dark; -1 not now */
static inline uint32_t bb_inst_pos(const bb_inst *m) { return m->tick - m->pat_base; }   /* ticks since the pattern being played began */
#if BB1
/* Older scenes/sets may keep a larger raw value. Display and adjust the timing actually
 * playing; keep the stored byte intact until the player turns the swing knob. */
static inline unsigned bb_inst_second_swing(const bb_inst *m)
{
    return m->second.swing > BB_SWING ? BB_SWING : m->second.swing;
}
#endif
unsigned bb_inst_pattern_now(const bb_inst *m);          /* 0..7 */
unsigned bb_inst_pattern_cued(const bb_inst *m);         /* 1 + the place waiting for the bar line, or 0 */
unsigned bb_inst_pattern_used(const bb_inst *m);         /* a bit for each place that holds a pattern (the one playing always) */
void bb_inst_scene_keep(bb_inst *m, unsigned which);   /* Build 127: 0 A, 1 B */
void bb_inst_blend(bb_inst *m, unsigned at);              /* 0 (A) .. 100 (B) */
void bb_inst_button(bb_inst *m, unsigned button, int down);
int bb_inst_muted(const bb_inst *m, unsigned pad);   /* SELECT + a black key: that sound is silent and its lane keeps time */
int bb_inst_filling(const bb_inst *m);
int bb_inst_automating(const bb_inst *m);          /* REC held on Home while it plays: knob turns are written onto the steps */
void bb_inst_knob_speed(unsigned times);           /* 1..6: how much further a click of a 0..100 knob goes, for the next turn (the board times the turns) */
int bb_inst_tempo_held(const bb_inst *m);          /* GLO held: the knobs set the tempo, and the screen shows it */
int bb_inst_clearing(const bb_inst *m);               /* SEQ is held: the knobs are BAR, SOUND, ALL */
unsigned bb_inst_clear_spokes(const bb_inst *m);   /* 0..16 lit; at 16 the clear has happened */
unsigned bb_inst_clear_knob(const bb_inst *m);     /* 1 Bar, 2 Sound, 3 All; 0 none turned yet */
int bb_inst_euclid_glow(const bb_inst *m, unsigned white);   /* Build 132: on EUCLID, white key `white` is where the figure adds a hit */
int bb_inst_beat_glow(const bb_inst *m, unsigned white);
int bb_inst_solo(const bb_inst *m);                   /* a sound is being heard alone */
uint8_t bb_decay_was(uint8_t old);                    /* a sound's DECAY, and RELEASE, from a kit or a set made before Build 48 */
uint8_t bb_release_was(uint8_t old);
void bb_inst_fx_global(bb_inst *m, unsigned from);    /* every sound takes the effect amounts sound `from` has */
void bb_inst_steps_edited(bb_inst *m);              /* steps were placed or cleared from outside the keys: the bars follow, as they do for a key */
void bb_inst_knob(bb_inst *m, unsigned knob, int clicks);       /* KNOB 1-4: whatever the page gives them */
/* The factory grooves (data/factory-patterns-gm27.txt). Calling one up replaces every step of the pattern; the
 * sounds and their settings stay. */
/* PRESETS calls up a preset of what the page is about: a kit (a whole set of 27 sounds with their settings, kept
 * by the sound layer, voice/bb_pads.c, which registers them here) on the sound pages; a factory groove on SEQ and
 * ARP. A kit replaces every key's engine and settings and leaves the pattern; a groove does the reverse.
 * ALGO chooses the engine of the chosen key from any page. */
void bb_inst_preset(bb_inst *m, int clicks);
void bb_inst_algo(bb_inst *m, int clicks);
/* What kind of drum an engine is (the sound layer knows; optional). With it, ALGO on a sound steps through the
 * engines of that kind only: the same drum from the next machine, never a snare where a kick was. */
enum { BB_ENGINE_RETIRED = 0xFF };                 /* a kind no list offers (core/bb_inst.c listed) */
void bb_inst_set_kinds(unsigned (*kind)(unsigned engine));
/* How many MORE controls an engine has, 0..BB_MORE (the sound layer knows; optional). With it the LFO page's fourth
 * knob goes on past LEVEL through them, and the editor may send the LFO to one; without it, neither. */
void bb_inst_set_mores(unsigned (*count)(unsigned engine));
unsigned bb_inst_mores(unsigned engine);
void bb_inst_lfo_tidy(bb_inst *m);                 /* Build 122: an LFO sent to a MORE the engine has not: back to PITCH, no amount */
void bb_inst_set_kits(unsigned count, void (*apply)(bb_inst *m, unsigned kit), const char *(*name)(unsigned kit), const char *(*family)(unsigned kit));
#if BB1
/* BB1 3.0: which roll the bass line is (0: the player's own line, or a roll since changed by hand) */
unsigned bb_inst_bass_rolled(const bb_inst *m);
/* the bass line rolled to order (a scene): that roll, in that shape, scale and busyness; roll 0 leaves the line alone */
void bb_inst_bass_line(bb_inst *m, unsigned roll, unsigned shape, unsigned scale, unsigned busy);
void bb_inst_bass_unroll(bb_inst *m);              /* a rolled line: back to the line that was there (one changed by hand is left) */
#endif
unsigned bb_inst_kit_count(void);
const char *bb_inst_kit_text(unsigned kit, int family);   /* a kit's name, or its family's; 0 past the last */
int bb_inst_kit(bb_inst *m, unsigned kit);                /* calls that kit up, as PRESETS does; 0 if there is none */
unsigned bb_inst_groove_count(void);                      /* bb_inst_groove takes 1..this */
const char *bb_inst_kit_name(const bb_inst *m);
const char *bb_inst_kit_family(const bb_inst *m);   /* STUDIO, ROOTS, CLASSIC or FUTURE */
unsigned bb_factory_count(void);
const char *bb_factory_name(unsigned groove);     /* groove 1.. */
unsigned bb_factory_shelf(unsigned groove);       /* its shelf, 0..: on SEQ and ARP ALGO steps shelves, PRESETS within one */
const char *bb_factory_shelf_name(unsigned shelf);  /* in Will's lettering: CORE, SONGS, LAB, CR-8000 ... */
void bb_inst_groove(bb_inst *m, unsigned groove);
unsigned bb_factory_hits(unsigned groove);         /* how many steps the groove was written with, over all 27 sounds */
/* Build 86: the pattern generator. A new four-bar groove in the style of `from` (a factory groove, 1..): one of the
 * style's own grooves is the frame (which sounds play and how many hits each); the hits are placed by the style's
 * odds; bar four is a small change or one of the style's breaks; it is never within 0.25 (Jaccard, bar one) of a
 * factory groove. `loose` 0..100: 0 keeps to the style's habits, 100 wanders. The same from, loose and roll give the
 * same groove, in the groove's meter (4/4, triplets, 3/4). Returns 0 (nothing written) for a groove with no style.
 * on and accent are per key; only the eleven sound keys are written. */
enum { BB_GEN_LOOSE = 50 };                       /* until Will places a control: the middle */
int bb_gen_roll(unsigned from, unsigned loose, unsigned roll, uint64_t on[BB_PADS], uint64_t accent[BB_PADS]);
const char *bb_gen_style(unsigned groove);        /* its style's name, for the tools ("" none); never on the screen */
int bb_inst_rolls(const bb_inst *m);              /* PRESETS now rolls: SELECT held, on SEQ or ARP */
void bb_inst_roll(bb_inst *m, int clicks);        /* SELECT + PRESETS on SEQ and ARP: the next roll (or back; 0 is the groove) */
/* the same in three: which roll (0: back to the groove; returns 0 for nothing to do), bb_gen_roll, then onto the steps */
int bb_inst_roll_plan(const bb_inst *m, int clicks, unsigned *from, unsigned *roll);
void bb_inst_roll_take(bb_inst *m, unsigned from, unsigned roll, const uint64_t on[BB_PADS], const uint64_t accent[BB_PADS]);
enum { BB_TUNED_SEMITONES, BB_TUNED_MAJOR, BB_TUNED_MINOR, BB_TUNED_MINOR_PENTA, BB_TUNED_MAJOR_PENTA, BB_TUNED_DORIAN, BB_TUNED_PHRYGIAN, BB_TUNED_SCALES };
void bb_inst_tuned(bb_inst *m, unsigned scale, unsigned key);  /* Build 154: 0 off, 1..BB_TUNED_SCALES; Build 155: the key 0..11 (12 or more: as it was) */
void bb_inst_tuning(const uint8_t *table, unsigned engines);   /* Build 155: each engine's own pitch (voice/bb_tuning.inc), given by the voice layer */
int bb_inst_hit_cents(const bb_inst *m, const bb_hit *h);      /* Build 155: what bb_inst_hit_pitch's step leaves over, -10..10 cents */
/* `value` (a PITCH, 0..127) at the nearest note of the scale from `base`; a tie goes to the note nearer the base */
unsigned bb_inst_pitch_snap(unsigned scale, unsigned base, unsigned value);
unsigned bb_inst_hit_pitch(const bb_inst *m, const bb_hit *h);   /* the hit's PITCH as it is played: its own, in the scale if one is on */
unsigned bb_inst_slide_pitch(const bb_inst *m, const bb_hit *h); /* where a sliding hit's pitch goes to, likewise */
void bb_inst_heard(bb_inst *m);                               /* a hit played by hand that did not come through bb_inst_note (a panel that sounds its own) */
int bb_inst_answer_ready(const bb_inst *m);                   /* 1 if a fill cued now would be an answer: on, a groove it can answer, and one to eight hits by hand this bar */
void bb_inst_answer(bb_inst *m, unsigned on);                  /* Build 153: the answering fill, on or off */
void bb_inst_fill_cue(bb_inst *m);                             /* Build 86: the groove's next fill at the next bar line */
void bb_inst_fill_auto(bb_inst *m, unsigned every);            /* a fill every N bars (the last of each N); 0 off */
unsigned bb_factory_fills(unsigned groove, unsigned *first);   /* Build 85: its fills (Bardet's breaks), first (1..) and how many */
/* Build 88: the fills SELECT + PLAY and auto fill take for a groove: its own breaks, or else its style's (in its
 * meter); none for a song groove. bb_groove_fill gives the k-th (round and round), 0 if it has none. */
unsigned bb_groove_fill_count(unsigned groove);
unsigned bb_groove_fill(unsigned groove, unsigned k);
/* Build 89: a 4/4 pattern with neither (CORE, LAB, one's own; not a song) gets a fill made from it: the bar as written,
 * then snare and toms from a step on. m->fill_now has MADE_FILL (0x8000) set for one; this is the step it starts on. */
unsigned bb_made_fill_start(unsigned fill);
unsigned bb_factory_endings(unsigned *first);                  /* the endings, the whole machine's */
unsigned bb_factory_fill_count(void);
const char *bb_factory_fill_name(unsigned fill);               /* its title in the book, for the tools */
int bb_factory_fill_steps(unsigned fill, unsigned sound, uint64_t *on, uint64_t *accent, unsigned *length, unsigned *rate);
void bb_inst_tempo(bb_inst *m, int clicks);                     /* SELECT */
/* The four knobs of the page shown: a short name ("" = none) and the number to show for it. */
const char *bb_inst_knob_name(const bb_inst *m, unsigned knob, const char *const param_names[BB_PARAMS]);
unsigned bb_inst_knob_value(const bb_inst *m, unsigned knob);
unsigned bb_inst_knob_max(const bb_inst *m, unsigned knob);
const char *bb_inst_knob_text(const bb_inst *m, unsigned knob);   /* what to show in place of the number, or 0: a cycle such as 1:4 */
const char *bb_inst_page_name(const bb_inst *m);
/* TIME as it is read: "1/32", "1/16T", "1/16", "1/8T", "1/8", "3/16", "1/4", "3/8"; and as a count of 1/96 notes */
void bb_inst_fx_defaults(bb_inst *m);              /* every effect setting as the instrument starts (the amounts are left) */
unsigned bb_fx_time_of_division(unsigned division);   /* a TIME as sets before Build 17 kept it, as one of today */
unsigned bb_shown(unsigned kept);                     /* a setting as the screen reads it, 0..100, from the 0..127 it is kept as */
unsigned bb_kept(unsigned shown);
/* The value a hit plays with: its own where a held step gave it one, else the sound's. */
unsigned bb_inst_hit_param(const bb_inst *m, const bb_hit *h, unsigned param);
/* How hard a hit from the last bb_inst_run was struck: 1..127 for a MIDI note, 0 for every other hit (its own level). */
unsigned bb_inst_hit_velocity(const bb_inst *m, const bb_hit *h);

void bb_inst_ext_start(bb_inst *m);
void bb_inst_ext_stop(bb_inst *m);
void bb_inst_ext_continue(bb_inst *m);
void bb_inst_ext_position(bb_inst *m, unsigned beats);     /* MIDI Song Position Pointer, in sixteenths (Build 99) */
void bb_inst_ext_clock(bb_inst *m, uint32_t frames_since_last);
/* Audio side: returns the frames to render before more hits are due and fills `out` with those that sound now.
 * out_note[] and out_velocity[] then hold out_notes notes to send for them, on MIDI channel 10: velocity 100, or
 * 127 for an accent. */
unsigned bb_inst_run(bb_inst *m, unsigned frames, unsigned rate_hz, bb_hit out[BB_LANES * 2 + BB_AUDITIONS], unsigned *hits);
#endif
