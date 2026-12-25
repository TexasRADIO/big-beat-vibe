/* SPDX-License-Identifier: GPL-3.0-only */
/* BB-07 The Big Beat: what an editor may ask the instrument, with no hardware in it (the same on the unit, in the
 * browser and in the host tests). docs/research/EDITOR-PLAN-20261202.md.
 *
 * A message is one SysEx frame; here it is the frame WITHOUT its F0 and F7, every byte below 128:
 *     7D 42 37  version  command  payload...
 * and the answer is the same with 0x40 added to the command, or BB_EDIT_NAK with the command and a reason.
 * Nothing the editor sends is trusted: length, version, command and every value are checked here (shared foundation
 * F11: the browser refusing bad input is not enough). Commands 1 to 6 only READ. The ones that change the instrument (SET, STEP, PLAY, CHOOSE: the
 * first draft of the two-way part, 3 December) are refused unless the caller has allowed them (bb_edit.writes), and
 * nothing here writes flash. Each change accepted adds one to the revision LIVE carries.
 *
 * The whole set is 8,153 bytes and a frame holds far less, so it is read as a SNAPSHOT (Codex's review, 2 December):
 * SNAP packs the set once into the caller's buffer and gives its number, length and CRC; READ then asks for pieces
 * by number and offset. A piece of an older snapshot is refused as stale, so two reads can never be mixed. */
#ifndef BB_EDIT_H
#define BB_EDIT_H
#include "bb_inst.h"

/* BB1 HELLO appends product/form after the unchanged 17-byte prefix. BB-07 replies stay unchanged.
 * A BB1-aware client must retain the complete snapshot, including its BB1S extension. */
enum { BB_EDIT_PRODUCT_BB1 = 1, BB_EDIT_BB1_FORM = 1 };
enum { BB_EDIT_VERSION = 1, BB_EDIT_HEAD = 5, BB_EDIT_FRAME_MAX = 160, BB_EDIT_PIECE = 112,   /* bytes of the set in one READ: 128 on the wire */
       BB_EDIT_REPLY_MAX = BB_EDIT_HEAD + 8 + (BB_EDIT_PIECE * 8 + 6) / 7 };
enum { BB_EDIT_HELLO = 1, BB_EDIT_LIVE = 2, BB_EDIT_SNAP = 3, BB_EDIT_READ = 4, BB_EDIT_DESCRIBE = 5, BB_EDIT_GET = 6,
       BB_EDIT_SET = 7, BB_EDIT_STEPS = 8, BB_EDIT_STEP = 9, BB_EDIT_PLAY = 10, BB_EDIT_CHOOSE = 11, BB_EDIT_SOUNDS = 12, BB_EDIT_ENGINE = 13,
       BB_EDIT_KIT = 14, BB_EDIT_GROOVE = 15, BB_EDIT_KIT_TEXT = 16, BB_EDIT_COUNTS = 17, BB_EDIT_WRITE = 18, BB_EDIT_LOAD = 19, BB_EDIT_STEP_GET = 20, BB_EDIT_STEP_SET = 21, BB_EDIT_KNOB = 22, BB_EDIT_GROOVE_TEXT = 23,
       BB_EDIT_HEAR = 24,   /* HEAR sound step -> sound step: that step struck once as the sequencer would (accent, its own values; a step that is not on: the sound as it stands, as its key strikes it); heard only, no MIDI note out; not the set; stopped only (BUSY while running) */
       BB_EDIT_ROOM = 25,   /* ROOM -> how long the set would be kept compact (3), the most a set may be (3), and 1 if a save now keeps every step's velocity exactly, 0 if the set is too full for that and they would be kept as the nearest strengths (Build 122; a build before it answers BAD_COMMAND) */
       BB_EDIT_REC = 26,    /* REC 0|1 -> 0|1: recording switched as the REC key switches it (the unit goes to its SEQ page and back, as with the key); not the set (Build 149; a build before it answers BAD_COMMAND) */
       BB_EDIT_VIEW = 27,   /* VIEW -> what the screen shows that is neither the set nor in LIVE (bb_edit_view below): the layers, a held
                             * step, the held buttons, the clear screen, the position in ticks. Read only. (Build 151; a build
                             * before it answers BAD_COMMAND.) docs/research/MIRROR-VIEW-DESIGN-20261222.md */
       BB_EDIT_B_STEP = 29, /* BB1 only. The second machine's rhythm, as its panel writes it: B_STEP revision(2) step(1, 0..63) row(1, 0..9)
                             * state(1: 0 off, 1 on, 2 accented) -> step row state revision(2) */
       BB_EDIT_B_BAR = 30,  /* BB1 only. B_BAR bar(1) row(1) -> bar row level muted, the bar's sixteen states, then the swing (build 30) */
       BB_EDIT_B_SET = 31,  /* BB1 only. B_SET revision(2) which(1: 0 level 0..127, 1 muted 0..1, 2 swing 0..BB_SWING) value(1) -> which value revision(2) */
       BB_EDIT_BASS = 32,   /* BB1 only. The bass's generated line. BASS revision(2) roll(2, 0..255: 0 the line that was there) shape(1)
                             * scale(1) busy(1, 0..127) -> roll(2, 0 when the line is the player's own) shape scale busy revision(2).
                             * BASS alone (no body) reads the same five with the revision. */
       BB_EDIT_ROTATE = 35, /* Build 155. ROTATE revision(2) sound way -> sound way revision(2): that sound's steps, with all they hold, moved one step later (way 1) or earlier (0) round its length. The set. */
       BB_EDIT_TUNED = 34,  /* Build 154. TUNED 0 | 1..scales [key 0..11, Build 155] -> scale, scales, key (Build 155; 154 answers two): the scale for tuned percussion (bb_inst.h), off or which; TUNED 127 reads it. Not the set. */
       BB_EDIT_ANSWER = 33, /* Build 153. ANSWER 0|1 -> 0|1: the fill that answers the player, off or on; ANSWER 2 reads it. Not the set. */
       BB_EDIT_SCENE = 28,  /* BB1 only (The Big Beat answers BAD_COMMAND). SCENE revision(2) scene(2) -> scene(2) revision(2): that
                             * scene called, as HOME held and its white key call it. */
       BB_EDIT_NAK = 0x7F };
