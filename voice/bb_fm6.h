/* SPDX-License-Identifier: GPL-3.0-only */
/* Big Beat FM6 adapter. The renderer is the Apache-2.0 msfa-derived core in fm6_core.inc. */
#ifndef BB_FM6_H
#define BB_FM6_H

#include <stdint.h>

#ifdef BB_FM6_HALF
#define BB_FM6_HALF_WORDS 40     /* the half-rate trial's waiting half block */
#else
#define BB_FM6_HALF_WORDS 0
#endif
enum { BB_FM6_PACKED_PATCH_BYTES = 128, BB_FM6_PATCH_BYTES = 156, BB_FM6_BLOCK = 32,
       BB_FM6_VOICE_WORDS = 136 + BB_FM6_HALF_WORDS, BB_FM6_GATE_FOREVER = 0xFFFFFFFFu };

/* Opaque, caller-owned note state. Since Build 95 (81d0553) the core's two operator buses are the render's own, on its
 * stack, so two voices can be rendered on two cores at once; each voice's state is touched only by the core rendering
 * it. The FM path has no other mutable statics but the BB_FM6_RAM trial's sine copy (off by default), which is filled
 * at the first note-on, on core 0, before any render. (Duke's study of 2 December quoted the old comment here, which
 * said renders must be serialized: that was true before Build 95.) */
typedef struct { uint32_t opaque[BB_FM6_VOICE_WORDS]; } bb_fm6_voice;

/* Decode one 128-byte Felucca/DX7-style voice into the 155-byte internal layout plus its zero terminator. */
void bb_fm6_patch_unpack(const uint8_t packed[BB_FM6_PACKED_PATCH_BYTES], uint8_t patch[BB_FM6_PATCH_BYTES]);

/* Start/release one voice and render a 32-sample, mono, signed-32-bit block at 44.1 kHz.
 * The output level and DC blocker match BB1's FM6 track wrapper. Patch pitch/amplitude LFO settings are honoured. */
void bb_fm6_note_on(bb_fm6_voice *voice, const uint8_t patch[BB_FM6_PATCH_BYTES], unsigned midi_note, unsigned velocity);
/* Drum contract: params are PITCH, DECAY, EMPHASIS, RANDOM, each 0..127 with 64 neutral. random_state is
 * a deterministic per-instrument xorshift state; RANDOM varies this hit only. A 30 ms gate releases the DX7 EG. */
void bb_fm6_drum_hit(bb_fm6_voice *voice, const uint8_t patch[BB_FM6_PATCH_BYTES], unsigned midi_note,
                     unsigned velocity, const uint8_t params[4], uint32_t *random_state);
void bb_fm6_drum_hit_scaled(bb_fm6_voice *voice, const uint8_t patch[BB_FM6_PATCH_BYTES], unsigned midi_note,
                            unsigned velocity, const uint8_t params[4], uint32_t *random_state, float decay_scale);
/* Build 117 (Joe, 8 December): three further controls for an FM drum, worked on the unpacked patch before it is
 * struck, so the FM core is as it was. Each is 0..127 and at 64 leaves the patch exactly as written.
 *   BEND  how far the pitch falls or rises through the hit: the pitch envelope's four levels, from none (0) to twice
 *         as written (127). Only a patch whose pitch moves has it.
 *   GRIT  feedback, four steps down (0) to four up (127) of its eight. Only a patch whose self-fed operator sounds has it.
 *   BITE  how long the brightness lasts: the decay rates of every operator that is not a carrier, slower (127: the
 *         bright front lasts) or quicker (0: a shorter click). Only a patch with a sounding modulator whose level falls has it.
 * bb_fm6_patch_more_has: bit n set if control n does something to this patch. */
enum { BB_FM6_MORE_BEND, BB_FM6_MORE_GRIT, BB_FM6_MORE_BITE, BB_FM6_MORES };
unsigned bb_fm6_patch_more_has(const uint8_t patch[BB_FM6_PATCH_BYTES]);
void bb_fm6_patch_more(uint8_t patch[BB_FM6_PATCH_BYTES], unsigned which, unsigned value);
/* Set the held-note duration after drum_hit. BB_FM6_GATE_FOREVER leaves the DX7 envelope to ring naturally. */
void bb_fm6_set_gate_samples(bb_fm6_voice *voice, uint32_t frames);
/* After a hit: which operators EMPHASIS moves in this voice, six weights in quarters in the patch's order
 * (operator 6 first). Not called, or called with 0: every operator that is not a carrier, as in BB1. */
void bb_fm6_set_emphasis_map(bb_fm6_voice *voice, const int8_t *map);
/* Live pitch is in sixteenths of a semitone; emphasis is the core's additive modulator-level unit; level is linear. */
void bb_fm6_modulate(bb_fm6_voice *voice, int32_t pitch16, int32_t emphasis, float level);
/* Retrigger the same note while preserving operator phase, feedback and DC state. */
void bb_fm6_retrigger(bb_fm6_voice *voice, unsigned midi_note, unsigned velocity);
void bb_fm6_note_off(bb_fm6_voice *voice);
void bb_fm6_stop(bb_fm6_voice *voice);          /* silent at once, no release (Build 94: the processor guard, after its own short fade) */
int bb_fm6_render(bb_fm6_voice *voice, int32_t out[BB_FM6_BLOCK]);
int bb_fm6_done(const bb_fm6_voice *voice);

#endif
