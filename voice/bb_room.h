/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef BB_ROOM_H
#define BB_ROOM_H
#include <stdint.h>
/* Build 98 (Joe, 2 December, after the A/B of the room alone: "I can't hear any difference so go with half"): the room
 * runs at half rate, about half its work. -DBB_ROOM_FULL builds the full-rate room of Builds 54-97. */
#if !defined(BB_ROOM_FULL) && !defined(BB_ROOM_HALF)
#define BB_ROOM_HALF 1
#endif
/* The reverb (Build 54). Will, 25 November: "reverb sounds crap, it can do much better than that - sounds like a
 * delay at the moment". What stood here was one delay line of 30 to 60 ms behind a chain of allpasses (BB1's
 * spring): one line repeats, and a repeat is a delay. This is a room: the sound is smeared by four short allpasses,
 * then goes round eight delay lines of unrelated lengths that all feed one another (a feedback delay network with a
 * Hadamard mix), each losing its top a little faster than its bottom. Eight lines cross-fed build thousands of
 * echoes a second within a few tens of milliseconds, so no single repeat is heard.
 * Build 55 (Will: "a smooth, valhalla vintage verb style reverb"): the manner of the old studio digital reverbs.
 * Every line's length drifts slowly, each at its own rate, so the tail never settles into fixed pitches (that fixed
 * ringing is what sounds metallic); six smears, not four, so it is dense from the first instant; and the top is
 * lost sooner, for a darker, softer tail. It rings for up to ten seconds.
 * Written for Big Beat; the method is the textbook one (Schroeder allpasses; Stautner and Puckette, Jot: feedback
 * delay networks). No heap; mono in, two sides out. */
enum { BB_ROOM_LINES = 8, BB_ROOM_SMEARS = 6, BB_ROOM_LINE_MAX = 2560, BB_ROOM_SMEAR_MAX = 720 };
typedef struct {
#ifdef BB_ROOM_FLOAT_LINES
    float line[BB_ROOM_LINES][BB_ROOM_LINE_MAX];
#else
    int16_t line[BB_ROOM_LINES][BB_ROOM_LINE_MAX];       /* 16-bit, 41 KB where floats took 82 (Build 60) */
    float lost[BB_ROOM_LINES];                           /* what rounding dropped, carried to the next sample */
#endif
    float smear[BB_ROOM_SMEARS][BB_ROOM_SMEAR_MAX];
    float dull[BB_ROOM_LINES], keep[BB_ROOM_LINES];      /* each line's lowpass state, and what it keeps a trip round */
    float low, rate, size, seconds;
    uint32_t drift[BB_ROOM_LINES];                       /* where each line's slow drift stands (Build 55) */
    uint16_t at[BB_ROOM_LINES], len[BB_ROOM_LINES], want[BB_ROOM_LINES], smear_at[BB_ROOM_SMEARS], smear_len[BB_ROOM_SMEARS];
#ifdef BB_ROOM_HALF
    float half_x, y_l, y_r, was_l, was_r;               /* Build 91 trial: the room at half rate; the first of each pair, the last two outputs */
    uint8_t half_odd;
#endif
} bb_room;
void bb_room_init(bb_room *r, float sample_rate);
/* size 0..1: how big the room is (the lines' lengths; a change glides). seconds: how long it rings (to -60 dB). */
void bb_room_set(bb_room *r, float size, float seconds);
/* frames of send in; the two sides of the room out (written, not added). Silence in lets the tail ring on. */
void bb_room_process(bb_room *r, const float *send, float *left, float *right, unsigned frames);
#endif