/* What can be named (Duke's editor survey, 2 December: one list, made here, that the editor draws its labels, ranges
 * and units from, so they cannot drift from the firmware). A number once given is never given to anything else and
 * never changes meaning: add at the end of its group. 1..63 are the whole machine's; 64.. are a sound's own and take
 * the sound's number 0..BB_PADS-1 (which of those the eleven black keys play is what SOUNDS answers). */
enum { BB_EP_TEMPO = 1, BB_EP_SWING, BB_EP_DRIVE, BB_EP_PUNCH, BB_EP_VOLUME, BB_EP_VOICES, BB_EP_LFO_RATE, BB_EP_LFO_SHAPE,
       BB_EP_ATTACK, BB_EP_DECAY, BB_EP_RANDOM, BB_EP_RELEASE, BB_EP_QUANTIZE, BB_EP_BARS,
       BB_EP_FX_TIME, BB_EP_FX_REPEAT, BB_EP_FX_SIZE, BB_EP_FX_RATE, BB_EP_FX_MORE,   /* ..+7: the eight further effect settings, in BB_FXM order */
       /* Build 128: the set's patterns. PATTERN: the place 1..8 being played (the one waiting for the bar line, while one
        * waits); set, it is asked for. PATTERNS: a bit for each place that holds a pattern; read only. */
       BB_EP_PATTERN = 27, BB_EP_PATTERNS = 28, BB_EP_PATTERNS_HI = 29,
       BB_EP_SOUND = 64,
       BB_EP_ENGINE = BB_EP_SOUND, BB_EP_LEVEL, BB_EP_KNOB1, BB_EP_KNOB2, BB_EP_KNOB3, BB_EP_KNOB4, BB_EP_LFO_AMOUNT, BB_EP_LFO_TO,
       BB_EP_MIX_DELAY, BB_EP_MIX_SPRING, BB_EP_MIX_DIST, BB_EP_MIX_PHASE, BB_EP_MUTE, BB_EP_LENGTH, BB_EP_RATE,
       BB_EP_MORE1, BB_EP_MORE2, BB_EP_MORE3, BB_EP_MORE4,
       BB_EP_FOLLOW_AMOUNT, BB_EP_FOLLOW_TO };   /* Build 126: FOLLOW, the second route: 1..127, 64 none; and where, as LFO TO */   /* Build 111: MORE, the sound's model's further controls; ENGINE n 3..6 names them */
enum { BB_EK_NUMBER, BB_EK_CHOICE, BB_EK_SWITCH };                 /* a value's kind */
enum { BB_EU_NONE, BB_EU_BPM, BB_EU_STEPS, BB_EU_BARS, BB_EU_SOUNDS, BB_EU_ENGINE };   /* its unit */
/* def: the value a fresh instrument has before any kit is called up (tests/test_edit.c holds it to bb_inst_init), or
 * BB_ED_KIT for a sound's engine and four knobs, which are always the kit's. A kit may set others too (a level, a
 * mix, the envelope). DESCRIBE sends it after the name, behind a 0. */
