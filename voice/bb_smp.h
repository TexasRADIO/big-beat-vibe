/* SPDX-License-Identifier: GPL-3.0-only */
/* BB1 3.0: the sampled machines. BB1's sound library (bb1-sounds, 245,760 bytes at flash 0xA0000, outside the
 * program and installed apart from it) holds the drums of seven machines as 4-bit IMA one-shots. This reads that
 * library where it lies and plays a sound of it in place of a lane's synthesised drum. Nothing is copied: a voice
 * decodes straight from the library's bytes. Built only into the BB1 package (-DBB1=1): Big Beat is synthesis only.
 *
 * The library's form ("BBSK", then one "FSMP" file a machine) and the decoder's arithmetic are BB1 2.4's
 * (bb_sample_pack_r20.h, bb_sample_fsmp_r18.h, bb_sample_voice_r1.h; the IMA arithmetic after Felucca/Sloop
 * eng_sample.c, Copyright (C) 2026 Leo Kuroshita, Huegelton Instruments). */
#pragma once
#include <stddef.h>
#include <stdint.h>

enum { BB_SMP_KITS = 8, BB_SMP_ZONES = 16, BB_SMP_VOICES = 12, BB_SMP_LIMIT = 245760 };

typedef struct { const uint8_t *data; uint32_t frames, rate; uint8_t note, choke; } bb_smp_zone;   /* rate: source frames an output frame at 44.1 kHz, 16.16 */
typedef struct {
    bb_smp_zone zone[BB_SMP_KITS][BB_SMP_ZONES];
    char name[BB_SMP_KITS][12];
    uint8_t count[BB_SMP_KITS];
    uint8_t kits;                  /* the machines that can be chosen (the library's last entry, "BB AUX", is not one) */
    uint8_t entries;
} bb_smp_lib;

/* 1: the library is whole (every checksum) and is now described by lib; 0: it is not there or not whole, and
 * lib holds no machines */
int bb_smp_open(bb_smp_lib *lib, const uint8_t *bytes, size_t length);
const char *bb_smp_name(const bb_smp_lib *lib, unsigned kit);
/* the sound of a machine a lane plays (pads are numbered from MIDI note 29), or 0 when that machine has none for it */
const bb_smp_zone *bb_smp_for(const bb_smp_lib *lib, unsigned kit, unsigned lane);

typedef struct {
    const uint8_t *data;
    uint32_t frames, pos, fraction, rate, born;
    int32_t predictor, index, previous, current;
    float gain, fade;             /* fade: what the level is multiplied by each frame (1: the sound at its own length) */
    uint8_t active, choke, lane;
    uint8_t group;                /* which of the recording's four channels it is on: 0 kick, 1 snare clap rim, 2 hats cymbals, 3 the rest */
} bb_smp_voice;
typedef struct { const bb_smp_lib *lib; bb_smp_voice voice[BB_SMP_VOICES]; uint32_t clock; uint32_t out_rate; uint8_t last; } bb_smp;

void bb_smp_init(bb_smp *s, const bb_smp_lib *lib, unsigned rate_hz);
/* 1: the lane's sound of that machine was started at that level (0..1 and over) and pitch (1: as recorded;
 * 0.5 .. 2); 0: the machine has none for it.
 * A sound cuts its own earlier playing and any sound of its choke group (a closed hat an open one); with every
 * voice busy the oldest gives way. */
int bb_smp_play(bb_smp *s, unsigned kit, unsigned lane, float level, float pitch);
/* the sound just started dies away sooner: its level falls by 60 dB in that many seconds (0 or less: as recorded) */
void bb_smp_shorten(bb_smp *s, float seconds);
void bb_smp_stop(bb_smp *s);
/* added to left and right, in the middle */
void bb_smp_into(bb_smp *s, float *left, float *right, unsigned frames, float gain);
/* the same, and each sound also added to its own channel of the recording (group[0..3]; 0, or an entry 0: not kept) */
void bb_smp_into_groups(bb_smp *s, float *left, float *right, unsigned frames, float gain, float *const *group);
/* the channel a sound recorded under that MIDI note is kept on */
unsigned bb_smp_group_of(unsigned note);
unsigned bb_smp_sounding(const bb_smp *s);
/* voice/bb_pads.c, with BB1: the machines of an opened library become kits after the synthesised ones, and their
 * sounds join the drums before the output stage (0, or a library with none: no sampled kits) */
void bb_pads_set_smp(bb_smp *s);
