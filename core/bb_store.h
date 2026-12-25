/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef BB_STORE_H
#define BB_STORE_H
#include "bb_inst.h"
/* Version 1 is Build 10's set. Version 2 (Build 11) adds two bytes at the end: which kit and which factory groove
 * were last called up, so PRESETS carries on from there after a restart. A version 1 set still loads, as kit 1
 * and no groove. Version 3 (Build 12) adds the effects after that: four amounts for each sound, then the four
 * settings. An older set loads with every amount at 0 and the settings as the instrument starts. */
/* The newest version this build reads; a set of a later version is kept, never read. Version 13 (Build 117) is
 * version 12 byte for byte, except that a step's flags may hold its strength (BB_STEP_SOFT, BB_STEP_GHOST). A build
 * before 117 refuses a version 12 set with those bits, so a set is written as 13 only when some step has a strength:
 * every other set is still written as 12 (BB_STORE_PLAIN), exactly as before, and a build from 111 reads it. A
 * version 13 set on a unit taken back to an older build is kept there unread, as any later set is. */
/* Version 14 (Build 120) is version 13 byte for byte, except that a sound's LFO may go to one of its MORE controls:
 * the destination is three bits of its byte where it was two (bit 2 was written 0 and checked). Written only when
 * some sound's LFO goes to a MORE; every other set is written as 12 or 13, exactly as before. */
/* Version 15 (Build 121) is the compact set: it holds only the steps that have something in them and only the
 * steps' own values in use, so it is as long as what is in it (about 700 bytes and five a hit) and no longer than
 * BB_STORE_MAX. It is the only form that holds a step's exact velocity, and it is written only when some step has
 * one: every other set is written as 12, 13 or 14, exactly as before. Its pattern follows Codex's compact form
 * (pull request 241): a bit for each step, then the marked steps, then the values in use. After the head:
 *   13 globals | 27 x 8 sounds | kit, groove (2) | Mix 4 | effect settings | swing | QUANTIZE | 27 x 4 MORE |
 *   seed 2 | 27 x (length, rate, mute) | 216 bytes, a bit a step | each marked step: flags, nudge + 11 (bit 7: a
 *   velocity follows), condition, values' place, [velocity 1..127] | how many values | each: place, six bytes
 * A set so full that this would be longer than BB_STORE_MAX (some 1,300 hits with velocities) is written the old way,
 * each step at the nearest of the three strengths: bb_store_exact() says beforehand which it will be. */
/* Version 16 (Build 124) is version 15 byte for byte, except that the byte after a step may have its top bit set:
 * the step slides (core/bb_seq.h). The byte is then 128 with no velocity, or 128 and the velocity. Written only
 * when some step slides; a set with velocities and none is 15 as before, and every other set 12, 13 or 14. */
/* Version 17 (Build 126) is version 16 with one thing after the steps' values: how many sounds FOLLOW, and for each
 * its number, where (an LFO destination) and how much (1..127, 64 none). Written only when some sound
 * follows or has a destination chosen; every other set is written as before. */
/* Version 18 (Build 128) is version 17 with the set's other patterns after it. The count of sounds that FOLLOW may
 * now be 0. Then: the place (0..7) of the pattern being played (the one in the body), how many others, and for each,
 * in order of place: its place, its loop (0: whole bars), its length (two bytes), and the pattern in Codex's compact
 * form (core/bb_pattern_compact.c: tag 0xA3). Written only when some other place holds a pattern; every other set is
 * written as before. Patterns that do not fit in BB_STORE_MAX are left out from the last place back:
 * bb_store_patterns_kept() says beforehand how many will be kept. */
/* version 19 (Build 131): PUMP, last: PUMP, REAL, GOOD, then how many sounds have an IT of their own and each (sound,
 * IT), rising. Written only by a set that has a pump; any other set is written as before and older builds read it. */
