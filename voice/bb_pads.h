/* SPDX-License-Identifier: GPL-3.0-only */
/* Big Beat: the sounds. An ENGINE is one kind of drum, made by the one circuit synthesiser (voice/bb_circuit) from
 * a patch measured from a real machine. Any key can hold any engine. An engine offers exactly four parameters:
 * PITCH, DECAY, a third that is its own EMPHASIS (what most changes its character), and RANDOM.
 *
 * Per hit, this layer adds: the sound's RANDOM and the group envelope's RANDOM (a fresh draw every hit, on pitch,
 * decay and level), the group envelope's ATTACK, DECAY and RELEASE, the one LFO in the amount and to the parameter
 * each sound asks for, the sound's volume and the overall volume, and the polyphony limit. */
#ifndef BB_PADS_H
#define BB_PADS_H
#include "../core/bb_inst.h"
#if BB1
unsigned bb_second_fire(const bb_inst *m);
/* for the save (core/bb_store.c, bb_store_bb1_pack): the sampled machines by the library's names, and back to
 * what is here now. A main kit whose machine is gone becomes the first kit; a second machine whose library is gone
 * keeps its rhythm, silent, and its name for the next save. */
void bb_pads_bb1_names(const bb_inst *m, char main_name[12], char second_name[12]);
void bb_pads_bb1_resolve(bb_inst *m, const char main_name[12], const char second_name[12]);
#endif
#include "bb_circuit.h"
#include "bb_fm6.h"
#include "bb_fx.h"

/* what an engine is drawn as, and where it sits in the stereo field */
enum { BB_KIND_KICK, BB_KIND_SNARE, BB_KIND_TOM, BB_KIND_RIM, BB_KIND_CLAP, BB_KIND_BELL, BB_KIND_CYMBAL,
       BB_KIND_OPEN_HAT, BB_KIND_CLOSED_HAT, BB_KIND_BLOCK, BB_KINDS };

#ifdef BB_STEMS
/* The stems bench build (board/build.py --stems): the sounds before the output stage and the effects, one channel
 * each group, for one audio block. The caller clears them and sets bb_stems_pos to 0 before a block's first render;
 * every render adds its frames after the last one's. Groups: 0 bass drums; 1 snares, claps and rims; 2 hats and
 * cymbals; 3 everything else. */
#ifdef BB_STEMS_EACH
/* The Big Beat for VIBE FM: every sound its own channel (a host with more outputs gives each drum one), not four groups. */
enum { BB_STEM_GROUPS = 27, BB_STEMS_FRAMES = 256 };
#else
enum { BB_STEM_GROUPS = 4, BB_STEMS_FRAMES = 256 };
#endif
extern float bb_stems[BB_STEM_GROUPS][BB_STEMS_FRAMES];
extern unsigned bb_stems_pos;
/* 0: nothing is taken and every sound is rendered straight into the sum, as a build without BB_STEMS does (the
 * recording is switched off: Build 130). The sum is the same to the bit either way. */
extern unsigned char bb_stems_on;
#endif

#ifndef BB_AUDIO_IN
#define BB_AUDIO_IN 0
#endif
typedef struct {
    const char *name;                             /* "BASS DRUM" */
    const char *from;                             /* "808", "909", "R.KING" */
    uint8_t kind, emphasis;                       /* BB_KIND_...; which circuit control EMPHASIS moves (BB_K_...) */
    const char *emphasis_name;                    /* the third knob's name for this engine */
    float low, high;                              /* EMPHASIS's range as a ratio either side of the patch */
    uint8_t pan;                                  /* 0 left .. 64 centre .. 127 right */
    const bb_circuit_patch *patch; const float *metal_hz;
    const uint8_t *fm_patch;                      /* packed 128-byte FM6 patch; non-null selects the FM6 backend */
} bb_engine;