enum { BB_ED_KIT = 16383 };
typedef struct { uint8_t id, kind, unit; uint16_t min, max; const char *name; uint16_t def; } bb_edit_param;   /* max 0 for ENGINE: the last engine */
/* VIEW's payload, BB_EDIT_VIEW_BYTES seven-bit bytes, as the design's table has them. Bytes 13..24 (the knobs as they
 * turn, the hits) are kept for what is not built yet: 0. 27..28 and 32..33: bb_store_sum, low 14 bits and high
 * (Build 152). 30..31 are BB1's (0 on The Big Beat). */
enum { BB_EDIT_VIEW_BYTES = 34, BB_EDIT_VIEW_151 = 30 };   /* Build 151 answered 30, laid out otherwise, with the chosen sound
                                                            * in four bits (wrong past the sixteenth): not drawn from */
unsigned bb_edit_view(const bb_inst *m, unsigned number, uint8_t *out);
unsigned bb_edit_params(void);
const bb_edit_param *bb_edit_param_at(unsigned index);
/* A choice's or a switch's words, in order, separated by | (G122 item 7: one list, so the editor, the manual and any
 * controller name a choice as the instrument does); 0 for a number. DESCRIBE sends them after the default. */
const char *bb_edit_words(unsigned id);
/* A named value now, or -1 if there is no such thing (an unknown number, a sound past the last, a sound given to a
 * value of the whole machine's). RATE is 0..4: twice, triplet, plain, dotted, half. */
int bb_edit_value(const bb_inst *m, unsigned id, unsigned sound);
/* Sets a named value: 1 if it was inside its range and taken, 0 if not (and nothing is changed). */
int bb_edit_set(bb_inst *m, unsigned id, unsigned sound, unsigned value);
/* SET revision(2) id sound value(2) -> id sound value(2) revision(2).   STEPS sound bar -> sixteen steps' flags.
 * STEP revision(2) sound step flags -> sound step flags revision(2).   A SET or STEP made against an older revision
 * is refused: NAK command STALE revision(2), nothing changed. BARS and LENGTH are read only: they follow the steps.
 * PLAY 0|1.   CHOOSE sound -> the sound chosen (as a black key does).   SOUNDS -> the eleven.   ENGINE n(2) which -> text:
 * 0 its name, 1 its machine, 2 its third knob's name, 3..6 the name of MORE 1..4 (Build 111; empty: that one does nothing). */
/* KIT revision(2) kit(2) and GROOVE revision(2) groove(2, from 1): called up as PRESETS does -> the number, revision(2).
 * KIT_TEXT kit(2) which -> its name (0) or its family's (1).   COUNTS -> kits(2) grooves(2).
 * GROOVE_TEXT groove(2, from 1) which -> its name (0) or its shelf's (1), and its shelf's number.
 * A whole set from a file: WRITE at(3) n data (7-bit packed, as READ gives it), pieces in order from 0; then
 * LOAD revision(2) bytes(3) crc32(5). The set is taken only if every byte arrived, the CRC holds, it is a set this
 * build reads and every field is in range, and it is not playing (BUSY): otherwise nothing is changed. The pieces
 * gather in the snapshot's buffer, so a snapshot read before is stale after. */
/* KNOB page layer knob clicks(+64) step(+1, or 0 for none): one of a page's four knobs turned, with that step of the
 * chosen sound held if one is given (Home: the step's own values; Seq: its roll, odds and nudge), exactly as on the unit (the page's own rules:
 * Euclid's figure, a held step, an effect's layer), whatever page the unit is showing. Relative, like a hand on the
 * panel, so it carries no revision and moves it on. -> page layer knob.
 * A step's own: STEP_GET sound step -> sound step flags nudge(+11) condition(2) and four values(2 each): its own
 * level, pitch, decay and tone, 0..127, or 128 for "as its sound". STEP_SET revision(2) sound step what value(2):
 * what 0..3 those four (128 gives it back to its sound), 4 the nudge 0..22 (11 is on the grid), 5 the roll 0..3
 * (1 to 4 hits), 6 the condition: 0 always, 1..31 a chance in 32, 32 first pass, 33 fill, 34 not fill, 35 last,
 * 64 + (a-1)*8 + (b-2) pass a of every b (1 <= a <= b, 2 <= b <= 8; Build 106: until then a cycle could not be set,
 * and one with a 5..8 read as 36). STEP_GET reads the condition the same way.
 * Build 117: what 7 is how hard the step is struck, 0 normal, 1 soft, 2 ghost (an accent is still a flag, and is heard
 * over it); STEP_GET answers it in one more byte after the four values. A build before 117 answers BAD_RANGE to
 * what 7 and sends no such byte: the editor then shows every step as normal. In a row of flags (seven bits) bit 6 is
 * set for a soft or a ghost step.
 * Build 120: what 8..11 is the step's own share of each of the four effects, 0..14 (none to all), or 15 for "as its
 * sound"; STEP_GET answers the four in four more bytes after the strike. A build before 120 answers BAD_RANGE and
 * sends no such bytes: the editor then does not offer them.
 * Build 121: what 12 is the step's exact velocity, 1..127, or 0 for none (its strength stands); a velocity also sets
 * the nearest strength, and choosing a strength (what 7) takes the velocity away. BAD_RANGE for a step that is not on.
 * STEP_GET answers it in one more byte after the four effects. A build before 121 answers BAD_RANGE and sends none.
 * Build 124: what 13 is whether the step slides (0 or 1): its sound's pitch moves to the pitch of the lane's next step
 * that is on. BAD_RANGE for a step that is not on. STEP_GET answers it in one more byte after the velocity. A build
 * before 124 answers BAD_RANGE and sends none.
 * BUSY if every one of the pattern's 128 places for a step's own values is taken. */
