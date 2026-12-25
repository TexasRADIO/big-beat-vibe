/* SPDX-License-Identifier: GPL-3.0-only */
/* BB1 3.0: a bass line made from a seed. Four bars on one lane: a one-bar figure that keeps out of the bass drum's
 * way and answers it, played three times with one note changed the third time, and a fourth bar that walks back to
 * the root. The same seed, scale, root and busy give the same line. Every note is in the scale. A step at the root
 * carries no pitch of its own (it is the lane's PITCH), so a line costs few of the pattern's step values. */
#pragma once
#include "bb_seq.h"

/* The figure's shape. ANSWER: the root with the bass drum, answers between. OCTAVES: the off eighths, an octave up
 * (a disco bass). ROLLING: nearly every sixteenth, the accents moving. LONG: few notes, most of them sliding. */
enum { BB_BASS_ANSWER, BB_BASS_OCTAVES, BB_BASS_ROLLING, BB_BASS_LONG, BB_BASS_SHAPES };
const char *bb_bass_shape_name(unsigned shape);
enum { BB_BASS_MINOR_PENTA, BB_BASS_MINOR, BB_BASS_PHRYGIAN, BB_BASS_DORIAN, BB_BASS_MAJOR, BB_BASS_SCALES };
const char *bb_bass_scale_name(unsigned scale);
/* 1 when `semitones` from the root (any octave, either way) is a note of the scale */
int bb_bass_in_scale(unsigned scale, int semitones);
/* Clears the lane and writes the line. root: the PITCH value of the root (64 is C2). busy 0..100.
 * kick: the bass drum's lane, or 0. Returns how many notes were written. */
unsigned bb_bass_gen(bb_pattern *p, unsigned lane, unsigned seed, unsigned shape, unsigned scale, unsigned root, unsigned busy, const bb_lane *kick);