/* 23 (Build 139): the unit's recording over USB is kept on (bb_inst.usb_rec); the count's top bit is the eighths' swing or not */
/* 24 (Build 140): one more byte at the very end, the unit's own: bits 0-1 the buttons' glow (0 off .. 2; 3, as Build 129, is never written: such a set says 23 or less), bit 2 the recording */
enum { BB_STORE_VERSION = 24, BB_STORE_USBREC = 23, BB_STORE_SWING8 = 22, BB_STORE_SLOTS = 21, BB_STORE_EUCLID = 20, BB_STORE_PUMPS = 19, BB_STORE_PATTERNS = 18, BB_STORE_FOLLOWS = 17, BB_STORE_SLIDES = 16, BB_STORE_COMPACT = 15, BB_STORE_MORES = 14, BB_STORE_STRIKES = 13, BB_STORE_PLAIN = 12 };
enum { BB_STORE_HEAD = 20, BB_STORE_GLOBAL = 13,
       BB_STORE_V1 = BB_STORE_HEAD + BB_STORE_GLOBAL + BB_PADS * 8 + 2 +
                     BB_LANES * (3 + BB_STEPS * 4) + BB_LOCKS * BB_LOCK_PARAMS + BB_LOCKS/8,
       BB_STORE_V2 = BB_STORE_V1 + 2,
       BB_STORE_V3 = BB_STORE_V2 + BB_PADS * BB_FX + BB_FX,
       BB_STORE_V4 = BB_STORE_V3 + BB_FXM,           /* version 4: the eight further effect settings; an older set takes them as the instrument starts */
       BB_STORE_V9 = BB_STORE_V4 + 1,                /* version 5: swing; an older set has none. Version 6 is the same size: its TIME is a length, not one of eight.
                                                      * Version 7 (Build 28), the same size again: the last two of a step's six values are its shares of the four
                                                      * effects, and the kit is numbered machine by machine; an older set's kit is found again by its old number.
                                                      * Version 9 stores engine bit 8 in bit 7 of the LFO-target byte, preserving the eight-byte pad record.
                                                      * Versions 1-8 remain readable; older firmware rejects version 9. */
       BB_STORE_V10 = BB_STORE_V9 + 1,               /* version 10 (Build 85): the groove number's high byte, last, so a groove past 255
                                                      * comes back as itself. Versions 1-9 remain readable; older firmware rejects 10. */
       BB_STORE_V11 = BB_STORE_V10 + 1,              /* version 11 (Build 100): QUANTIZE, last; a step's flags may hold FLAM and PLAYED.
                                                      * Versions 1-10 remain readable; older firmware rejects 11. */
       BB_STORE_MAX = BB_STORE_V11 - BB_PADS * BB_FX + BB_FX + BB_PADS * BB_MORE };
                                                     /* version 12 (Build 111): the effects' Mix once, not once a sound (it is the
                                                      * whole machine's: every sound held the same four), and each sound's four
                                                      * MORE last. The slot holds 8,160; this is 8,157. Versions 1-11 remain
                                                      * readable (their MORE at 64); older firmware rejects 12. */
enum { BB_STORE_C_FIXED = BB_STORE_HEAD + BB_STORE_GLOBAL + BB_PADS * 8 + 3 + BB_FX + BB_FX + BB_FXM + 2 + BB_PADS * BB_MORE +
                          2 + BB_LANES * 3 + BB_LANES * BB_STEPS / 8 + 1 };   /* a compact set with no step in it */
/* How long the compact set would be (whether or not any step has a velocity). */
unsigned bb_store_compact_size(const bb_inst *m);
/* 1 if a save now keeps every step's velocity exactly: no step has one, or the compact set fits. */
int bb_store_exact(const bb_inst *m);
/* Build 128: how many of the set's other patterns a save now keeps, and (others) how many there are. */
unsigned bb_store_patterns_kept(const bb_inst *m, unsigned *others);
unsigned bb_store_pack(const bb_inst *m, uint32_t count, uint8_t *image, unsigned room);
/* 28 bits that move when what bb_store_pack would write moves (the mirror's VIEW: docs/research/
 * MIRROR-VIEW-DESIGN-20261222.md section 10). A sum of what the set is made from, read where it stands: nothing is
 * packed. It may also move when the set has not (a value kept in the instrument that packs the same); it must
 * never stay when the set has moved. A field added to the set is added here. */
uint32_t bb_store_sum(const bb_inst *m);
int bb_store_check(const uint8_t *image, unsigned bytes, uint32_t *count);
/* 1 if the image is a set from a LATER build than this one can read (its count in *count): kept, never written over. */
int bb_store_newer(const uint8_t *image, unsigned bytes, uint32_t *count);
/* Restore into an initialized, stopped instrument. Transient state comes from a fresh boot. */
int bb_store_unpack(bb_inst *m, const uint8_t *image, unsigned bytes);
#if BB1
/* BB1 3.0: what BB1 has beyond the set (the bass's shape, the sampled machines by name, the second machine's
 * rhythm), written after the set where there is room: the bytes kept in all (set_bytes when it did not fit). */
unsigned bb_store_bb1_pack(const bb_inst *m, uint8_t *image, unsigned set_bytes, unsigned room, const char *main_name, const char *second_name);
/* Validate exactly one base set plus BB1S extension without changing state; no padding/trailing data. */
int bb_store_bb1_check(const uint8_t *image, unsigned bytes);
/* 1: read into m (after bb_store_unpack), with the machines' names for the sound to find (empty: none) */
int bb_store_bb1_unpack(bb_inst *m, const uint8_t *image, unsigned bytes, char main_name[12], char second_name[12]);
#endif
#endif