typedef struct {
    bb_circuit circuit;
    bb_fm6_voice fm6[BB_PADS];                    /* the imported FM renderer is serial; one state per sound lane */
    int32_t fm6_block[BB_PADS][BB_FM6_BLOCK];     /* the core advances in fixed 32-sample units */
    uint8_t fm6_at[BB_PADS], fm6_active[BB_PADS];
    uint8_t fm6_fade[BB_PADS];                    /* Build 94: samples left in a quick fade before the guard stops the voice (0: none) */
    float fm6_level[BB_PADS], fm6_dist_z[BB_PADS], fm6_dist_z2[BB_PADS], fm6_dist_env[BB_PADS];
    uint32_t fm6_age[BB_PADS], fm6_attack_frames[BB_PADS];
    uint16_t engine[BB_PADS];                     /* what each voice currently holds */
    uint8_t own_fx[BB_PADS][BB_FX];               /* the sounding hit's own share of each effect, BB_LOCK_KEEP where its sound's stands */
    uint8_t busy;                                 /* 0, or how many sounds may ring at once while the processor is short of time (the board sets it) */
    float glide_oct[BB_PADS];                     /* Build 124: a sliding step: how far its pitch goes, in octaves; 0 none */
    uint32_t glide_len[BB_PADS];                  /* and over how many frames from the hit */
    float pump; uint32_t pump_at; uint32_t pumped;   /* Build 131: PUMP: how hard the last bass drum pressed, when; which sounds stand pressed */
    float follow; uint32_t follow_at;             /* Build 126: the follower, and when it was last lifted */
    uint32_t started[BB_PADS], clock;             /* for the polyphony limit: the oldest sound goes first */
    uint32_t rng, fm6_rng[BB_PADS], lfo_phase; float lfo_held; /* FM6 RANDOM is per lane; one lane cannot consume another's draws */
    float out_fast, out_slow, out_comp, out_dc_l, out_dc_r;   /* the output stage's followers */
#if BB1
    float bus_reduction; /* gain removed, zero at rest */
#endif
    float out_drive, out_punch, out_k[5]; uint8_t out_set;              /* DRIVE and PUNCH as heard: they glide to the knobs (shared foundation F06) */
    uint32_t hold[BB_PADS];                       /* frames until RELEASE lets each sound go; 0 = it rings as struck */
    float rate;
    bb_fx *fx;                                    /* the effects, if the caller gave any (bb_pads_set_fx) */
#if BB_AUDIO_IN
    /* A panel with sound of its own to add (the VIBE: its audio input, its sampled sounds): this render's frames of
     * it, or null: what joins the kit before the output stage, and what goes to the echo, the spring and the phaser. */
    const float *ext_dry, *ext_delay, *ext_spring, *ext_phase;
#endif
} bb_pads;

unsigned bb_engine_count(void);
const bb_engine *bb_engine_at(unsigned index);
/* the kits (twelve whole sets of sounds); bb_pads_init also gives them to the instrument for EDIT's third knob */
unsigned bb_kit_count(void);
const char *bb_kit_name(unsigned kit);
void bb_kit_load(bb_inst *m, unsigned kit);
/* Build 107: the eleven sounds not protected (bit n: sound n) each replaced, by the seed, with a factory kit's sound of
 * the same kind and backend; level, EMPHASIS, LFO and sends kept. How many changed. */
unsigned bb_kit_familiar(bb_inst *m, uint32_t seed, uint32_t protect);
int bb_kit_familiar_pool(unsigned i, unsigned *engine, unsigned *pitch, unsigned *decay);   /* the pool's sound i; 0 past the last */
unsigned bb_engine_for_note(unsigned midi_note);  /* a General MIDI note layout */
/* The four parameter names of an engine, for the screen. */
void bb_engine_param_names(unsigned engine, const char *names[BB_PARAMS]);
/* Build 111: MORE, the i-th (0..BB_MORE-1) further control of this engine's own model: what it moves (BB_K_...), its
 * range as a ratio either side of the patch, and its name. From the circuit's expanded page (knobs 4-7, then any of
 * the real panel's), leaving out what PITCH, DECAY, the third knob and LEVEL already set. 0 if there is no i-th
 * (an FM voice has none yet). The same list plays the sound and names it in the editor, so they cannot drift. */
int bb_engine_more(unsigned engine, unsigned i, unsigned *moves, float *low, float *high, const char **label);

void bb_pads_init(bb_pads *p, float sample_rate);
unsigned bb_pads_tuning(const uint8_t **table);   /* Build 155: the table of each engine's own pitch and how many it holds */
/* Gives the sounds their effects: an initialised bb_fx the caller owns (it is large). Without one the FX page
 * turns but nothing is heard of it. Call after bb_pads_init. */
void bb_pads_set_fx(bb_pads *p, bb_fx *fx);
void bb_pads_hit(bb_pads *p, const bb_inst *m, const bb_hit *h);
/* Adds `frames` to a stereo pair and moves the LFO on. */
void bb_pads_render(bb_pads *p, const bb_inst *m, float *left, float *right, unsigned frames);
#endif