enum { BB_ES_LEVEL, BB_ES_PITCH, BB_ES_DECAY, BB_ES_TONE, BB_ES_NUDGE, BB_ES_ROLL, BB_ES_CONDITION, BB_ES_STRIKE,
       BB_ES_FX, BB_ES_VELOCITY = BB_ES_FX + 4, BB_ES_SLIDE /* Build 124: 0 or 1; the step must be on */, BB_ES_COUNT };   /* Build 120: +0..3 the step's own share of the delay, spring, distortion and phaser */
enum { BB_EDIT_BAD_LENGTH = 1, BB_EDIT_BAD_COMMAND = 2, BB_EDIT_BAD_VERSION = 3, BB_EDIT_BAD_RANGE = 4,
       BB_EDIT_STALE = 5, BB_EDIT_BUSY = 6, BB_EDIT_READ_ONLY = 7 };

typedef struct {
    uint8_t *image; unsigned cap;       /* where a snapshot is kept; 0 if the caller has none to lend (answers BUSY) */
    unsigned bytes; uint32_t crc;
    unsigned put;                       /* bytes of a set being sent in that have arrived, in order */
    void (*hold)(int on);               /* if set: called with 1 before the set is packed and 0 after, and around nothing
                                         * else, so a board can keep its audio side from writing the pattern meanwhile */
    int (*still)(int on);               /* if set, SNAP uses this and not hold: called with 1 to wait for a moment when
                                         * nothing else will touch the set, then with 0 after the pack: 1 if nothing did,
                                         * 0 if something may have (the pack is made again, three times at most, then BUSY).
                                         * A board packs between two audio blocks this way and never holds the audio off:
                                         * held, the pack cost 1.4 ms of a 5.8 ms block on the unit (B-928, 3 December) */
    uint16_t snap, build, revision;
    uint8_t views;                                 /* VIEW's own number: one more each answer, 0..127 */
    uint8_t piece;                      /* the most of the set one READ may ask for: BB_EDIT_PIECE unless the caller sets less.
                                         * A board sets 24, so that no answer is longer than 44 bytes on the wire: the pinned
                                         * USB layer loses longer frames when another follows (board/bench.inc) */
    uint8_t writes;                     /* 1: SET, STEP, PLAY and CHOOSE are allowed (the browser; not yet a unit) */
    uint8_t audition;                   /* 1: HEAR is allowed; transient only, never changes the saved set */
    const char *(*engine_text)(unsigned engine, unsigned which);   /* 0 its name, 1 its machine, 2 its third knob's name, 3..6 MORE 1..4's ("" for none); or none */               /* the snapshot's number, 1..16383, 0 none yet; the build number for HELLO */
} bb_edit;

void bb_edit_init(bb_edit *e, uint8_t *image, unsigned cap, unsigned build);
/* 1 if the frame is the editor's (so no one else should take it). */
int bb_edit_mine(const uint8_t *frame, unsigned n);
/* Answers one frame into `out` (BB_EDIT_REPLY_MAX at least): the answer's length, without F0 and F7. Always
 * answers a frame that is the editor's, if only with a NAK; 0 for one that is not. */
unsigned bb_edit_frame(bb_edit *e, bb_inst *m, const uint8_t *frame, unsigned n, uint8_t *out, unsigned cap);
/* The caller needs the buffer back (SAVE): the snapshot is forgotten, and a READ of it is stale. */
void bb_edit_drop(bb_edit *e);
#endif
