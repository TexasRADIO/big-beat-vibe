/* SPDX-License-Identifier: GPL-3.0-only */
#include "bb_pads.h"
#include "../vendor/x0x/fastmath.h"
#include <string.h>

#include "generated/bb_fm6_drums.h"
#ifdef BB_FM6_TEST_ENGINE
#include "../tests/data/felucca_fm6/factory_patches.h"
#endif

#define P808(i) &bb_machine_808.voice[i], bb_machine_808.metal_hz
#define P909(i) &bb_machine_909.voice[i], bb_machine_909.metal_hz
#define PRK(i) &bb_machine_rhythm_king.voice[i], bb_machine_rhythm_king.metal_hz
#define PBB(i) &bb_machine_big_beat.voice[i], bb_machine_big_beat.metal_hz
#define PCR(i) &bb_machine_cr.voice[i], bb_machine_cr.metal_hz
#define PHX(i) &bb_machine_hex.voice[i], bb_machine_hex.metal_hz
#define PFU(i) &bb_machine_future.voice[i], bb_machine_future.metal_hz
#define PNO(i) &bb_machine_north.voice[i], bb_machine_north.metal_hz
#define PBE(i) &bb_machine_bench.voice[i], bb_machine_bench.metal_hz
#define PAB(i) &bb_machine_bell.voice[i], bb_machine_bell.metal_hz
#define PNK(i) &bb_machine_nikola.voice[i], bb_machine_nikola.metal_hz
#define P606(i) &bb_machine_606.voice[i], bb_machine_606.metal_hz
#define P110(i) &bb_machine_110.voice[i], bb_machine_110.metal_hz
#define PSY(i) &bb_machine_syn.voice[i], bb_machine_syn.metal_hz
#define PLA(i) &bb_machine_latin.voice[i], bb_machine_latin.metal_hz
#define PWR(i) &bb_machine_wreck.voice[i], bb_machine_wreck.metal_hz
#define PXRH(i) &bb_machine_rhythmicon.voice[i], bb_machine_rhythmicon.metal_hz
#define PXSM(i) &bb_machine_sideman.voice[i], bb_machine_sideman.metal_hz
#define PXMP(i) &bb_machine_minipops.voice[i], bb_machine_minipops.metal_hz
#define PXAC(i) &bb_machine_ace.voice[i], bb_machine_ace.metal_hz
#define PX77(i) &bb_machine_77.voice[i], bb_machine_77.metal_hz
#define PXKR(i) &bb_machine_kr.voice[i], bb_machine_kr.metal_hz
#define PXSP(i) &bb_machine_space.voice[i], bb_machine_space.metal_hz
#define PXCT(i) &bb_machine_claptrap.voice[i], bb_machine_claptrap.metal_hz
#define PX55(i) &bb_machine_55.voice[i], bb_machine_55.metal_hz
#define PXSY(i) &bb_machine_synsonics.voice[i], bb_machine_synsonics.metal_hz
#define P66(i) &bb_machine_66.voice[i], bb_machine_66.metal_hz
#define PSN3(i) &bb_machine_synare.voice[i], bb_machine_synare.metal_hz
#define PVL(i) &bb_machine_vl.voice[i], bb_machine_vl.metal_hz
#define P88(i) &bb_machine_88.voice[i], bb_machine_88.metal_hz
#define PMR(i) &bb_machine_mr10.voice[i], bb_machine_mr10.metal_hz
#define PKP(i) &bb_machine_kpr.voice[i], bb_machine_kpr.metal_hz
/* The catalogue. EMPHASIS is the control that most changes each drum's character. */
#if defined(__clang__) || defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#endif
static const bb_engine ENGINE[] = {
    {"BASS", "808", BB_KIND_KICK, BB_K_TONE, "TONE", 0.25f, 4.0f, 64, P808(0)},
    {"SNARE", "808", BB_KIND_SNARE, BB_K_SNAPPY, "SNAP", 0.05f, 2.2f, 64, P808(1)},
    {"LOW TOM", "808", BB_KIND_TOM, BB_K_SWEEP, "BEND", 0.05f, 3.0f, 40, P808(2)},
    {"MID TOM", "808", BB_KIND_TOM, BB_K_SWEEP, "BEND", 0.05f, 3.0f, 64, P808(3)},
    {"HI TOM", "808", BB_KIND_TOM, BB_K_SWEEP, "BEND", 0.05f, 3.0f, 88, P808(4)},
    {"RIM SHOT", "808", BB_KIND_RIM, BB_K_ATTACK, "CLICK", 0.05f, 4.0f, 78, P808(5)},
    {"CLAP", "808", BB_KIND_CLAP, BB_K_SIZE, "SPREAD", 0.4f, 2.5f, 64, P808(6)},
    {"COWBELL", "808", BB_KIND_BELL, BB_K_DETUNE, "CLANG", 0.75f, 1.3333f, 94, &bb_patch_808_cowbell_ring, bb_machine_808.metal_hz},   /* Build 75: CB RING's voice (Joe, 29 November: "B replaces A") */
    {"CYMBAL", "808", BB_KIND_CYMBAL, BB_K_TONE, "TONE", 0.5f, 1.4f, 44, P808(8)},
    {"OPEN", "808", BB_KIND_OPEN_HAT, BB_K_TONE, "TONE", 0.5f, 1.4f, 84, P808(9)},
    {"CLOSED", "808", BB_KIND_CLOSED_HAT, BB_K_TONE, "TONE", 0.5f, 1.4f, 76, P808(10)},
    {"BASS", "909", BB_KIND_KICK, BB_K_ATTACK, "PUNCH", 0.05f, 3.0f, 64, P909(0)},
    {"SNARE", "909", BB_KIND_SNARE, BB_K_SNAPPY, "SNAP", 0.05f, 2.0f, 64, P909(1)},
    {"LOW TOM", "909", BB_KIND_TOM, BB_K_SWEEP, "BEND", 0.05f, 3.0f, 40, P909(2)},
    {"MID TOM", "909", BB_KIND_TOM, BB_K_SWEEP, "BEND", 0.05f, 3.0f, 64, P909(3)},
    {"HI TOM", "909", BB_KIND_TOM, BB_K_SWEEP, "BEND", 0.05f, 3.0f, 88, P909(4)},
    {"RIM SHOT", "909", BB_KIND_RIM, BB_K_ATTACK, "CLICK", 0.05f, 4.0f, 78, P909(5)},
    {"CLAP", "909", BB_KIND_CLAP, BB_K_SIZE, "SPREAD", 0.4f, 2.5f, 64, P909(6)},
    {"BASS", "R.KING", BB_KIND_KICK, BB_K_TONE, "TONE", 0.4f, 2.0f, 64, PRK(0)},
    {"SNARE", "R.KING", BB_KIND_SNARE, BB_K_SNAPPY, "SNAP", 0.05f, 3.0f, 64, PRK(1)},
    {"LO BONGO", "R.KING", BB_KIND_TOM, BB_K_TONE, "TONE", 0.4f, 2.0f, 50, PRK(2)},
    {"HI BONGO", "R.KING", BB_KIND_TOM, BB_K_TONE, "TONE", 0.4f, 2.0f, 78, PRK(4)},
    {"WOOD", "R.KING", BB_KIND_BLOCK, BB_K_TONE, "TONE", 0.4f, 2.0f, 90, PRK(5)},
    {"CYMBAL", "R.KING", BB_KIND_CYMBAL, BB_K_TONE, "TONE", 0.4f, 2.0f, 44, PRK(8)},
    {"OPEN", "R.KING", BB_KIND_OPEN_HAT, BB_K_TONE, "TONE", 0.4f, 2.0f, 84, PRK(9)},
    {"CLOSED", "R.KING", BB_KIND_CLOSED_HAT, BB_K_TONE, "TONE", 0.4f, 2.0f, 76, PRK(10)},
    /* the Big Beat's own: the default kit */
    {"BIG KICK", "BIG BEAT", BB_KIND_KICK, BB_K_SWEEP, "PUNCH", 0.3f, 2.2f, 64, PBB(0)},
    {"BIG SNR", "BIG BEAT", BB_KIND_SNARE, BB_K_SNAPPY, "SNAP", 0.05f, 2.0f, 64, PBB(1)},
    {"BIG CLAP", "BIG BEAT", BB_KIND_CLAP, BB_K_SIZE, "SPREAD", 0.4f, 2.5f, 64, PBB(6)},
    {"LONG HAT", "BIG BEAT", BB_KIND_OPEN_HAT, BB_K_TONE, "TONE", 0.5f, 1.4f, 84, PBB(9)},
    {"BIG HAT", "BIG BEAT", BB_KIND_CLOSED_HAT, BB_K_TONE, "TONE", 0.5f, 1.4f, 76, PBB(10)},
    {"RIDE", "BIG BEAT", BB_KIND_CYMBAL, BB_K_TONE, "TONE", 0.6f, 1.4f, 80, &bb_gm_percussion[BB_GM_RIDE], bb_machine_808.metal_hz},
    {"CHINA", "BIG BEAT", BB_KIND_CYMBAL, BB_K_TONE, "TONE", 0.6f, 1.4f, 44, &bb_gm_percussion[BB_GM_CHINA], bb_machine_808.metal_hz},
    {"RIDE BELL", "BIG BEAT", BB_KIND_BELL, BB_K_TONE, "TONE", 0.6f, 1.4f, 80, &bb_gm_percussion[BB_GM_BELL], bb_machine_808.metal_hz},
    {"TAMBO", "BIG BEAT", BB_KIND_BELL, BB_K_TONE, "TONE", 0.6f, 1.4f, 76, &bb_gm_percussion[BB_GM_TAMB], bb_machine_808.metal_hz},
    {"SPLASH", "BIG BEAT", BB_KIND_CYMBAL, BB_K_TONE, "TONE", 0.6f, 1.4f, 52, &bb_gm_percussion[BB_GM_SPLASH], bb_machine_808.metal_hz},
    /* built on what the old machines never had: a rounded strike, four resonators, one bending another */
    {"SOFT BD", "BIG BEAT", BB_KIND_KICK, BB_K_TONE, "TONE", 0.4f, 2.5f, 64, PBB(2)},
    {"FM KICK", "BIG BEAT", BB_KIND_KICK, BB_K_FM, "KNOCK", 0.05f, 3.0f, 64, PBB(3)},
    {"SKIN", "BIG BEAT", BB_KIND_TOM, BB_K_DETUNE, "CLANG", 0.8f, 1.25f, 52, PBB(4)},
    {"GLASS", "BIG BEAT", BB_KIND_BELL, BB_K_DETUNE, "CLANG", 0.75f, 1.3333f, 90, PBB(5)},
    {"ZAP", "BIG BEAT", BB_KIND_BLOCK, BB_K_SWEEP, "BEND", 0.05f, 2.0f, 72, PBB(7)},
    {"BRUSH", "BIG BEAT", BB_KIND_SNARE, BB_K_TONE, "TONE", 0.4f, 2.0f, 60, PBB(8)},
    /* 1978 */
    {"BASS", "CR", BB_KIND_KICK, BB_K_TONE, "TONE", 0.4f, 2.0f, 64, PCR(0)},
    {"SNARE", "CR", BB_KIND_SNARE, BB_K_SNAPPY, "SNAP", 0.05f, 2.2f, 64, PCR(1)},
    {"LO CONGA", "CR", BB_KIND_TOM, BB_K_SWEEP, "BEND", 0.05f, 3.0f, 46, PCR(2)},
    {"LO BONGO", "CR", BB_KIND_TOM, BB_K_SWEEP, "BEND", 0.05f, 3.0f, 58, PCR(3)},
    {"HI BONGO", "CR", BB_KIND_TOM, BB_K_SWEEP, "BEND", 0.05f, 3.0f, 74, PCR(4)},
    {"CLAVES", "CR", BB_KIND_RIM, BB_K_ATTACK, "CLICK", 0.05f, 4.0f, 80, PCR(5)},
    {"MARACAS", "CR", BB_KIND_CLOSED_HAT, BB_K_TONE, "TONE", 0.4f, 2.0f, 86, PCR(6)},
    {"COWBELL", "CR", BB_KIND_BELL, BB_K_DETUNE, "CLANG", 0.75f, 1.3333f, 94, PCR(7)},
    {"CYMBAL", "CR", BB_KIND_CYMBAL, BB_K_TONE, "TONE", 0.5f, 1.4f, 44, PCR(8)},
    {"OPEN", "CR", BB_KIND_OPEN_HAT, BB_K_TONE, "TONE", 0.5f, 1.4f, 84, PCR(9)},
    {"CLOSED", "CR", BB_KIND_CLOSED_HAT, BB_K_TONE, "TONE", 0.5f, 1.4f, 76, PCR(10)},
    /* 1981 */
    {"KICK", "HEX", BB_KIND_KICK, BB_K_SWEEP, "BEND", 0.05f, 2.5f, 64, PHX(0)},
    {"SNARE", "HEX", BB_KIND_SNARE, BB_K_SNAPPY, "SNAP", 0.05f, 2.2f, 64, PHX(1)},
    {"TOM", "HEX", BB_KIND_TOM, BB_K_SWEEP, "BEND", 0.05f, 2.5f, 64, PHX(2)},
    {"OPEN", "HEX", BB_KIND_OPEN_HAT, BB_K_TONE, "TONE", 0.5f, 1.4f, 84, PHX(9)},
    {"CLOSED", "HEX", BB_KIND_CLOSED_HAT, BB_K_TONE, "TONE", 0.5f, 1.4f, 76, PHX(10)},
    /* never drums */
    {"SUB", "FUTURE", BB_KIND_KICK, BB_K_TONE, "TONE", 0.4f, 3.0f, 64, PFU(0)},
    {"CHIRP", "FUTURE", BB_KIND_BLOCK, BB_K_SWEEP, "BEND", 0.05f, 2.0f, 70, PFU(1)},
    {"CLANG", "FUTURE", BB_KIND_BELL, BB_K_FM, "CLANG", 0.05f, 3.0f, 56, PFU(2)},
    {"TICK", "FUTURE", BB_KIND_RIM, BB_K_ATTACK, "CLICK", 0.05f, 2.0f, 74, PFU(3)},
    {"PULSE", "FUTURE", BB_KIND_BLOCK, BB_K_FM, "CLANG", 0.05f, 3.0f, 60, PFU(4)},
    {"HISS", "FUTURE", BB_KIND_OPEN_HAT, BB_K_TONE, "TONE", 0.4f, 2.0f, 68, PFU(5)},
    /* the machines added for the history kits; none of these three is measured */
    {"BASS", "606", BB_KIND_KICK, BB_K_TONE, "TONE", 0.4f, 2.5f, 64, P606(0)},
    {"SNARE", "606", BB_KIND_SNARE, BB_K_SNAPPY, "SNAP", 0.05f, 2.2f, 64, P606(1)},
    {"LOW TOM", "606", BB_KIND_TOM, BB_K_SWEEP, "BEND", 0.05f, 3.0f, 44, P606(2)},
    {"HI TOM", "606", BB_KIND_TOM, BB_K_SWEEP, "BEND", 0.05f, 3.0f, 84, P606(3)},
    {"CYMBAL", "606", BB_KIND_CYMBAL, BB_K_TONE, "TONE", 0.5f, 1.4f, 44, P606(8)},
    {"OPEN", "606", BB_KIND_OPEN_HAT, BB_K_TONE, "TONE", 0.5f, 1.4f, 84, P606(9)},
    {"CLOSED", "606", BB_KIND_CLOSED_HAT, BB_K_TONE, "TONE", 0.5f, 1.4f, 76, P606(10)},
    {"BASS", "110", BB_KIND_KICK, BB_K_TONE, "TONE", 0.4f, 2.5f, 64, P110(0)},
    {"SNARE", "110", BB_KIND_SNARE, BB_K_SNAPPY, "SNAP", 0.05f, 2.2f, 64, P110(1)},
    {"CLAP", "110", BB_KIND_CLAP, BB_K_SIZE, "SPREAD", 0.4f, 2.5f, 64, P110(6)},
    {"CYMBAL", "110", BB_KIND_CYMBAL, BB_K_TONE, "TONE", 0.5f, 1.4f, 44, P110(8)},
    {"OPEN", "110", BB_KIND_OPEN_HAT, BB_K_TONE, "TONE", 0.5f, 1.4f, 84, P110(9)},
    {"CLOSED", "110", BB_KIND_CLOSED_HAT, BB_K_TONE, "TONE", 0.5f, 1.4f, 76, P110(10)},
    {"SYN TOM", "SYN", BB_KIND_TOM, BB_K_SWEEP, "BEND", 0.05f, 2.5f, 64, PSY(0)},
    {"NOISE", "SYN", BB_KIND_SNARE, BB_K_SNAPPY, "SNAP", 0.05f, 2.2f, 64, PSY(1)},
    {"SYN BELL", "SYN", BB_KIND_BELL, BB_K_FM, "CLANG", 0.05f, 3.0f, 70, PSY(2)},
    /* hand percussion, then machinery, struck metal and things breaking */
    {"TIMBALE", "LATIN", BB_KIND_TOM, BB_K_SWEEP, "BEND", 0.05f, 3.0f, 70, PLA(0)},
    {"GUIRO", "LATIN", BB_KIND_BLOCK, BB_K_SIZE, "SPREAD", 0.4f, 2.5f, 40, PLA(1)},
    {"AGOGO", "LATIN", BB_KIND_BELL, BB_K_FM, "CLANG", 0.05f, 3.0f, 88, PLA(2)},
    {"CABASA", "LATIN", BB_KIND_CLOSED_HAT, BB_K_TONE, "TONE", 0.4f, 2.0f, 84, PLA(3)},
    {"SLAP", "LATIN", BB_KIND_RIM, BB_K_SNAPPY, "SNAP", 0.05f, 2.2f, 50, PLA(4)},
    {"CUICA", "LATIN", BB_KIND_BLOCK, BB_K_SWEEP, "BEND", 0.05f, 2.0f, 76, PLA(5)},
    {"TAMBOR", "LATIN", BB_KIND_RIM, BB_K_ATTACK, "CLICK", 0.05f, 3.0f, 80, PLA(6)},
    {"SURDO", "LATIN", BB_KIND_KICK, BB_K_TONE, "TONE", 0.4f, 2.5f, 64, PLA(7)},
    {"BLAST", "WRECK", BB_KIND_KICK, BB_K_TONE, "TONE", 0.3f, 2.5f, 64, PWR(0)},
    {"RUMBLE", "WRECK", BB_KIND_KICK, BB_K_TONE, "TONE", 0.4f, 3.0f, 64, PWR(1)},
    {"ANVIL", "WRECK", BB_KIND_BELL, BB_K_DETUNE, "CLANG", 0.75f, 1.3333f, 78, PWR(2)},
    {"PIPE", "WRECK", BB_KIND_BELL, BB_K_DETUNE, "CLANG", 0.75f, 1.3333f, 48, PWR(3)},
    {"SHEET", "WRECK", BB_KIND_CYMBAL, BB_K_TONE, "TONE", 0.4f, 2.5f, 40, PWR(4)},
    {"SMASH", "WRECK", BB_KIND_CYMBAL, BB_K_SIZE, "SPREAD", 0.4f, 2.5f, 90, PWR(5)},
    {"PISTON", "WRECK", BB_KIND_KICK, BB_K_SIZE, "SPREAD", 0.4f, 2.5f, 64, PWR(6)},
    {"RATCHET", "WRECK", BB_KIND_BLOCK, BB_K_SIZE, "SPREAD", 0.4f, 2.5f, 36, PWR(7)},
    {"STEAM", "WRECK", BB_KIND_OPEN_HAT, BB_K_TONE, "TONE", 0.4f, 2.0f, 86, PWR(8)},
    {"SERVO", "WRECK", BB_KIND_BLOCK, BB_K_FM, "CLANG", 0.05f, 3.0f, 30, PWR(9)},
    {"SPARK", "WRECK", BB_KIND_RIM, BB_K_ATTACK, "CLICK", 0.05f, 3.0f, 96, PWR(10)},
    /* ten more machines, 1931 to 1981; none measured */
    {"LO TONE", "1931", BB_KIND_BLOCK, BB_K_TONE, "TONE", 0.4f, 2.5f, 50, PXRH(0)},
    {"HI TONE", "1931", BB_KIND_BLOCK, BB_K_TONE, "TONE", 0.4f, 2.5f, 78, PXRH(1)},
    {"BASS", "SIDEMAN", BB_KIND_KICK, BB_K_TONE, "TONE", 0.4f, 2.5f, 64, PXSM(0)},
    {"TOM I", "SIDEMAN", BB_KIND_TOM, BB_K_SWEEP, "BEND", 0.05f, 3.0f, 44, PXSM(1)},
    {"TOM II", "SIDEMAN", BB_KIND_TOM, BB_K_SWEEP, "BEND", 0.05f, 3.0f, 84, PXSM(2)},
    {"TEMPLE I", "SIDEMAN", BB_KIND_BLOCK, BB_K_ATTACK, "CLICK", 0.05f, 3.0f, 40, PXSM(3)},
    {"BLOCK II", "SIDEMAN", BB_KIND_BLOCK, BB_K_ATTACK, "CLICK", 0.05f, 3.0f, 88, PXSM(4)},
    {"WOOD", "SIDEMAN", BB_KIND_BLOCK, BB_K_ATTACK, "CLICK", 0.05f, 3.0f, 72, PXSM(5)},
    {"CLAVES", "SIDEMAN", BB_KIND_RIM, BB_K_ATTACK, "CLICK", 0.05f, 3.0f, 80, PXSM(6)},
    {"MARACAS", "SIDEMAN", BB_KIND_CLOSED_HAT, BB_K_TONE, "TONE", 0.5f, 1.4f, 86, PXSM(7)},
    {"BRUSH", "SIDEMAN", BB_KIND_SNARE, BB_K_TONE, "TONE", 0.4f, 2.5f, 60, PXSM(8)},
    {"CYMBAL", "SIDEMAN", BB_KIND_CYMBAL, BB_K_TONE, "TONE", 0.5f, 1.4f, 44, PXSM(9)},
    {"BASS", "MINIPOPS", BB_KIND_KICK, BB_K_TONE, "TONE", 0.4f, 2.5f, 64, PXMP(0)},
    {"SNARE", "MINIPOPS", BB_KIND_SNARE, BB_K_SNAPPY, "SNAP", 0.05f, 2.2f, 64, PXMP(1)},
    {"RIM SHOT", "MINIPOPS", BB_KIND_RIM, BB_K_ATTACK, "CLICK", 0.05f, 3.0f, 78, PXMP(2)},
    {"QUIJADA", "MINIPOPS", BB_KIND_BLOCK, BB_K_SIZE, "SPREAD", 0.4f, 2.5f, 36, PXMP(3)},
    {"GUIRO", "MINIPOPS", BB_KIND_BLOCK, BB_K_SIZE, "SPREAD", 0.4f, 2.5f, 92, PXMP(4)},
    {"TAMBO", "MINIPOPS", BB_KIND_CLOSED_HAT, BB_K_TONE, "TONE", 0.5f, 1.4f, 80, PXMP(5)},
    {"CYMBAL", "MINIPOPS", BB_KIND_CYMBAL, BB_K_TONE, "TONE", 0.5f, 1.4f, 44, PXMP(6)},
    {"HI-HAT", "MINIPOPS", BB_KIND_CLOSED_HAT, BB_K_TONE, "TONE", 0.5f, 1.4f, 76, PXMP(7)},
    {"BASS", "ACE", BB_KIND_KICK, BB_K_TONE, "TONE", 0.4f, 2.5f, 64, PXAC(0)},
    {"SNARE", "ACE", BB_KIND_SNARE, BB_K_SNAPPY, "SNAP", 0.05f, 2.2f, 64, PXAC(1)},
    {"CYMBAL", "ACE", BB_KIND_CYMBAL, BB_K_TONE, "TONE", 0.5f, 1.4f, 44, PXAC(2)},
    {"CLAVES", "ACE", BB_KIND_RIM, BB_K_ATTACK, "CLICK", 0.05f, 3.0f, 80, PXAC(3)},
    {"COWBELL", "ACE", BB_KIND_BELL, BB_K_DETUNE, "CLANG", 0.75f, 1.3333f, 90, PXAC(4)},
    {"BASS", "77", BB_KIND_KICK, BB_K_TONE, "TONE", 0.4f, 2.5f, 64, PX77(0)},
    {"SNARE", "77", BB_KIND_SNARE, BB_K_SNAPPY, "SNAP", 0.05f, 2.2f, 64, PX77(1)},
    {"RIM SHOT", "77", BB_KIND_RIM, BB_K_ATTACK, "CLICK", 0.05f, 3.0f, 78, PX77(2)},
    {"LO CONGA", "77", BB_KIND_TOM, BB_K_ATTACK, "CLICK", 0.05f, 3.0f, 46, PX77(3)},
    {"LO BONGO", "77", BB_KIND_TOM, BB_K_ATTACK, "CLICK", 0.05f, 3.0f, 58, PX77(4)},
    {"HI BONGO", "77", BB_KIND_TOM, BB_K_ATTACK, "CLICK", 0.05f, 3.0f, 74, PX77(5)},
    {"COWBELL", "77", BB_KIND_BELL, BB_K_DETUNE, "CLANG", 0.75f, 1.3333f, 94, PX77(6)},
    {"TAMBO", "77", BB_KIND_CLOSED_HAT, BB_K_TONE, "TONE", 0.5f, 1.4f, 80, PX77(7)},
    {"CYMBAL", "77", BB_KIND_CYMBAL, BB_K_TONE, "TONE", 0.5f, 1.4f, 44, PX77(8)},
    {"HI-HAT", "77", BB_KIND_CLOSED_HAT, BB_K_TONE, "TONE", 0.5f, 1.4f, 76, PX77(9)},
    {"GUIRO", "77", BB_KIND_BLOCK, BB_K_SIZE, "SPREAD", 0.4f, 2.5f, 92, PX77(10)},
    {"BASS", "KR", BB_KIND_KICK, BB_K_TONE, "TONE", 0.4f, 2.5f, 64, PXKR(0)},
    {"SNARE", "KR", BB_KIND_SNARE, BB_K_SNAPPY, "SNAP", 0.05f, 2.2f, 64, PXKR(1)},
    {"RIM SHOT", "KR", BB_KIND_RIM, BB_K_ATTACK, "CLICK", 0.05f, 3.0f, 78, PXKR(2)},
    {"LO CONGA", "KR", BB_KIND_TOM, BB_K_ATTACK, "CLICK", 0.05f, 3.0f, 46, PXKR(3)},
    {"HI CONGA", "KR", BB_KIND_TOM, BB_K_ATTACK, "CLICK", 0.05f, 3.0f, 74, PXKR(4)},
    {"CLAVES", "KR", BB_KIND_RIM, BB_K_ATTACK, "CLICK", 0.05f, 3.0f, 80, PXKR(5)},
    {"COWBELL", "KR", BB_KIND_BELL, BB_K_DETUNE, "CLANG", 0.75f, 1.3333f, 94, PXKR(6)},
    {"TOM TOM", "KR", BB_KIND_TOM, BB_K_SWEEP, "BEND", 0.05f, 3.0f, 64, PXKR(7)},
    {"CYMBAL", "KR", BB_KIND_CYMBAL, BB_K_TONE, "TONE", 0.5f, 1.4f, 44, PXKR(8)},
    {"OPEN", "KR", BB_KIND_OPEN_HAT, BB_K_TONE, "TONE", 0.5f, 1.4f, 84, PXKR(9)},
    {"CLOSED", "KR", BB_KIND_CLOSED_HAT, BB_K_TONE, "TONE", 0.5f, 1.4f, 76, PXKR(10)},
    {"FALL", "SPACE", BB_KIND_TOM, BB_K_SWEEP, "BEND", 0.05f, 3.0f, 64, PXSP(0)},
    {"RISE", "SPACE", BB_KIND_BLOCK, BB_K_SWEEP, "BEND", 0.05f, 3.0f, 70, PXSP(1)},
    {"CRASH", "SPACE", BB_KIND_SNARE, BB_K_SNAPPY, "SNAP", 0.05f, 2.2f, 60, PXSP(2)},
    {"CROWD", "CLAPTRAP", BB_KIND_CLAP, BB_K_SIZE, "SPREAD", 0.4f, 2.5f, 64, PXCT(0)},
    {"CRASH", "CLAPTRAP", BB_KIND_CYMBAL, BB_K_TONE, "TONE", 0.5f, 1.4f, 50, PXCT(1)},
    {"BASS", "55", BB_KIND_KICK, BB_K_TONE, "TONE", 0.4f, 2.5f, 64, PX55(0)},
    {"SNARE", "55", BB_KIND_SNARE, BB_K_SNAPPY, "SNAP", 0.05f, 2.2f, 64, PX55(1)},
    {"RIM SHOT", "55", BB_KIND_RIM, BB_K_ATTACK, "CLICK", 0.05f, 3.0f, 78, PX55(2)},
    {"HI-HAT", "55", BB_KIND_CLOSED_HAT, BB_K_TONE, "TONE", 0.5f, 1.4f, 76, PX55(3)},
    {"KICK", "SYNSONIC", BB_KIND_KICK, BB_K_ATTACK, "CLICK", 0.05f, 3.0f, 64, PXSY(0)},
    {"TOM", "SYNSONIC", BB_KIND_TOM, BB_K_SWEEP, "BEND", 0.05f, 3.0f, 64, PXSY(1)},
    {"SNARE", "SYNSONIC", BB_KIND_SNARE, BB_K_TONE, "TONE", 0.4f, 2.5f, 64, PXSY(2)},
    {"CYMBAL", "SYNSONIC", BB_KIND_CYMBAL, BB_K_TONE, "TONE", 0.5f, 1.4f, 44, PXSY(3)},
    {"HI-HAT", "SYNSONIC", BB_KIND_CLOSED_HAT, BB_K_TONE, "TONE", 0.5f, 1.4f, 76, PXSY(4)},
    {"BASS", "66", BB_KIND_KICK, BB_K_TONE, "TONE", 0.4f, 2.5f, 64, P66(0)},
    {"SNARE", "66", BB_KIND_SNARE, BB_K_SNAPPY, "SNAP", 0.05f, 2.2f, 64, P66(1)},
    {"HI-HAT", "66", BB_KIND_CLOSED_HAT, BB_K_TONE, "TONE", 0.5f, 1.4f, 76, P66(2)},
    {"DIVE", "SYNARE", BB_KIND_TOM, BB_K_SWEEP, "BEND", 0.05f, 3.0f, 64, PSN3(0)},
    {"TOM", "SYNARE", BB_KIND_TOM, BB_K_SWEEP, "BEND", 0.05f, 3.0f, 56, PSN3(1)},
    {"BLAST", "SYNARE", BB_KIND_SNARE, BB_K_TONE, "TONE", 0.4f, 2.5f, 64, PSN3(2)},
    {"BELL", "SYNARE", BB_KIND_BELL, BB_K_DETUNE, "CLANG", 0.75f, 1.3333f, 80, PSN3(3)},
    {"PO", "VL-1", BB_KIND_KICK, BB_K_ATTACK, "CLICK", 0.05f, 3.0f, 64, PVL(0)},
    {"PI", "VL-1", BB_KIND_RIM, BB_K_ATTACK, "CLICK", 0.05f, 3.0f, 72, PVL(1)},
    {"SHA", "VL-1", BB_KIND_SNARE, BB_K_TONE, "TONE", 0.5f, 1.4f, 60, PVL(2)},
    {"BASS", "88", BB_KIND_KICK, BB_K_TONE, "TONE", 0.4f, 2.5f, 64, P88(0)},
    {"SNARE", "88", BB_KIND_SNARE, BB_K_SNAPPY, "SNAP", 0.05f, 2.2f, 64, P88(1)},
    {"HI-HAT", "88", BB_KIND_CLOSED_HAT, BB_K_TONE, "TONE", 0.5f, 1.4f, 76, P88(2)},
    {"CYMBAL", "88", BB_KIND_OPEN_HAT, BB_K_TONE, "TONE", 0.5f, 1.4f, 50, P88(3)},
    {"BASS", "MR10", BB_KIND_KICK, BB_K_TONE, "TONE", 0.4f, 2.5f, 64, PMR(0)},
    {"SNARE", "MR10", BB_KIND_SNARE, BB_K_SNAPPY, "SNAP", 0.05f, 2.2f, 64, PMR(1)},
    {"LOW TOM", "MR10", BB_KIND_TOM, BB_K_SWEEP, "BEND", 0.05f, 3.0f, 48, PMR(2)},
    {"HI TOM", "MR10", BB_KIND_TOM, BB_K_SWEEP, "BEND", 0.05f, 3.0f, 80, PMR(3)},
    {"CYMBAL", "MR10", BB_KIND_CYMBAL, BB_K_TONE, "TONE", 0.5f, 1.4f, 44, PMR(4)},
    {"BASS", "KPR", BB_KIND_KICK, BB_K_TONE, "TONE", 0.4f, 2.5f, 64, PKP(0)},
    {"SNARE", "KPR", BB_KIND_SNARE, BB_K_SNAPPY, "SNAP", 0.05f, 2.2f, 64, PKP(1)},
    {"LOW TOM", "KPR", BB_KIND_TOM, BB_K_SWEEP, "BEND", 0.05f, 3.0f, 48, PKP(2)},
    {"HI TOM", "KPR", BB_KIND_TOM, BB_K_SWEEP, "BEND", 0.05f, 3.0f, 80, PKP(3)},
    {"CLOSED", "KPR", BB_KIND_CLOSED_HAT, BB_K_TONE, "TONE", 0.5f, 1.4f, 76, PKP(4)},
    {"OPEN", "KPR", BB_KIND_OPEN_HAT, BB_K_TONE, "TONE", 0.5f, 1.4f, 76, PKP(5)},
    {"CYMBAL", "KPR", BB_KIND_CYMBAL, BB_K_TONE, "TONE", 0.5f, 1.4f, 40, PKP(6)},
    {"CLAP", "KPR", BB_KIND_CLAP, BB_K_SIZE, "SPREAD", 0.4f, 2.5f, 64, PKP(7)},
    /* from here on, new engines go at the end whatever their machine: a kept set holds its engines by number */
    {"OPEN", "77", BB_KIND_OPEN_HAT, BB_K_TONE, "TONE", 0.5f, 1.4f, 76, &bb_patch_77_open_hat, bb_machine_77.metal_hz},
    {"OPEN", "66", BB_KIND_OPEN_HAT, BB_K_TONE, "TONE", 0.5f, 1.4f, 76, &bb_patch_66_open_hat, bb_machine_66.metal_hz},
    /* NORTH (Build 40): one oscillator moved while it sounds, one band of noise, a drive. Ours, to a recipe. */
    {"THUD", "NORTH", BB_KIND_KICK, BB_K_SWEEP, "DROP", 0.05f, 3.0f, 64, PNO(0)},
    {"GRIT", "NORTH", BB_KIND_KICK, BB_K_TONE, "TONE", 0.4f, 3.0f, 64, PNO(1)},
    {"SNAP", "NORTH", BB_KIND_SNARE, BB_K_TONE, "TONE", 0.4f, 2.5f, 64, PNO(2)},
    {"BLIP", "NORTH", BB_KIND_RIM, BB_K_SWEEP, "BEND", 0.05f, 2.0f, 76, PNO(3)},
    {"FLAM", "NORTH", BB_KIND_CLAP, BB_K_TONE, "TONE", 0.4f, 2.5f, 64, PNO(4)},
    {"TSK", "NORTH", BB_KIND_CLOSED_HAT, BB_K_FM, "BITE", 0.05f, 3.0f, 76, PNO(5)},
    {"TSSH", "NORTH", BB_KIND_OPEN_HAT, BB_K_FM, "BITE", 0.05f, 3.0f, 76, PNO(6)},
    {"BOING", "NORTH", BB_KIND_TOM, BB_K_SWEEP, "BEND", 0.05f, 3.0f, 52, PNO(7)},
    {"WOB", "NORTH", BB_KIND_BLOCK, BB_K_FM, "WOBBLE", 0.05f, 3.0f, 60, PNO(8)},
    {"SPRAY", "NORTH", BB_KIND_CYMBAL, BB_K_TONE, "TONE", 0.4f, 2.0f, 76, PNO(9)},
    {"PING", "NORTH", BB_KIND_BELL, BB_K_FM, "BITE", 0.05f, 3.0f, 80, PNO(10)},
    /* BENCH (Build 41): homemade sources doing duty as drums */
    {"HUM", "BENCH", BB_KIND_KICK, BB_K_TONE, "TONE", 0.4f, 3.0f, 64, PBE(0)},
    {"STATIC", "BENCH", BB_KIND_SNARE, BB_K_TONE, "TONE", 0.4f, 2.5f, 64, PBE(1)},
    {"RELAY", "BENCH", BB_KIND_RIM, BB_K_ATTACK, "CLICK", 0.05f, 2.0f, 76, PBE(2)},
    {"SPARK", "BENCH", BB_KIND_CLAP, BB_K_TONE, "TONE", 0.4f, 2.5f, 64, PBE(3)},
    {"CRACKLE", "BENCH", BB_KIND_CLOSED_HAT, BB_K_TONE, "TONE", 0.5f, 1.6f, 76, PBE(4)},
    {"RADIO", "BENCH", BB_KIND_OPEN_HAT, BB_K_SWEEP, "SLIDE", 0.05f, 3.0f, 76, PBE(5)},
    {"TWIN-T", "BENCH", BB_KIND_TOM, BB_K_ATTACK, "CLICK", 0.05f, 4.0f, 52, PBE(6)},
    {"NEON", "BENCH", BB_KIND_BLOCK, BB_K_TONE, "TONE", 0.4f, 2.5f, 60, PBE(7)},
    {"TEST", "BENCH", BB_KIND_BELL, BB_K_ATTACK, "KEY", 0.05f, 4.0f, 80, PBE(8)},
    {"DOORBELL", "BENCH", BB_KIND_BELL, BB_K_DETUNE, "CLANG", 0.75f, 1.3333f, 84, PBE(9)},
    {"WIRE", "BENCH", BB_KIND_CYMBAL, BB_K_TONE, "TONE", 0.4f, 2.0f, 76, PBE(10)},
    /* NIKOLA (Build 44): Tesla's apparatus, as the drum machine he never built */
    {"QUAKE", "NIKOLA", BB_KIND_KICK, BB_K_TONE, "TONE", 0.4f, 3.0f, 64, PNK(0)},
    {"GAP", "NIKOLA", BB_KIND_SNARE, BB_K_TONE, "TONE", 0.4f, 2.5f, 64, PNK(1)},
    {"BREAKER", "NIKOLA", BB_KIND_RIM, BB_K_ATTACK, "CLICK", 0.05f, 2.0f, 76, PNK(2)},
    {"ROTARY", "NIKOLA", BB_KIND_CLAP, BB_K_TONE, "TONE", 0.4f, 2.5f, 64, PNK(3)},
    {"BRUSH", "NIKOLA", BB_KIND_CLOSED_HAT, BB_K_TONE, "TONE", 0.5f, 1.6f, 76, PNK(4)},
    {"STREAM", "NIKOLA", BB_KIND_OPEN_HAT, BB_K_TONE, "TONE", 0.5f, 1.6f, 76, PNK(5)},
    {"TURBINE", "NIKOLA", BB_KIND_TOM, BB_K_SWEEP, "SLIDE", 0.05f, 3.0f, 52, PNK(6)},
    {"EGG", "NIKOLA", BB_KIND_BLOCK, BB_K_DETUNE, "CLANG", 0.75f, 1.3333f, 60, PNK(7)},
    {"STANDING", "NIKOLA", BB_KIND_BELL, BB_K_DETUNE, "CLANG", 0.75f, 1.3333f, 80, PNK(8)},
    {"TOWER", "NIKOLA", BB_KIND_CYMBAL, BB_K_TONE, "TONE", 0.4f, 2.0f, 76, PNK(9)},
    {"LAMP", "NIKOLA", BB_KIND_BELL, BB_K_TONE, "TONE", 0.4f, 2.0f, 84, PNK(10)},
    /* BELL (Build 44): Alexander Graham Bell's apparatus, against NIKOLA */
    {"GALLOWS", "BELL", BB_KIND_KICK, BB_K_TONE, "TONE", 0.4f, 3.0f, 64, PAB(0)},
    {"LIQUID", "BELL", BB_KIND_SNARE, BB_K_TONE, "TONE", 0.4f, 2.5f, 64, PAB(1)},
    {"REED", "BELL", BB_KIND_RIM, BB_K_ATTACK, "CLICK", 0.05f, 2.0f, 76, PAB(2)},
    {"CHOPPER", "BELL", BB_KIND_CLAP, BB_K_TONE, "TONE", 0.4f, 2.5f, 64, PAB(3)},
    {"WAX", "BELL", BB_KIND_CLOSED_HAT, BB_K_TONE, "TONE", 0.5f, 1.6f, 76, PAB(4)},
    {"GROOVE", "BELL", BB_KIND_OPEN_HAT, BB_K_TONE, "TONE", 0.5f, 1.6f, 76, PAB(5)},
    {"FORK", "BELL", BB_KIND_TOM, BB_K_ATTACK, "CLICK", 0.05f, 4.0f, 52, PAB(6)},
    {"BALANCE", "BELL", BB_KIND_BLOCK, BB_K_SWEEP, "SLIDE", 0.05f, 3.0f, 60, PAB(7)},
    {"PARTIALS", "BELL", BB_KIND_BELL, BB_K_DETUNE, "CLANG", 0.75f, 1.3333f, 80, PAB(8)},
    {"LINE", "BELL", BB_KIND_CYMBAL, BB_K_TONE, "TONE", 0.4f, 2.0f, 76, PAB(9)},
    {"RINGER", "BELL", BB_KIND_BELL, BB_K_TONE, "TONE", 0.4f, 2.0f, 84, PAB(10)},
    /* Big Beat's FM percussion bank (voice/generated/bb_fm6_drums.h, from tools/gen_fm6_drums.py) on the six-operator
     * FM renderer. They are ordinary engines of the ordinary kinds, from the machine "FM": ALGO reaches the kind,
     * PRESETS reaches them within it. Added at the END (26 November 2026); their order here never changes.
     * TWENTY-ONE of the bank's thirty-one were first added here. Build 64 widens the live engine index and adds
     * the remaining ten at the end. Saved sets keep an eight-byte pad record: v9 stores engine bit 8 in the
     * otherwise-unused high bit of the LFO target byte. */
    {"FM KICK", "FM", BB_KIND_KICK, BB_K_TONE, "PUNCH", 0.5f, 2.0f, 64, 0, 0, BB_FM6_DRUM[0]},
    {"FM SNR", "FM", BB_KIND_SNARE, BB_K_TONE, "SNAP", 0.5f, 2.0f, 64, 0, 0, BB_FM6_DRUM[1]},
    {"FM COW", "FM", BB_KIND_BELL, BB_K_TONE, "CLANG", 0.5f, 2.0f, 94, 0, 0, BB_FM6_DRUM[2]},
    {"FM TOM", "FM", BB_KIND_TOM, BB_K_TONE, "BEND", 0.5f, 2.0f, 64, 0, 0, BB_FM6_DRUM[3]},
    {"FM CLAP", "FM", BB_KIND_CLAP, BB_K_TONE, "SPREAD", 0.5f, 2.0f, 64, 0, 0, BB_FM6_DRUM[4]},
    {"FM HAT", "FM", BB_KIND_CLOSED_HAT, BB_K_TONE, "TONE", 0.5f, 2.0f, 76, 0, 0, BB_FM6_DRUM[5]},
    {"FM CYM", "FM", BB_KIND_CYMBAL, BB_K_TONE, "TONE", 0.5f, 2.0f, 44, 0, 0, BB_FM6_DRUM[6]},
    {"FM BELL", "FM", BB_KIND_BELL, BB_K_TONE, "CLANG", 0.5f, 2.0f, 80, 0, 0, BB_FM6_DRUM[10]},
    {"FM FLEX", "FM", BB_KIND_KICK, BB_K_TONE, "PUNCH", 0.5f, 2.0f, 64, 0, 0, BB_FM6_DRUM[11]},
    {"FM ZAP", "FM", BB_KIND_SNARE, BB_K_TONE, "SNAP", 0.5f, 2.0f, 64, 0, 0, BB_FM6_DRUM[12]},
    {"FM DROP", "FM", BB_KIND_TOM, BB_K_TONE, "BEND", 0.5f, 2.0f, 52, 0, 0, BB_FM6_DRUM[13]},
    {"FM POP", "FM", BB_KIND_CLAP, BB_K_TONE, "SPREAD", 0.5f, 2.0f, 72, 0, 0, BB_FM6_DRUM[14]},
    {"FM GLASS", "FM", BB_KIND_BELL, BB_K_TONE, "CLANG", 0.5f, 2.0f, 84, 0, 0, BB_FM6_DRUM[17]},
    {"FM STEEL", "FM", BB_KIND_BELL, BB_K_TONE, "CLANG", 0.5f, 2.0f, 72, 0, 0, BB_FM6_DRUM[18]},
    {"FM SUB", "FM", BB_KIND_KICK, BB_K_TONE, "PUNCH", 0.5f, 2.0f, 64, 0, 0, BB_FM6_DRUM[20]},
    {"FM BOOM", "FM", BB_KIND_KICK, BB_K_TONE, "PUNCH", 0.5f, 2.0f, 64, 0, 0, BB_FM6_DRUM[21]},
    {"FM DIVE", "FM", BB_KIND_KICK, BB_K_TONE, "PUNCH", 0.5f, 2.0f, 64, 0, 0, BB_FM6_DRUM[22]},
    {"FM ANVIL", "FM", BB_KIND_CYMBAL, BB_K_TONE, "TONE", 0.5f, 2.0f, 50, 0, 0, BB_FM6_DRUM[23]},
    {"FM TANK", "FM", BB_KIND_BELL, BB_K_TONE, "CLANG", 0.5f, 2.0f, 58, 0, 0, BB_FM6_DRUM[25]},
    {"FM GRIT", "FM", BB_KIND_SNARE, BB_K_TONE, "SNAP", 0.5f, 2.0f, 64, 0, 0, BB_FM6_DRUM[29]},
    {"FM HISS", "FM", BB_KIND_OPEN_HAT, BB_K_TONE, "TONE", 0.5f, 2.0f, 84, 0, 0, BB_FM6_DRUM[30]},
    {"FM FLOOR", "FM", BB_KIND_TOM, BB_K_TONE, "BEND", 0.5f, 2.0f, 52, 0, 0, BB_FM6_DRUM[7]},
    {"FM HIGH", "FM", BB_KIND_TOM, BB_K_TONE, "BEND", 0.5f, 2.0f, 80, 0, 0, BB_FM6_DRUM[8]},
    {"FM BLOCK", "FM", BB_KIND_BLOCK, BB_K_TONE, "TONE", 0.5f, 2.0f, 60, 0, 0, BB_FM6_DRUM[9]},
    {"FM PVC", "FM", BB_KIND_CLAP, BB_K_TONE, "SPREAD", 0.5f, 2.0f, 64, 0, 0, BB_FM6_DRUM[15]},
    {"FM FIZZ", "FM", BB_KIND_CLOSED_HAT, BB_K_TONE, "TONE", 0.5f, 2.0f, 76, 0, 0, BB_FM6_DRUM[16]},
    {"FM LATEX", "FM", BB_KIND_CLAP, BB_K_TONE, "SPREAD", 0.5f, 2.0f, 64, 0, 0, BB_FM6_DRUM[19]},
    {"FM PIPE", "FM", BB_KIND_CYMBAL, BB_K_TONE, "TONE", 0.5f, 2.0f, 50, 0, 0, BB_FM6_DRUM[24]},
    {"FM WIRE", "FM", BB_KIND_SNARE, BB_K_TONE, "SNAP", 0.5f, 2.0f, 64, 0, 0, BB_FM6_DRUM[26]},
    {"FM SLAP", "FM", BB_KIND_CLAP, BB_K_TONE, "SPREAD", 0.5f, 2.0f, 64, 0, 0, BB_FM6_DRUM[27]},
    {"FM TICK", "FM", BB_KIND_CLOSED_HAT, BB_K_TONE, "TONE", 0.5f, 2.0f, 76, 0, 0, BB_FM6_DRUM[28]},
    /* Build 66: alternatives for listening against the measured originals, never substituted into a kit. */
    {"SNR WIRE", "808 +", BB_KIND_SNARE, BB_K_SNAPPY, "SNAPPY", 0.05f, 2.2f, 64, &bb_patch_808_snare_wire, bb_machine_808.metal_hz},
    {"HALL CLAP", "808 +", BB_KIND_CLAP, BB_K_SIZE, "SPREAD", 0.4f, 2.5f, 64, &bb_patch_808_clap_room, bb_machine_808.metal_hz},
    /* Build 68: the FM history kits (docs/research/FM-HISTORY-KITS-20261127.md): forty-six voices of the FM bank,
     * 31 to 76, each from a documented person, paper or machine. Added at the end: engine numbers never change. */
    {"KICK 73", "FM", BB_KIND_KICK, BB_K_TONE, "PUNCH", 0.5f, 2.0f, 64, 0, 0, BB_FM6_DRUM[31]},
    {"SNARE 73", "FM", BB_KIND_SNARE, BB_K_TONE, "SNAP", 0.5f, 2.0f, 64, 0, 0, BB_FM6_DRUM[32]},
    {"WOOD 73", "FM", BB_KIND_BLOCK, BB_K_TONE, "TONE", 0.5f, 2.0f, 60, 0, 0, BB_FM6_DRUM[33]},
    {"HAT 73", "FM", BB_KIND_CLOSED_HAT, BB_K_TONE, "TONE", 0.5f, 2.0f, 76, 0, 0, BB_FM6_DRUM[34]},
    {"RIDE 73", "FM", BB_KIND_CYMBAL, BB_K_TONE, "TONE", 0.5f, 2.0f, 48, 0, 0, BB_FM6_DRUM[35]},
    {"TOM 73", "FM", BB_KIND_TOM, BB_K_TONE, "BEND", 0.5f, 2.0f, 64, 0, 0, BB_FM6_DRUM[36]},
    {"GONG 73", "FM", BB_KIND_CYMBAL, BB_K_TONE, "TONE", 0.5f, 2.0f, 48, 0, 0, BB_FM6_DRUM[37]},
    {"SY KICK", "FM", BB_KIND_KICK, BB_K_TONE, "PUNCH", 0.5f, 2.0f, 64, 0, 0, BB_FM6_DRUM[38]},
    {"SY TOM", "FM", BB_KIND_TOM, BB_K_TONE, "BEND", 0.5f, 2.0f, 64, 0, 0, BB_FM6_DRUM[39]},
    {"SY UP", "FM", BB_KIND_TOM, BB_K_TONE, "BEND", 0.5f, 2.0f, 64, 0, 0, BB_FM6_DRUM[40]},
    {"SY METAL", "FM", BB_KIND_BELL, BB_K_TONE, "CLANG", 0.5f, 2.0f, 80, 0, 0, BB_FM6_DRUM[41]},
    {"SY CLANG", "FM", BB_KIND_CYMBAL, BB_K_TONE, "TONE", 0.5f, 2.0f, 48, 0, 0, BB_FM6_DRUM[42]},
    {"SY THIN", "FM", BB_KIND_CLAP, BB_K_TONE, "SPREAD", 0.5f, 2.0f, 64, 0, 0, BB_FM6_DRUM[43]},
    {"SY SNARE", "FM", BB_KIND_SNARE, BB_K_TONE, "SNAP", 0.5f, 2.0f, 64, 0, 0, BB_FM6_DRUM[44]},
    {"SY HAT", "FM", BB_KIND_CLOSED_HAT, BB_K_TONE, "TONE", 0.5f, 2.0f, 76, 0, 0, BB_FM6_DRUM[45]},
    {"SY VIBE", "FM", BB_KIND_BELL, BB_K_TONE, "CLANG", 0.5f, 2.0f, 80, 0, 0, BB_FM6_DRUM[46]},
    {"SYNARE", "FM", BB_KIND_TOM, BB_K_TONE, "BEND", 0.5f, 2.0f, 64, 0, 0, BB_FM6_DRUM[47]},
    {"DX KICK", "FM", BB_KIND_KICK, BB_K_TONE, "PUNCH", 0.5f, 2.0f, 64, 0, 0, BB_FM6_DRUM[48]},
    {"DX SNR", "FM", BB_KIND_SNARE, BB_K_TONE, "SNAP", 0.5f, 2.0f, 64, 0, 0, BB_FM6_DRUM[49]},
    {"MARIMBA", "FM", BB_KIND_BELL, BB_K_TONE, "CLANG", 0.5f, 2.0f, 80, 0, 0, BB_FM6_DRUM[50]},
    {"XYLO", "FM", BB_KIND_BELL, BB_K_TONE, "CLANG", 0.5f, 2.0f, 80, 0, 0, BB_FM6_DRUM[51]},
    {"TIMPANI", "FM", BB_KIND_TOM, BB_K_TONE, "BEND", 0.5f, 2.0f, 64, 0, 0, BB_FM6_DRUM[52]},
    {"STEELPAN", "FM", BB_KIND_BELL, BB_K_TONE, "CLANG", 0.5f, 2.0f, 80, 0, 0, BB_FM6_DRUM[53]},
    {"TUBEBELL", "FM", BB_KIND_BELL, BB_K_TONE, "CLANG", 0.5f, 2.0f, 80, 0, 0, BB_FM6_DRUM[54]},
    {"OPL KICK", "FM", BB_KIND_KICK, BB_K_TONE, "PUNCH", 0.5f, 2.0f, 64, 0, 0, BB_FM6_DRUM[55]},
    {"OPL SNR", "FM", BB_KIND_SNARE, BB_K_TONE, "SNAP", 0.5f, 2.0f, 64, 0, 0, BB_FM6_DRUM[56]},
    {"OPL TOM", "FM", BB_KIND_TOM, BB_K_TONE, "BEND", 0.5f, 2.0f, 64, 0, 0, BB_FM6_DRUM[57]},
    {"OPL CYM", "FM", BB_KIND_CYMBAL, BB_K_TONE, "TONE", 0.5f, 2.0f, 48, 0, 0, BB_FM6_DRUM[58]},
    {"OPL HAT", "FM", BB_KIND_CLOSED_HAT, BB_K_TONE, "TONE", 0.5f, 2.0f, 76, 0, 0, BB_FM6_DRUM[59]},
    {"OPL CLAP", "FM", BB_KIND_CLAP, BB_K_TONE, "SPREAD", 0.5f, 2.0f, 64, 0, 0, BB_FM6_DRUM[60]},
    {"OPL BELL", "FM", BB_KIND_BELL, BB_K_TONE, "CLANG", 0.5f, 2.0f, 80, 0, 0, BB_FM6_DRUM[61]},
    {"YM KICK", "FM", BB_KIND_KICK, BB_K_TONE, "PUNCH", 0.5f, 2.0f, 64, 0, 0, BB_FM6_DRUM[62]},
    {"YM SNR", "FM", BB_KIND_SNARE, BB_K_TONE, "SNAP", 0.5f, 2.0f, 64, 0, 0, BB_FM6_DRUM[63]},
    {"YM RIM", "FM", BB_KIND_BLOCK, BB_K_TONE, "TONE", 0.5f, 2.0f, 60, 0, 0, BB_FM6_DRUM[64]},
    {"YM CLAP", "FM", BB_KIND_CLAP, BB_K_TONE, "SPREAD", 0.5f, 2.0f, 64, 0, 0, BB_FM6_DRUM[65]},
    {"YM HAT", "FM", BB_KIND_CLOSED_HAT, BB_K_TONE, "TONE", 0.5f, 2.0f, 76, 0, 0, BB_FM6_DRUM[66]},
    {"YM BELL", "FM", BB_KIND_BELL, BB_K_TONE, "CLANG", 0.5f, 2.0f, 80, 0, 0, BB_FM6_DRUM[67]},
    {"EFM BD", "FM", BB_KIND_KICK, BB_K_TONE, "PUNCH", 0.5f, 2.0f, 64, 0, 0, BB_FM6_DRUM[68]},
    {"EFM SD", "FM", BB_KIND_SNARE, BB_K_TONE, "SNAP", 0.5f, 2.0f, 64, 0, 0, BB_FM6_DRUM[69]},
    {"CONGA", "FM", BB_KIND_TOM, BB_K_TONE, "BEND", 0.5f, 2.0f, 64, 0, 0, BB_FM6_DRUM[70]},
    {"ATK TOM", "FM", BB_KIND_TOM, BB_K_TONE, "BEND", 0.5f, 2.0f, 64, 0, 0, BB_FM6_DRUM[71]},
    {"RATTLE", "FM", BB_KIND_CLOSED_HAT, BB_K_TONE, "TONE", 0.5f, 2.0f, 76, 0, 0, BB_FM6_DRUM[72]},
    {"EFM HH", "FM", BB_KIND_CLOSED_HAT, BB_K_TONE, "TONE", 0.5f, 2.0f, 76, 0, 0, BB_FM6_DRUM[73]},
    {"LOG LOW", "FM", BB_KIND_TOM, BB_K_TONE, "BEND", 0.5f, 2.0f, 64, 0, 0, BB_FM6_DRUM[74]},
    {"LOG HIGH", "FM", BB_KIND_TOM, BB_K_TONE, "BEND", 0.5f, 2.0f, 64, 0, 0, BB_FM6_DRUM[75]},
    {"SHAKER", "FM", BB_KIND_CLOSED_HAT, BB_K_TONE, "TONE", 0.5f, 2.0f, 76, 0, 0, BB_FM6_DRUM[76]},
    /* Build 69: the RISSET kit's voices, 77 to 83 */
    {"BELL 69", "FM", BB_KIND_BELL, BB_K_TONE, "CLANG", 0.5f, 2.0f, 80, 0, 0, BB_FM6_DRUM[77]},
    {"DRUM 69", "FM", BB_KIND_TOM, BB_K_TONE, "BEND", 0.5f, 2.0f, 64, 0, 0, BB_FM6_DRUM[78]},
    {"SNARE 69", "FM", BB_KIND_SNARE, BB_K_TONE, "SNAP", 0.5f, 2.0f, 64, 0, 0, BB_FM6_DRUM[79]},
    {"METAL 69", "FM", BB_KIND_BELL, BB_K_TONE, "CLANG", 0.5f, 2.0f, 80, 0, 0, BB_FM6_DRUM[80]},
    {"KICK 69", "FM", BB_KIND_KICK, BB_K_TONE, "PUNCH", 0.5f, 2.0f, 64, 0, 0, BB_FM6_DRUM[81]},
    {"HAT 69", "FM", BB_KIND_CLOSED_HAT, BB_K_TONE, "TONE", 0.5f, 2.0f, 76, 0, 0, BB_FM6_DRUM[82]},
    {"FM 68", "FM", BB_KIND_CYMBAL, BB_K_TONE, "TONE", 0.5f, 2.0f, 48, 0, 0, BB_FM6_DRUM[83]},
    /* Build 70 (D8): four more 808 alternatives, for listening beside the originals; in no factory kit */
    {"SOFT RIM", "808 +", BB_KIND_RIM, BB_K_ATTACK, "CLICK", 0.05f, 4.0f, 78, &bb_patch_808_rim_soft, bb_machine_808.metal_hz},
    {"CB RING", "808 +", BB_KIND_BELL, BB_K_DETUNE, "CLANG", 0.75f, 1.3333f, 94, &bb_patch_808_cowbell_ring, bb_machine_808.metal_hz},
    {"LO SKIN", "808 +", BB_KIND_TOM, BB_K_SWEEP, "BEND", 0.05f, 3.0f, 40, &bb_patch_808_low_skin, bb_machine_808.metal_hz},
    {"MID SKIN", "808 +", BB_KIND_TOM, BB_K_SWEEP, "BEND", 0.05f, 3.0f, 64, &bb_patch_808_mid_skin, bb_machine_808.metal_hz},
    /* Build 76: the FM-1's own factory percussion, M-VAVE's V15 bank as shipped (data/fm1-factory/README.md) */
    {"BOWOAN", "FM-1", BB_KIND_BLOCK, BB_K_TONE, "TONE", 0.5f, 2.0f, 64, 0, 0, BB_FM6_DRUM[84]},
    {"BD WHO", "FM-1", BB_KIND_KICK, BB_K_TONE, "PUNCH", 0.5f, 2.0f, 64, 0, 0, BB_FM6_DRUM[85]},
    {"BLOCK", "FM-1", BB_KIND_BLOCK, BB_K_TONE, "TONE", 0.5f, 2.0f, 64, 0, 0, BB_FM6_DRUM[86]},
    {"FROGBELL", "FM-1", BB_KIND_BELL, BB_K_TONE, "TONE", 0.5f, 2.0f, 64, 0, 0, BB_FM6_DRUM[87]},
    {"E GONG", "FM-1", BB_KIND_BELL, BB_K_TONE, "TONE", 0.5f, 2.0f, 64, 0, 0, BB_FM6_DRUM[88]},
    {"TORIM", "FM-1", BB_KIND_TOM, BB_K_TONE, "BEND", 0.5f, 2.0f, 64, 0, 0, BB_FM6_DRUM[89]},
    {"MONO M", "FM-1", BB_KIND_BLOCK, BB_K_TONE, "TONE", 0.5f, 2.0f, 64, 0, 0, BB_FM6_DRUM[90]},
    {"TIBET", "FM-1", BB_KIND_BELL, BB_K_TONE, "TONE", 0.5f, 2.0f, 64, 0, 0, BB_FM6_DRUM[91]},
    {"LOG", "FM-1", BB_KIND_TOM, BB_K_TONE, "BEND", 0.5f, 2.0f, 64, 0, 0, BB_FM6_DRUM[92]},
    {"COWBELL", "FM-1", BB_KIND_BELL, BB_K_TONE, "TONE", 0.5f, 2.0f, 64, 0, 0, BB_FM6_DRUM[93]},
    {"FINGER", "FM-1", BB_KIND_CYMBAL, BB_K_TONE, "TONE", 0.5f, 2.0f, 64, 0, 0, BB_FM6_DRUM[94]},
    {"TIMPANI", "FM-1", BB_KIND_TOM, BB_K_TONE, "BEND", 0.5f, 2.0f, 64, 0, 0, BB_FM6_DRUM[95]},
    {"TAMB", "FM-1", BB_KIND_OPEN_HAT, BB_K_TONE, "TONE", 0.5f, 2.0f, 64, 0, 0, BB_FM6_DRUM[96]},
    {"CLANG", "FM-1", BB_KIND_BELL, BB_K_TONE, "TONE", 0.5f, 2.0f, 64, 0, 0, BB_FM6_DRUM[97]},
    {"STEEL", "FM-1", BB_KIND_BELL, BB_K_TONE, "TONE", 0.5f, 2.0f, 64, 0, 0, BB_FM6_DRUM[98]},
    {"CONGA", "FM-1", BB_KIND_TOM, BB_K_TONE, "BEND", 0.5f, 2.0f, 64, 0, 0, BB_FM6_DRUM[99]},
    {"SAW EM", "FM-1", BB_KIND_CLAP, BB_K_TONE, "TONE", 0.5f, 2.0f, 64, 0, 0, BB_FM6_DRUM[100]},
    {"KALIMBA", "FM-1", BB_KIND_BLOCK, BB_K_TONE, "TONE", 0.5f, 2.0f, 64, 0, 0, BB_FM6_DRUM[101]},
    {"GONGS", "FM-1", BB_KIND_BELL, BB_K_TONE, "TONE", 0.5f, 2.0f, 64, 0, 0, BB_FM6_DRUM[102]},
    {"TUBES", "FM-1", BB_KIND_BELL, BB_K_TONE, "TONE", 0.5f, 2.0f, 64, 0, 0, BB_FM6_DRUM[103]},
    {"BRUSHES", "FM-1", BB_KIND_SNARE, BB_K_TONE, "SNAP", 0.5f, 2.0f, 64, 0, 0, BB_FM6_DRUM[104]},
    {"TOMS", "FM-1", BB_KIND_TOM, BB_K_TONE, "BEND", 0.5f, 2.0f, 64, 0, 0, BB_FM6_DRUM[105]},
    {"TIMBALI", "FM-1", BB_KIND_TOM, BB_K_TONE, "BEND", 0.5f, 2.0f, 64, 0, 0, BB_FM6_DRUM[106]},
    {"PERC", "FM-1", BB_KIND_TOM, BB_K_TONE, "BEND", 0.5f, 2.0f, 64, 0, 0, BB_FM6_DRUM[107]},
    /* Build 100: things shaken (bb_patch_shake); EMPHASIS is how many beads */
    {"MARACA", "SHAKE", BB_KIND_CLOSED_HAT, BB_K_SIZE, "SPREAD", 0.25f, 4.0f, 86, &bb_patch_shake[0], 0},
    {"CABASA", "SHAKE", BB_KIND_CLOSED_HAT, BB_K_SIZE, "SPREAD", 0.25f, 3.0f, 42, &bb_patch_shake[1], 0},
    {"SEKERE", "SHAKE", BB_KIND_CLOSED_HAT, BB_K_SIZE, "SPREAD", 0.25f, 4.0f, 70, &bb_patch_shake[2], 0},
    {"TAMBO", "SHAKE", BB_KIND_OPEN_HAT, BB_K_SIZE, "SPREAD", 0.25f, 4.0f, 84, &bb_patch_shake[3], 0},
    {"SLEIGH", "SHAKE", BB_KIND_BELL, BB_K_SIZE, "SPREAD", 0.25f, 4.0f, 96, &bb_patch_shake[4], 0},
    {"BAMBOO", "SHAKE", BB_KIND_BLOCK, BB_K_SIZE, "SPREAD", 0.3f, 4.0f, 58, &bb_patch_shake[5], 0},
    /* Build 107: exciter into body (bb_patch_body); EMPHASIS is the mallet's hardness */
    {"HAND", "BODY", BB_KIND_TOM, BB_K_TONE, "TONE", 0.25f, 4.0f, 52, &bb_patch_body[0], 0},
    {"FRAME", "BODY", BB_KIND_TOM, BB_K_TONE, "TONE", 0.25f, 4.0f, 76, &bb_patch_body[1], 0},
    {"WOOD", "BODY", BB_KIND_BLOCK, BB_K_TONE, "TONE", 0.25f, 4.0f, 40, &bb_patch_body[2], 0},
    {"BARS", "BODY", BB_KIND_BELL, BB_K_TONE, "TONE", 0.25f, 4.0f, 88, &bb_patch_body[3], 0},
    {"BOWL", "BODY", BB_KIND_BELL, BB_K_TONE, "TONE", 0.25f, 4.0f, 100, &bb_patch_body[4], 0},
    {"TABLA", "BODY", BB_KIND_TOM, BB_K_TONE, "TONE", 0.25f, 4.0f, 64, &bb_patch_body[5], 0},
    /* Build 115: shift-register noise (bb_patch_chip); EMPHASIS is the filter */
    {"KICK", "CHIP", BB_KIND_KICK, BB_K_SWEEP, "BEND", 0.25f, 2.0f, 64, &bb_patch_chip[0], 0},
    {"SNARE", "CHIP", BB_KIND_SNARE, BB_K_TONE, "TONE", 0.4f, 2.0f, 64, &bb_patch_chip[1], 0},
    {"HAT", "CHIP", BB_KIND_CLOSED_HAT, BB_K_TONE, "TONE", 0.4f, 2.0f, 80, &bb_patch_chip[2], 0},
    {"OPEN", "CHIP", BB_KIND_OPEN_HAT, BB_K_TONE, "TONE", 0.4f, 2.0f, 80, &bb_patch_chip[3], 0},
    {"CRASH", "CHIP", BB_KIND_CYMBAL, BB_K_TONE, "TONE", 0.4f, 2.0f, 44, &bb_patch_chip[4], 0},
    {"TIN", "CHIP", BB_KIND_BELL, BB_K_TONE, "TONE", 0.4f, 2.0f, 90, &bb_patch_chip[5], 0},
    /* Build 115: plucked strings (bb_patch_wire); EMPHASIS is how hard the pick is */
    {"THRUM", "WIRE", BB_KIND_KICK, BB_K_TONE, "TONE", 0.25f, 4.0f, 64, &bb_patch_wire[0], 0},
    {"SNARL", "WIRE", BB_KIND_SNARE, BB_K_TONE, "TONE", 0.25f, 4.0f, 64, &bb_patch_wire[1], 0},
    {"PLUCK", "WIRE", BB_KIND_BLOCK, BB_K_TONE, "TONE", 0.25f, 4.0f, 48, &bb_patch_wire[2], 0},
    {"TWANG", "WIRE", BB_KIND_TOM, BB_K_TONE, "TONE", 0.25f, 4.0f, 76, &bb_patch_wire[3], 0},
    {"HARP", "WIRE", BB_KIND_BELL, BB_K_TONE, "TONE", 0.25f, 4.0f, 92, &bb_patch_wire[4], 0},
    /* Build 138: two bodies joined (bb_patch_twin); EMPHASIS is the join between them */
    {"SLIT", "TWIN", BB_KIND_BLOCK, BB_K_FM, "SPREAD", 0.0f, 2.0f, 44, &bb_patch_twin[0], 0},
    {"HEADS", "TWIN", BB_KIND_TOM, BB_K_FM, "SPREAD", 0.0f, 2.0f, 72, &bb_patch_twin[1], 0},
    {"TANK", "TWIN", BB_KIND_BELL, BB_K_FM, "SPREAD", 0.0f, 2.0f, 86, &bb_patch_twin[2], 0},
    {"PLATE", "TWIN", BB_KIND_BELL, BB_K_FM, "SPREAD", 0.0f, 2.0f, 98, &bb_patch_twin[3], 0},
    {"UDU", "TWIN", BB_KIND_TOM, BB_K_FM, "SPREAD", 0.0f, 2.0f, 58, &bb_patch_twin[4], 0},
};
#if defined(__clang__) || defined(__GNUC__)
#pragma GCC diagnostic pop
#endif
enum { ENGINES = sizeof ENGINE / sizeof ENGINE[0],
       E808_BD = 0, E808_SD, E808_LT, E808_MT, E808_HT, E808_RS, E808_CP, E808_CB, E808_CY, E808_OH, E808_CH,
       E909_BD, E909_SD, E909_LT, E909_MT, E909_HT, E909_RS, E909_CP,
       ERK_BD, ERK_SD, ERK_LB, ERK_HB, ERK_WB, ERK_CY, ERK_OH, ERK_CH,
       EBB_BD, EBB_SD, EBB_CP, EBB_OH, EBB_CH, EGM_RIDE, EGM_CHINA, EGM_BELL, EGM_TAMB, EGM_SPLASH,
       EBB_SOFT, EBB_FM, EBB_SKIN, EBB_GLASS, EBB_ZAP, EBB_BRUSH,
       ECR_BD, ECR_SD, ECR_LC, ECR_LB, ECR_HB, ECR_CL, ECR_MA, ECR_CB, ECR_CY, ECR_OH, ECR_CH,
       EHX_BD, EHX_SD, EHX_TOM, EHX_OH, EHX_CH, EFU_SUB, EFU_CHIRP, EFU_CLANG, EFU_TICK, EFU_PULSE, EFU_HISS,
       E606_BD, E606_SD, E606_LT, E606_HT, E606_CY, E606_OH, E606_CH, E110_BD, E110_SD, E110_CP, E110_CY, E110_OH, E110_CH, ESY_TOM, ESY_NOISE, ESY_BELL,
       ELA_TIMBALE, ELA_GUIRO, ELA_AGOGO, ELA_CABASA, ELA_SLAP, ELA_CUICA, ELA_TAMBORIM, ELA_SURDO,
       EWR_BLAST, EWR_RUMBLE, EWR_ANVIL, EWR_PIPE, EWR_SHEET, EWR_SMASH, EWR_PISTON, EWR_RATCHET, EWR_STEAM, EWR_SERVO, EWR_SPARK,
       ERH_LOW, ERH_HIGH, ESM_BD, ESM_T1, ESM_T2, ESM_TB1, ESM_TB2, ESM_WB, ESM_CL, ESM_MA, ESM_BR, ESM_CY, EMP_BD, EMP_SD, EMP_RS, EMP_QU, EMP_GU, EMP_TA, EMP_CY, EMP_HH, EAC_BD, EAC_SD, EAC_CY, EAC_CL, EAC_CB, E77_BD, E77_SD, E77_RS, E77_LC, E77_LB, E77_HB, E77_CB, E77_TA, E77_CY, E77_HH, E77_GU, EKR_BD, EKR_SD, EKR_RS, EKR_LC, EKR_HC, EKR_CL, EKR_CB, EKR_TT, EKR_CY, EKR_OH, EKR_CH, ESP_FALL, ESP_RISE, ESP_CRASH, ECT_CLAP, ECT_CRASH, E55_BD, E55_SD, E55_RS, E55_HH, ESN_BD, ESN_TT, ESN_SD, ESN_CY, ESN_HH,
       E66_BD, E66_SD, E66_HH, ES3_DIVE, ES3_TOM, ES3_BLAST, ES3_BELL, EVL_PO, EVL_PI, EVL_SHA, E88_BD, E88_SD, E88_HH, E88_CY,
       EMR_BD, EMR_SD, EMR_LT, EMR_HT, EMR_CY, EKP_BD, EKP_SD, EKP_LT, EKP_HT, EKP_CH, EKP_OH, EKP_CY, EKP_CP, E77_OH, E66_OH,
       ENO_THUD, ENO_GRIT, ENO_SNAP, ENO_BLIP, ENO_FLAM, ENO_TSK, ENO_TSSH, ENO_BOING, ENO_WOB, ENO_SPRAY, ENO_PING,
       EBE_HUM, EBE_STATIC, EBE_RELAY, EBE_SPARK, EBE_CRACKLE, EBE_SHORTWAVE, EBE_TWINT, EBE_NEON, EBE_TONE, EBE_DOORBELL, EBE_WIRE,
       ENK_QUAKE, ENK_GAP, ENK_BREAKER, ENK_ROTARY, ENK_BRUSH, ENK_STREAMER, ENK_TURBINE, ENK_EGG, ENK_STANDING, ENK_TOWER, ENK_LAMP,
       EAB_GALLOWS, EAB_LIQUID, EAB_REED, EAB_CHOPPER, EAB_WAX, EAB_GROOVE, EAB_FORK, EAB_BALANCE, EAB_HARMONIC, EAB_LINE, EAB_RINGER,
       EFM_FIRST, EFM_LAST = EFM_FIRST + 30, E808_WIRE = EFM_LAST + 1, E808_ROOM,
       EH_KICK_73, EH_SNARE_73, EH_WOOD_73, EH_HAT_73, EH_RIDE_73, EH_TOM_73, EH_GONG_73, EH_SY_KICK, EH_SY_TOM, EH_SY_UP, EH_SY_METAL, EH_SY_CLANG,
       EH_SY_THIN, EH_SY_SNARE, EH_SY_HAT, EH_SY_VIBE, EH_SYNARE, EH_DX_KICK, EH_DX_SNR, EH_MARIMBA, EH_XYLO, EH_TIMPANI, EH_STEELPAN, EH_TUBEBELL,
       EH_OPL_KICK, EH_OPL_SNR, EH_OPL_TOM, EH_OPL_CYM, EH_OPL_HAT, EH_OPL_CLAP, EH_OPL_BELL, EH_YM_KICK, EH_YM_SNR, EH_YM_RIM, EH_YM_CLAP, EH_YM_HAT,
       EH_YM_BELL, EH_EFM_BD, EH_EFM_SD, EH_CONGA, EH_ATK_TOM, EH_RATTLE, EH_EFM_HH, EH_LOG_LOW, EH_LOG_HIGH, EH_SHAKER,
       EH_BELL_69, EH_DRUM_69, EH_SNARE_69, EH_METAL_69, EH_KICK_69, EH_HAT_69, EH_FM_68, E808_SOFT_RIM, E808_CB_RING, E808_LO_SKIN, E808_MID_SKIN,
       EF1_BOWOAN, EF1_BD_WHO, EF1_BLOCK, EF1_FROGBELL, EF1_E_GONG, EF1_TORIM, EF1_MONO_M, EF1_TIBET, EF1_LOG, EF1_COWBELL, EF1_FINGER, EF1_TIMPANI, EF1_TAMB, EF1_CLANG, EF1_STEEL, EF1_CONGA, EF1_SAW_EM, EF1_KALIMBA, EF1_GONGS, EF1_TUBES, EF1_BRUSHES, EF1_TOMS, EF1_TIMBALI, EF1_PERC,
       ESH_MARACA, ESH_CABASA, ESH_SEKERE, ESH_TAMB, ESH_SLEIGH, ESH_BAMBOO,
       EBO_HAND, EBO_FRAME, EBO_WOOD, EBO_TUNED, EBO_BOWL, EBO_TABLA,
       ECH_KICK, ECH_SNARE, ECH_HAT, ECH_OPEN, ECH_CRASH, ECH_TIN, EWI_THRUM, EWI_SNARL, EWI_PLUCK, EWI_TWANG, EWI_HARP,
       ETW_SLIT, ETW_HEADS, ETW_TANK, ETW_PLATE, ETW_UDU };
_Static_assert(E808_WIRE == EFM_LAST + 1 && EBO_TABLA == 358 && EWI_HARP == 369 && ETW_UDU + 1 == ENGINES, "new engines append after stable FM IDs");
_Static_assert(EH_KICK_73 == E808_ROOM + 1 && EH_FM_68 - EH_KICK_73 == BB_FM6_DRUMS - 24 - 32, "the history voices follow the table, in the bank's order");
_Static_assert(BB_FM6_DRUMS == 108, "the FM-1 factory voices are the bank's last 24 (84..107)");
/* the FM bank by name, in its table order (for the kits) */
enum { EFM_KICK = EFM_FIRST, EFM_SNR, EFM_COW, EFM_TOM, EFM_CLAP, EFM_HAT, EFM_CYM, EFM_BELL, EFM_FLEX, EFM_ZAP, EFM_DROP, EFM_POP,
       EFM_GLASS, EFM_STEEL, EFM_SUB, EFM_BOOM, EFM_DIVE, EFM_ANVIL, EFM_TANK, EFM_GRIT, EFM_HISS, EFM_FLOOR, EFM_HIGH, EFM_BLOCK,
       EFM_PVC, EFM_FIZZ, EFM_LATEX, EFM_PIPE, EFM_WIRE, EFM_SLAP, EFM_TICK };
_Static_assert((int)EFM_TICK == (int)EFM_LAST, "the FM names follow the table");
_Static_assert(ENGINES <= 512, "the saved engine ID uses nine bits");
/* which voice of the FM bank a patch is, or -1 (the test engine's patch is not in the bank) */
static int fm6_bank_index(const uint8_t *patch)
{
    for (int n = 0; n < BB_FM6_DRUMS; n++) if (patch == BB_FM6_DRUM[n]) return n;
    return -1;
}

/* Test-only adapter: the eight melodic Felucca voices exercise FM6 routing and mixing, but are never offered by a
 * product build. The production FM6 percussion bank is authored separately and will append its own descriptors. */
#ifdef BB_FM6_TEST_ENGINE
static const bb_engine FM6_TEST_ENGINE[] = {
    {"FM6 TEST", "REFERENCE", BB_KIND_KICK, BB_K_TONE, "TONE", 0.5f, 2.0f, 64, 0, 0, FM6_FACTORY[0]}
};
#define FM6_TEST_ENGINE_COUNT (sizeof FM6_TEST_ENGINE / sizeof FM6_TEST_ENGINE[0])
#else
#define FM6_TEST_ENGINE_COUNT 0u
#endif
_Static_assert(ENGINES + FM6_TEST_ENGINE_COUNT <= 512, "the production/test engine ID fits nine bits");

/* Synthesis only (Joe, 24 November): every sound is made here; no recordings. */
unsigned bb_engine_count(void) { return ENGINES + (unsigned)FM6_TEST_ENGINE_COUNT; }
const bb_engine *bb_engine_at(unsigned index)
{
    if (index < ENGINES) return &ENGINE[index];
#ifdef BB_FM6_TEST_ENGINE
    if (index < ENGINES + FM6_TEST_ENGINE_COUNT) return &FM6_TEST_ENGINE[index - ENGINES];
#endif
    return &ENGINE[0];
}

void bb_engine_param_names(unsigned engine, const char *names[BB_PARAMS])
{
    names[BB_PARAM_PITCH] = "PITCH"; names[BB_PARAM_DECAY] = "DECAY";
    names[BB_PARAM_EMPHASIS] = bb_engine_at(engine)->emphasis_name; names[BB_PARAM_RANDOM] = "RANDOM";
}

/* MORE's general members, offered after a voice's own expanded page where the voice has the part each one moves */
static const struct { uint8_t moves; float low, high; const char *label; } MORE_ANY[] = {
    {BB_K_ATTACK, 0.05f, 4.0f, "ATTACK"}, {BB_K_SWEEP, 0.05f, 3.0f, "SWEEP"}, {BB_K_TONE, 0.4f, 2.0f, "TONE"},
    {BB_K_FM, 0.25f, 3.0f, "FM"}, {BB_K_DRIVE, 0.5f, 2.0f, "DRIVE"}, {BB_K_FORCE, 0.4f, 1.6f, "FORCE"},
};
static int more_has(const bb_circuit_patch *p, unsigned moves)
{
    switch (moves) {
    case BB_K_ATTACK: return p->click > 0;
    case BB_K_SWEEP: for (unsigned r = 0; r < p->nres; r++) if (p->res[r].level > 0 && p->res[r].start_ratio > 1.0f) return 1; return 0;
    case BB_K_TONE: return p->tone_hz > 0 || p->noise_hz > 0 || p->metal_band_hz > 0 || p->wash_hz > 0;
    case BB_K_FM: return p->fm > 0;
    case BB_K_DRIVE: return p->drive > 0;
    default: return 1;
    }
}
int bb_engine_more(unsigned engine, unsigned i, unsigned *moves, float *low, float *high, const char **label)
{
    const bb_engine *e = engine < bb_engine_count() ? bb_engine_at(engine) : 0;
    if (e && e->fm_patch && i < BB_MORE) {
        /* Build 117: an FM sound's three (bb_fm6.h), those of them its patch has. `moves` is BB_K_COUNT + which:
         * not a circuit knob, and bb_pads_hit gives it to the patch, not to k[]. */
        static const char *const NAME[BB_FM6_MORES] = {"BEND", "GRIT", "BITE"};
        uint8_t patch[BB_FM6_PATCH_BYTES]; bb_fm6_patch_unpack(e->fm_patch, patch);
        unsigned has = bb_fm6_patch_more_has(patch), found = 0;
        for (unsigned n = 0; n < BB_FM6_MORES; n++) {
            if (!(has >> n & 1u) || found++ != i) continue;
            if (moves) *moves = BB_K_COUNT + n;
            if (low) *low = 0.0f;
            if (high) *high = 1.0f;
            if (label) *label = NAME[n];
            return 1;
        }
        return 0;
    }
    if (!e || !e->patch || e->fm_patch || i >= BB_MORE) return 0;
    unsigned taken = 1u << BB_K_NONE | 1u << BB_K_LEVEL | 1u << BB_K_TUNE | 1u << BB_K_DECAY | 1u << e->emphasis, found = 0;
    for (unsigned n = 0; n < BB_CIRCUIT_KNOBS + sizeof MORE_ANY / sizeof MORE_ANY[0]; n++) {
        unsigned mv; float lo, hi; const char *name;
        if (n < BB_CIRCUIT_KNOBS) {
            unsigned k = (n + BB_CIRCUIT_PANEL) % BB_CIRCUIT_KNOBS;      /* the voice's expanded page first, then its panel */
            if (!e->patch->knob) continue;
            mv = e->patch->knob[k].moves; lo = e->patch->knob[k].low; hi = e->patch->knob[k].high; name = e->patch->knob[k].label;
            if (!name || !name[0]) continue;
        } else {
            unsigned g = n - BB_CIRCUIT_KNOBS;
            mv = MORE_ANY[g].moves; lo = MORE_ANY[g].low; hi = MORE_ANY[g].high; name = MORE_ANY[g].label;
            if (!more_has(e->patch, mv)) continue;
        }
        if (mv >= BB_K_COUNT || (taken >> mv & 1u)) continue;
        taken |= 1u << mv;
        if (found++ != i) continue;
        if (moves) *moves = mv;
        if (low) *low = lo;
        if (high) *high = hi;
        if (label) *label = name;
        return 1;
    }
    return 0;
}

/* A General MIDI note layout, notes 35-55; 29-34 lie below the GM map and take the spare sounds. The kick,
 * snare, clap and hats a player reaches first are the Big Beat's own; the 808's sit beside them. */
unsigned bb_engine_for_note(unsigned note)
{
    static const uint8_t map[27] = {
        EBB_SKIN,  /* 29 below GM: a struck skin */     EBB_GLASS, /* 30 below GM: struck glass */
        EBB_BRUSH, /* 31 below GM: a brush */           EBB_ZAP,   /* 32 below GM: the zap */
        EBB_SOFT,  /* 33 below GM: the soft kick */     EBB_FM,    /* 34 below GM: the FM kick */
        E808_BD, /* 35 Acoustic Bass Drum */        EBB_BD,  /* 36 Bass Drum 1: the Big Beat's own */
        E808_RS, /* 37 Side Stick */                EBB_SD,  /* 38 Acoustic Snare: the Big Beat's own */
        EBB_CP,  /* 39 Hand Clap: its own */        E808_SD, /* 40 Electric Snare */
        E808_LT, /* 41 Low Floor Tom */             EBB_CH,  /* 42 Closed Hi-Hat: its own */
        E909_LT, /* 43 High Floor Tom */            E808_CH, /* 44 Pedal Hi-Hat */
        E808_MT, /* 45 Low Tom */                   EBB_OH,  /* 46 Open Hi-Hat: its own */
        E909_MT, /* 47 Low-Mid Tom */               E808_HT, /* 48 Hi-Mid Tom */
        E808_CY, /* 49 Crash Cymbal 1 */            E909_HT, /* 50 High Tom */
        EGM_RIDE, /* 51 Ride Cymbal 1 */            EGM_CHINA, /* 52 Chinese Cymbal */
        EGM_BELL, /* 53 Ride Bell */                 EGM_TAMB,  /* 54 Tambourine */
        EGM_SPLASH /* 55 Splash Cymbal */
    };

    return note >= BB_LOW_NOTE && note < BB_LOW_NOTE + 27u ? map[note - BB_LOW_NOTE] : E808_BD;
}

/* ---- Kits ----
 * Fifty-five sets of 27 sounds in twelve families. STUDIO is the instrument's own. Four follow the history: BOXES
 * (rhythm boxes, to 1972), PRESET (the preset machines of the 1970s), ANALOGUE (the programmable machines of 1980 to
 * 1984) and PADS (drum synthesisers and electronic kits). Then CLUB, TUNED, FUTURE, STRANGE, and three made
 * of the newest sounds: LATIN (hand percussion), MACHINE (machinery) and WRECK (explosions, struck metal, breakage). The kits of a family
 * stand together. A key's place keeps its General MIDI meaning in every kit (36 is always a
 * kick of some kind, 38 a snare, 42 and 46 the hats), so a groove plays on any of them.
 * E(engine) is the engine as it comes; T(engine, pitch, decay) retunes and resizes it (64 = as it comes). */
#define E(e) {e, 64, 64}
#define T(e, p, d) {e, p, d}
/* What a kit sets beyond engine, pitch and decay: a list of (key, what, value). Key 0..26, or ALL for every key.
 * The first group belongs to a sound; the second (key is ignored: write KIT_) to the whole kit. A kit may also
 * be BASED on another: it takes that kit's 27 sounds and its list, then its own list changes what it names. */
enum { M_ENGINE, M_PITCH, M_DECAY, M_EMPH, M_RAND, M_VOL, M_LFO, M_LFO_TO, M_DELAY, M_SPRING, M_DIST, M_PHASE,
       M_TIME, M_REPEAT, M_SIZE, M_RATE, M_LFO_RATE, M_LFO_SHAPE, M_ATTACK, M_ENV_DECAY, M_RELEASE,
       M_MORE /* + BB_FXM_...: one of the eight further effect settings */ };
#define M_FX(which) (uint8_t)(M_MORE + (which))
enum { ALL = 255, KIT_ = 254 };
/* the keys by what the General MIDI layout puts on them */
enum { K_KICK2 = 6, K_KICK = 7, K_RIM = 8, K_SNARE = 9, K_CLAP = 10, K_SNARE2 = 11, K_TOM1 = 12, K_HAT = 13, K_TOM2 = 14, K_HAT2 = 15,
       K_TOM3 = 16, K_OPEN = 17, K_TOM4 = 18, K_TOM5 = 19, K_CRASH = 20, K_TOM6 = 21, K_RIDE = 22, K_CHINA = 23, K_BELL = 24, K_TAMB = 25, K_SPLASH = 26 };
typedef struct { uint8_t key, what; uint16_t value; } bb_more;
enum { F_LAB = 21 };   /* a kit's family is otherwise only a note of where it was made; this one files it under the last machine, LAB */
typedef struct { const char *name; uint8_t family, drive, punch, random; struct { uint16_t engine; uint8_t pitch, decay; } pad[27];
                 const bb_more *more; uint8_t mores; const char *base; uint8_t lift; } bb_kit;   /* lift: dB added before the output stage, for a kit of quiet sounds */
#define MORE(list) list, sizeof list / sizeof list[0], 0, 0
#define LIFT(list, db) list, sizeof list / sizeof list[0], 0, db
#define BASED(list, on, db) list, sizeof list / sizeof list[0], on, db

static const bb_more M_BIG[] = {{K_SNARE, M_SPRING, 26}, {K_CLAP, M_SPRING, 40}, {KIT_, M_SIZE, 50}};
static const bb_more M_SOFT[] = {{ALL, M_SPRING, 34}, {K_KICK, M_SPRING, 0}, {K_KICK2, M_SPRING, 0}, {K_SNARE, M_SPRING, 56}, {1, M_DELAY, 44}, {K_BELL, M_DELAY, 36}, {KIT_, M_SIZE, 84}, {KIT_, M_TIME, 6}, {KIT_, M_REPEAT, 45}};
static const bb_more M_HARD[] = {{K_KICK, M_DIST, 46}, {K_KICK2, M_DIST, 60}, {K_SNARE, M_DIST, 64}, {K_SNARE2, M_DIST, 40}, {K_HAT, M_DIST, 34}, {K_OPEN, M_DIST, 34}, {0, M_DELAY, 50}, {K_BELL, M_DELAY, 44}, {KIT_, M_TIME, 2}, {KIT_, M_REPEAT, 45}};
static const bb_more M_MINIMAL[] = {{0, M_DELAY, 46}, {1, M_DELAY, 60}, {K_HAT2, M_DELAY, 30}, {K_SPLASH, M_DELAY, 70}, {KIT_, M_TIME, 5}, {KIT_, M_REPEAT, 61}};
static const bb_more M_RK[] = {{ALL, M_SPRING, 24}, {K_KICK, M_SPRING, 8}, {KIT_, M_SIZE, 40}};   /* heard as it was: through the organ's own spring */
static const bb_more M_CR[] = {{0, M_SPRING, 22}, {4, M_SPRING, 18}, {K_SNARE, M_SPRING, 16}, {KIT_, M_SIZE, 36}};
static const bb_more M_606[] = {{K_SNARE, M_SPRING, 14}, {KIT_, M_SIZE, 36}};
static const bb_more M_110[] = {{K_CLAP, M_SPRING, 26}, {KIT_, M_SIZE, 44}};
/* 1976-79: the falling toms of disco records over the CR's dry kit */
static const bb_more M_DISCO[] = {{K_TOM1, M_SPRING, 30}, {K_TOM2, M_SPRING, 30}, {K_TOM3, M_SPRING, 30}, {K_TOM4, M_SPRING, 30}, {K_TOM5, M_SPRING, 30}, {K_TOM6, M_SPRING, 30}, {K_TOM6, M_DELAY, 24}, {K_SNARE, M_SPRING, 24},
    {K_CLAP, M_SPRING, 30}, {K_OPEN, M_PHASE, 40}, {KIT_, M_SIZE, 60}, {KIT_, M_TIME, 4}, {KIT_, M_REPEAT, 43}, {KIT_, M_RATE, 20}};
static const bb_more M_ACID[] = {{K_KICK, M_DIST, 40}, {K_KICK, M_DECAY, 74}, {K_SNARE, M_DIST, 46}, {K_SNARE, M_SPRING, 20}, {K_HAT, M_PHASE, 50}, {K_HAT2, M_PHASE, 50}, {K_OPEN, M_PHASE, 70}, {K_OPEN, M_DIST, 24}, {K_TOM1, M_DELAY, 50},
    {K_TOM2, M_DELAY, 50}, {K_TOM3, M_DELAY, 50}, {K_TOM4, M_DELAY, 50}, {K_TOM5, M_DELAY, 50}, {K_TOM6, M_DELAY, 50}, {K_TOM1, M_DIST, 30}, {K_TOM3, M_DIST, 30}, {K_TOM5, M_DIST, 30}, {K_CRASH, M_DELAY, 30},
    {KIT_, M_TIME, 5}, {KIT_, M_REPEAT, 55}, {KIT_, M_RATE, 34}, {KIT_, M_SIZE, 40}};
static const bb_more M_SYN[] = {{ALL, M_DELAY, 30}, {K_KICK, M_DELAY, 0}, {K_KICK2, M_DELAY, 0}, {ALL, M_PHASE, 30}, {K_KICK, M_PHASE, 0}, {K_SNARE, M_SPRING, 40}, {K_BELL, M_SPRING, 50}, {ALL, M_RAND, 8},
    {KIT_, M_TIME, 5}, {KIT_, M_REPEAT, 54}, {KIT_, M_RATE, 16}, {KIT_, M_SIZE, 70}};
static const bb_more M_BRONZE[] = {{ALL, M_SPRING, 36}, {ALL, M_DELAY, 22}, {22, M_DELAY, 0}, {23, M_DELAY, 0}, {24, M_DELAY, 0}, {25, M_DELAY, 0}, {26, M_DELAY, 0}, {ALL, M_RAND, 4}, {KIT_, M_SIZE, 96}, {KIT_, M_TIME, 5}, {KIT_, M_REPEAT, 49}};
static const bb_more M_KICKS[] = {{ALL, M_DIST, 10}, {23, M_DIST, 40}, {24, M_DIST, 40}};
static const bb_more M_HATS[] = {{ALL, M_PHASE, 24}, {23, M_PHASE, 90}, {ALL, M_RAND, 10}, {16, M_DELAY, 20}, {22, M_DELAY, 20}, {KIT_, M_RATE, 26}, {KIT_, M_TIME, 2}, {KIT_, M_REPEAT, 36}};
static const bb_more M_RAIN[] = {{ALL, M_DELAY, 70}, {ALL, M_SPRING, 30}, {ALL, M_RAND, 60}, {ALL, M_LFO, 30}, {ALL, M_LFO_TO, BB_LFO_PITCH}, {KIT_, M_LFO_SHAPE, BB_SHAPE_RANDOM}, {KIT_, M_LFO_RATE, 60}, {KIT_, M_TIME, 3}, {KIT_, M_REPEAT, 65}, {KIT_, M_SIZE, 80}};
static const bb_more M_LOUNGE[] = {{K_SNARE, M_ENGINE, EBB_BRUSH}, {K_SNARE, M_DECAY, 70}, {K_SNARE2, M_ENGINE, EBB_BRUSH}, {K_SNARE2, M_PITCH, 76}, {ALL, M_SPRING, 44}, {K_KICK, M_SPRING, 14}, {K_KICK, M_DECAY, 56}, {K_HAT, M_VOL, 80}, {K_HAT2, M_VOL, 80},
    {K_OPEN, M_VOL, 84}, {KIT_, M_SIZE, 76}, {KIT_, M_ATTACK, 4}};
static const bb_more M_BROKEN[] = {{ALL, M_LFO, 60}, {ALL, M_LFO_TO, BB_LFO_DECAY}, {K_SNARE, M_LFO_TO, BB_LFO_PITCH}, {K_SNARE, M_LFO, 40}, {K_HAT, M_LFO_TO, BB_LFO_LEVEL}, {K_HAT, M_LFO, 100}, {K_KICK, M_DIST, 50}, {K_SNARE, M_DIST, 70},
    {K_CLAP, M_DELAY, 80}, {K_OPEN, M_DIST, 60}, {K_OPEN, M_PHASE, 80}, {ALL, M_RAND, 40}, {KIT_, M_LFO_SHAPE, BB_SHAPE_SQUARE}, {KIT_, M_LFO_RATE, 70}, {KIT_, M_TIME, 1}, {KIT_, M_REPEAT, 66}, {KIT_, M_RATE, 90}, {KIT_, M_ENV_DECAY, 50}};
static const bb_more M_BATERIA[] = {{ALL, M_SPRING, 14}, {K_KICK, M_SPRING, 4}, {K_KICK2, M_SPRING, 4}, {ALL, M_RAND, 10}, {KIT_, M_SIZE, 40}};
static const bb_more M_TIMBALES[] = {{ALL, M_SPRING, 20}, {K_KICK, M_SPRING, 0}, {K_SNARE, M_SPRING, 34}, {K_RIM, M_SPRING, 34}, {ALL, M_RAND, 8}, {KIT_, M_SIZE, 52}};
/* FM (Build 66) */
static const bb_more M_FMKIT[] = {{ALL, M_SPRING, 18}, {K_KICK, M_SPRING, 0}, {K_SNARE, M_SPRING, 30}, {K_CLAP, M_SPRING, 34}, {K_RIDE, M_SPRING, 30}, {KIT_, M_SIZE, 44}};
static const bb_more M_PLASTIC[] = {{K_KICK, M_DIST, 30}, {K_SNARE, M_DELAY, 46}, {K_CLAP, M_DELAY, 60}, {K_RIM, M_DELAY, 70}, {K_HAT, M_PHASE, 60}, {K_OPEN, M_PHASE, 80},
    {K_TOM1, M_DELAY, 40}, {K_TOM3, M_DELAY, 40}, {K_TOM5, M_DELAY, 40}, {K_CRASH, M_SPRING, 40}, {ALL, M_RAND, 12}, {KIT_, M_TIME, 3}, {KIT_, M_REPEAT, 58}, {KIT_, M_RATE, 40}, {KIT_, M_SIZE, 50}};
/* Build 68, the FM history kits: each in the room its time suggests (docs/research/FM-HISTORY-KITS-20261127.md) */
/* Build 75 (Joe, 29 November: the FM kits' cymbals "super extreme... very long tails and hit really, really hard"):
 * each crash, and the longest rides, quieter and shorter. Crash energy over 8 s, dry, was 4 to 11 dB and is now
 * 0 to 2 dB (BIG BEAT's crash: 0.5); the time to 40 dB down was 0.55 to 4.5 s and is now 0.5 to 2.6 s (the FM 68
 * and the GONG 73 are bells: their DECAY moves them little). Measured on the computer. Build 76: Joe heard KOSHIRO,
 * EFM and LOGDRUM (all the FM CYM) as still too much, so theirs are lower and shorter again. Build 78: KOSHIRO's
 * is right (Joe); EFM's and LOGDRUM's, still too much, are brought down to it (their kits lift more). */
static const bb_more M_STANFORD[] = {{K_CRASH, M_VOL, 30}, {K_CRASH, M_DECAY, 10}, {K_RIDE, M_VOL, 70}, {K_RIDE, M_DECAY, 40}, {ALL, M_SPRING, 34}, {K_KICK, M_SPRING, 12}, {K_CRASH, M_SPRING, 60}, {KIT_, M_SIZE, 90}};
static const bb_more M_SY1[] = {{K_CRASH, M_VOL, 60}, {K_TOM1, M_DELAY, 40}, {K_TOM3, M_DELAY, 40}, {K_TOM5, M_DELAY, 40}, {K_TOM1, M_RAND, 60}, {K_TOM3, M_RAND, 60}, {K_TOM5, M_RAND, 60},
    {ALL, M_SPRING, 20}, {KIT_, M_TIME, 4}, {KIT_, M_REPEAT, 40}, {KIT_, M_SIZE, 50}};
static const bb_more M_DX7[] = {{K_CRASH, M_VOL, 45}, {K_CRASH, M_DECAY, 30}, {ALL, M_SPRING, 26}, {K_KICK, M_SPRING, 6}, {K_CRASH, M_SPRING, 44}, {KIT_, M_SIZE, 64}};
static const bb_more M_OPL2[] = {{K_CRASH, M_VOL, 60}, {K_RIDE, M_VOL, 70}, {ALL, M_SPRING, 6}, {KIT_, M_SIZE, 20}};
static const bb_more M_KOSHIRO[] = {{K_CRASH, M_VOL, 25}, {K_CRASH, M_DECAY, 15}, {K_CLAP, M_SPRING, 30}, {K_SNARE, M_SPRING, 24}, {K_RIDE, M_DELAY, 40}, {K_OPEN, M_DELAY, 20}, {KIT_, M_TIME, 3}, {KIT_, M_REPEAT, 36}, {KIT_, M_SIZE, 40}};
static const bb_more M_EFM[] = {{K_CRASH, M_VOL, 17}, {K_CRASH, M_DECAY, 10}, {K_SNARE, M_SPRING, 20}, {K_RIM, M_DELAY, 50}, {K_RIDE, M_DELAY, 30}, {K_OPEN, M_PHASE, 50}, {KIT_, M_TIME, 3}, {KIT_, M_REPEAT, 44}, {KIT_, M_SIZE, 44}};
static const bb_more M_RISSET[] = {{K_CRASH, M_VOL, 50}, {K_CRASH, M_DECAY, 10}, {K_RIDE, M_VOL, 80}, {ALL, M_SPRING, 30}, {K_KICK, M_SPRING, 10}, {K_RIDE, M_SPRING, 50}, {K_CRASH, M_SPRING, 50}, {KIT_, M_SIZE, 84}};
/* Build 76: the FM-1's own factory percussion as two kits (Joe, 29 November). Crashes held down from the start:
 * Joe on the FM kits' cymbals, "super extreme" */
static const bb_more M_FM1[] = {{K_CRASH, M_VOL, 45}, {ALL, M_SPRING, 20}, {K_KICK, M_SPRING, 0}};
static const bb_more M_FM1_BELL[] = {{K_CRASH, M_VOL, 45}, {K_RIDE, M_VOL, 70}, {ALL, M_SPRING, 35}, {K_KICK, M_SPRING, 10}};
/* Build 113, drafts from the kit research of 7 December (docs/research/kit-research-20261207): the shaken and struck
 * models of Builds 100 and 107, which no kit used. Dry: SHAKEN's bells alone have a little spring, SKINS a small room
 * on the backbeat, TABLETOP nothing. The beads fall differently each hit by the model itself, so RANDOM stays low. */
static const bb_more M_SHAKEN[] = {{K_KICK, M_EMPH, 30}, {K_SNARE, M_EMPH, 96}, {K_HAT, M_EMPH, 76}, {K_OPEN, M_EMPH, 84}, {K_TOM1, M_EMPH, 96}, {K_TOM3, M_EMPH, 84}, {K_TOM5, M_EMPH, 72},
                                   {K_HAT, M_RAND, 10}, {K_TOM1, M_RAND, 8}, {K_TOM3, M_RAND, 8}, {K_TOM5, M_RAND, 8}, {K_OPEN, M_VOL, 64}, {K_CRASH, M_VOL, 64}, {K_CRASH, M_SPRING, 18}, {KIT_, M_SIZE, 40}};
static const bb_more M_SKINS[] = {{K_KICK, M_EMPH, 26}, {K_SNARE, M_EMPH, 108}, {K_CLAP, M_EMPH, 116}, {K_HAT, M_EMPH, 84}, {K_OPEN, M_VOL, 76}, {K_TOM1, M_EMPH, 48}, {K_CRASH, M_EMPH, 30}, {K_CRASH, M_VOL, 70}, {K_RIDE, M_VOL, 72},
                                  {K_SNARE, M_SPRING, 10}, {KIT_, M_SIZE, 30}};
static const bb_more M_TABLETOP[] = {{K_KICK, M_EMPH, 34}, {K_SNARE, M_EMPH, 100}, {K_RIM, M_EMPH, 110}, {K_HAT, M_EMPH, 96}, {K_CLAP, M_VOL, 72}, {K_HAT, M_VOL, 70}, {K_OPEN, M_VOL, 64}, {K_TOM5, M_VOL, 70}, {K_CRASH, M_VOL, 68}, {K_RIDE, M_VOL, 66}};
/* Build 114, the second sitting of the kit research: three more of its cards, and three editions it names.
 * DRY FM has no effects at all. DIGITAL-ISH is short and gated, a little grit on the drums and a small spring on the
 * backbeat. STRIKE is chosen by measurement: every sound in it grows darker as it is struck softer.
 * DUST is SHAKEN sparse and small; MUTED is SKINS damped; CERAMIC is TABLETOP led by bowls and bars. */
static const bb_more M_DRYFM[] = {{K_OPEN, M_VOL, 84}, {K_CRASH, M_VOL, 84}, {K_RIDE, M_VOL, 88}};
static const bb_more M_DIGITAL[] = {{K_KICK, M_EMPH, 96}, {K_SNARE, M_EMPH, 84}, {K_KICK, M_DIST, 10}, {K_SNARE, M_DIST, 12}, {K_TOM1, M_DIST, 8}, {K_TOM3, M_DIST, 8}, {K_TOM5, M_DIST, 8},
                                    {KIT_, M_FX(BB_FXM_DIST_CLIP), 40}, {KIT_, M_FX(BB_FXM_DIST_AGE), 30}, {K_SNARE, M_SPRING, 20}, {K_CLAP, M_SPRING, 16}, {KIT_, M_SIZE, 22}};
static const bb_more M_STRIKE[] = {{K_SNARE, M_SPRING, 8}, {KIT_, M_SIZE, 30}};
static const bb_more M_DUSTKIT[] = {{K_OPEN, M_VOL, 80}, {K_CRASH, M_VOL, 70}, {K_RIM, M_DECAY, 40}, {K_CLAP, M_DECAY, 50}, {K_HAT, M_DECAY, 54}, {K_HAT, M_PITCH, 84}, {K_OPEN, M_DECAY, 70},
                                    {K_TOM1, M_DECAY, 58}, {K_TOM3, M_DECAY, 56}, {K_TOM5, M_DECAY, 54}, {K_CRASH, M_DECAY, 80}, {K_RIDE, M_DECAY, 56}, {K_HAT, M_EMPH, 56}, {K_OPEN, M_EMPH, 50},
                                    {K_TOM1, M_EMPH, 60}, {K_TOM3, M_EMPH, 56}, {K_TOM5, M_EMPH, 52}, {K_HAT, M_RAND, 30}, {K_TOM1, M_RAND, 30}, {K_TOM3, M_RAND, 30}, {K_TOM5, M_RAND, 30}, {K_RIDE, M_RAND, 24}};
static const bb_more M_MUTED[] = {{K_KICK, M_DECAY, 56}, {K_SNARE, M_DECAY, 34}, {K_CLAP, M_DECAY, 28}, {K_OPEN, M_DECAY, 50}, {K_TOM1, M_DECAY, 44}, {K_TOM3, M_DECAY, 44}, {K_TOM5, M_DECAY, 40},
                                  {K_CRASH, M_DECAY, 60}, {K_RIDE, M_DECAY, 20}, {K_SNARE, M_EMPH, 70}, {K_CLAP, M_EMPH, 84}, {K_OPEN, M_VOL, 100}, {K_CRASH, M_VOL, 90}, {K_RIDE, M_VOL, 90}, {K_SNARE, M_SPRING, 0}};
static const bb_more M_CERAMIC[] = {{K_RIM, M_ENGINE, EBO_BOWL}, {K_RIM, M_PITCH, 124}, {K_RIM, M_DECAY, 8}, {K_RIM, M_EMPH, 110}, {K_RIM, M_VOL, 80}, {K_SNARE, M_ENGINE, EBO_TUNED}, {K_SNARE, M_PITCH, 40}, {K_SNARE, M_DECAY, 20},
                                    {K_SNARE, M_EMPH, 110}, {K_TOM1, M_ENGINE, EBO_BOWL}, {K_TOM1, M_PITCH, 24}, {K_TOM1, M_DECAY, 26}, {K_TOM1, M_VOL, 72}, {K_TOM3, M_ENGINE, EBO_TUNED}, {K_TOM3, M_PITCH, 56}, {K_TOM3, M_DECAY, 30},
                                    {K_TOM3, M_VOL, 76}, {ALL, M_SPRING, 10}, {K_KICK, M_SPRING, 0}, {KIT_, M_SIZE, 36}};
/* Build 115, the third sitting: kits of the two new kinds of sound, four more from sounds already here, three editions. */
static const bb_more M_CHIP[] = {{K_RIM, M_EMPH, 100}, {K_CLAP, M_EMPH, 90}, {K_OPEN, M_VOL, 84}, {K_CRASH, M_VOL, 80}, {K_RIDE, M_VOL, 84}};
static const bb_more M_WIRE[] = {{K_HAT, M_EMPH, 110}, {K_RIM, M_EMPH, 100}, {K_KICK, M_EMPH, 40}, {K_OPEN, M_VOL, 84}, {K_CRASH, M_VOL, 80}};
static const bb_more M_MALLETS[] = {{ALL, M_EMPH, 84}};
static const bb_more M_TABLAS[] = {{K_KICK, M_EMPH, 24}, {K_RIM, M_EMPH, 112}, {K_CLAP, M_EMPH, 116}, {K_HAT, M_EMPH, 100}, {K_CRASH, M_EMPH, 30}, {K_CRASH, M_VOL, 80}, {K_OPEN, M_VOL, 88}};
static const bb_more M_PAPER[] = {{ALL, M_SPRING, 8}, {K_KICK, M_SPRING, 0}, {K_KICK, M_VOL, 64}, {K_HAT, M_VOL, 127}, {K_TOM1, M_VOL, 80}, {K_TOM3, M_VOL, 80}, {K_TOM5, M_VOL, 80}, {KIT_, M_SIZE, 30}};
static const bb_more M_METAL[] = {{K_TOM1, M_VOL, 70}, {K_TOM3, M_VOL, 70}, {K_TOM5, M_VOL, 70}, {K_OPEN, M_VOL, 84}, {K_CRASH, M_VOL, 80}, {K_RIDE, M_VOL, 84}, {K_CRASH, M_SPRING, 14}, {KIT_, M_SIZE, 40}};
static const bb_more M_DRIVEN[] = {{ALL, M_DIST, 44}, {K_HAT, M_DIST, 20}, {K_OPEN, M_DIST, 20}, {KIT_, M_FX(BB_FXM_DIST_CLIP), 96}, {KIT_, M_FX(BB_FXM_DIST_SAT), 70}};
static const bb_more M_ROOM[] = {{ALL, M_SPRING, 28}, {K_KICK, M_SPRING, 8}, {K_SNARE, M_SPRING, 36}, {KIT_, M_SIZE, 44}};
static const bb_more M_DENSE[] = {{K_HAT, M_EMPH, 116}, {K_OPEN, M_EMPH, 120}, {K_TOM1, M_EMPH, 124}, {K_TOM3, M_EMPH, 118}, {K_TOM5, M_EMPH, 112}, {K_CLAP, M_EMPH, 110}, {K_RIDE, M_EMPH, 110},
                                  {K_HAT, M_DECAY, 84}, {K_TOM1, M_DECAY, 96}, {K_TOM3, M_DECAY, 90}, {K_TOM5, M_DECAY, 84}, {K_CLAP, M_DECAY, 76}, {K_RIDE, M_DECAY, 90}, {K_OPEN, M_VOL, 54}};
static const bb_more M_LOGDRUM[] = {{K_CRASH, M_VOL, 20}, {K_CRASH, M_DECAY, 10}, {K_CLAP, M_SPRING, 40}, {K_RIM, M_DELAY, 40}, {K_SNARE, M_SPRING, 30}, {KIT_, M_TIME, 3}, {KIT_, M_REPEAT, 30}, {KIT_, M_SIZE, 56}};
static const bb_more M_FORGE[] = {{ALL, M_SPRING, 40}, {K_KICK, M_SPRING, 10}, {K_KICK, M_DIST, 40}, {K_SNARE, M_DIST, 36}, {K_RIM, M_DIST, 30}, {K_CRASH, M_SPRING, 60}, {K_RIDE, M_SPRING, 56},
    {K_TOM1, M_DELAY, 30}, {ALL, M_RAND, 6}, {KIT_, M_SIZE, 86}, {KIT_, M_TIME, 6}, {KIT_, M_REPEAT, 48}};
static const bb_more M_LATINDUB[] = {{ALL, M_DELAY, 40}, {K_KICK, M_DELAY, 0}, {K_KICK2, M_DELAY, 0}, {5, M_DELAY, 0}, {K_SNARE, M_DELAY, 90}, {K_SNARE, M_SPRING, 60}, {K_RIM, M_DELAY, 100}, {0, M_DELAY, 110}, {26, M_DELAY, 110},
    {K_CLAP, M_SPRING, 80}, {K_KICK, M_DIST, 24}, {K_OPEN, M_PHASE, 60}, {KIT_, M_TIME, 5}, {KIT_, M_REPEAT, 70}, {KIT_, M_SIZE, 100}, {KIT_, M_RATE, 14}};
static const bb_more M_FACTORY[] = {{K_KICK, M_DIST, 30}, {K_SNARE, M_SPRING, 40}, {K_SNARE2, M_SPRING, 40}, {K_TOM1, M_SPRING, 30}, {K_TOM2, M_SPRING, 30}, {K_TOM3, M_SPRING, 30}, {K_TOM4, M_SPRING, 30}, {K_OPEN, M_PHASE, 50},
    {K_RIM, M_DELAY, 40}, {K_HAT2, M_DELAY, 30}, {KIT_, M_SIZE, 70}, {KIT_, M_TIME, 2}, {KIT_, M_REPEAT, 49}, {KIT_, M_RATE, 30}};
static const bb_more M_ENGINEROOM[] = {{ALL, M_PHASE, 40}, {K_KICK, M_PHASE, 0}, {ALL, M_LFO, 30}, {ALL, M_LFO_TO, BB_LFO_LEVEL}, {K_KICK, M_LFO, 0}, {K_SNARE, M_LFO, 0}, {K_KICK, M_DIST, 40}, {K_SNARE, M_DIST, 30}, {ALL, M_SPRING, 24},
    {K_OPEN, M_DELAY, 30}, {KIT_, M_LFO_RATE, 84}, {KIT_, M_LFO_SHAPE, BB_SHAPE_RAMP}, {KIT_, M_RATE, 6}, {KIT_, M_SIZE, 100}, {KIT_, M_TIME, 4}, {KIT_, M_REPEAT, 43}};
static const bb_more M_SPARKS[] = {{ALL, M_DELAY, 50}, {5, M_DELAY, 0}, {6, M_DELAY, 0}, {ALL, M_RAND, 30}, {K_SNARE, M_SPRING, 30}, {K_SNARE2, M_DIST, 60}, {K_KICK, M_DIST, 50}, {KIT_, M_TIME, 1}, {KIT_, M_REPEAT, 64}, {KIT_, M_SIZE, 30}};
static const bb_more M_BLAST[] = {{ALL, M_SPRING, 40}, {ALL, M_DIST, 20}, {K_KICK, M_DIST, 50}, {K_KICK, M_SPRING, 60}, {K_SNARE, M_DELAY, 40}, {K_CRASH, M_DELAY, 40}, {K_OPEN, M_DELAY, 30}, {ALL, M_RAND, 14},
    {KIT_, M_SIZE, 127}, {KIT_, M_TIME, 6}, {KIT_, M_REPEAT, 49}};
static const bb_more M_KLANG[] = {{ALL, M_SPRING, 44}, {ALL, M_RAND, 6}, {K_SNARE, M_DELAY, 24}, {K_BELL, M_DELAY, 40}, {K_CRASH, M_PHASE, 50}, {KIT_, M_SIZE, 104}, {KIT_, M_TIME, 5}, {KIT_, M_REPEAT, 45}, {KIT_, M_RATE, 12}};
static const bb_more M_SCRAP[] = {{ALL, M_DIST, 34}, {ALL, M_RAND, 40}, {ALL, M_SPRING, 24}, {K_SNARE, M_DIST, 70}, {K_KICK, M_DIST, 60}, {K_HAT, M_DELAY, 30}, {K_CLAP, M_DELAY, 50}, {KIT_, M_SIZE, 64}, {KIT_, M_TIME, 2}, {KIT_, M_REPEAT, 55}};
static const bb_more M_DEMO[] = {{ALL, M_DIST, 60}, {K_KICK, M_DIST, 100}, {K_SNARE, M_DIST, 90}, {ALL, M_SPRING, 30}, {K_SNARE, M_DELAY, 50}, {K_CRASH, M_DELAY, 60}, {K_CLAP, M_DELAY, 60}, {ALL, M_RAND, 20},
    {KIT_, M_SIZE, 110}, {KIT_, M_TIME, 5}, {KIT_, M_REPEAT, 60}};
static const bb_more M_DRY[] = {{KIT_, M_SIZE, 64}};                 /* as these machines were: no effects of their own */
static const bb_more M_SPACE[] = {{ALL, M_DELAY, 30}, {K_KICK, M_DELAY, 0}, {K_KICK2, M_DELAY, 0}, {0, M_DELAY, 70}, {1, M_DELAY, 70}, {2, M_DELAY, 70}, {K_SNARE, M_SPRING, 30}, {KIT_, M_TIME, 5}, {KIT_, M_REPEAT, 55}};
static const bb_more M_CLAPTRAP[] = {{ALL, M_SPRING, 30}, {ALL, M_RAND, 14}, {KIT_, M_SIZE, 60}};   /* RANDOM stands in for its humanizer */
static const bb_more M_55[] = {{K_CLAP, M_SPRING, 24}, {K_CRASH, M_SPRING, 20}, {KIT_, M_SIZE, 50}};
static const bb_more M_808[] = {{K_CLAP, M_SPRING, 24}, {KIT_, M_SIZE, 46}};
static const bb_more M_909[] = {{K_CLAP, M_SPRING, 20}, {K_RIM, M_DELAY, 18}, {KIT_, M_TIME, 2}, {KIT_, M_REPEAT, 36}, {KIT_, M_SIZE, 40}};
static const bb_more M_ELECTRO[] = {{K_SNARE, M_SPRING, 50}, {K_CLAP, M_SPRING, 44}, {0, M_DELAY, 62}, {1, M_DELAY, 62}, {2, M_DELAY, 28}, {KIT_, M_SIZE, 70}, {KIT_, M_TIME, 4}, {KIT_, M_REPEAT, 49}};
static const bb_more M_HEX[] = {{K_SNARE, M_SPRING, 44}, {K_TOM1, M_SPRING, 34}, {K_TOM2, M_SPRING, 34}, {K_TOM3, M_SPRING, 34}, {K_TOM4, M_SPRING, 34}, {K_TOM5, M_SPRING, 34}, {K_TOM6, M_SPRING, 34}, {KIT_, M_SIZE, 60}};
static const bb_more M_FUTURE[] = {{0, M_DELAY, 60}, {1, M_PHASE, 84}, {2, M_DIST, 40}, {4, M_PHASE, 110}, {K_OPEN, M_PHASE, 110}, {K_CRASH, M_PHASE, 90}, {K_CRASH, M_DELAY, 40}, {K_TOM4, M_DELAY, 50}, {KIT_, M_RATE, 30}, {KIT_, M_TIME, 5}, {KIT_, M_REPEAT, 55}};
static const bb_more M_GLASS[] = {{ALL, M_DELAY, 34}, {ALL, M_SPRING, 40}, {KIT_, M_TIME, 5}, {KIT_, M_REPEAT, 56}, {KIT_, M_SIZE, 92}};
/* ---- the second twelve: each is one of the first twelve taken somewhere else ---- */
static const bb_more M_BREAK[] = {{K_KICK, M_DIST, 30}, {K_SNARE, M_DIST, 36}, {K_SNARE, M_SPRING, 46}, {K_SNARE, M_DECAY, 78}, {K_CLAP, M_SPRING, 50}, {K_HAT, M_PHASE, 60}, {K_OPEN, M_PHASE, 70}, {K_HAT, M_RAND, 30}, {K_SNARE, M_RAND, 20},
    {KIT_, M_SIZE, 58}, {KIT_, M_RATE, 22}};
static const bb_more M_DUB[] = {{K_KICK, M_ENGINE, EFU_SUB}, {K_KICK, M_DECAY, 84}, {K_KICK2, M_ENGINE, EBB_SOFT}, {K_SNARE, M_ENGINE, E808_RS}, {K_SNARE, M_DELAY, 112}, {K_SNARE, M_SPRING, 70}, {K_SNARE, M_VOL, 127}, {K_SNARE, M_DECAY, 84}, {K_HAT, M_DELAY, 46}, {K_HAT2, M_DELAY, 60}, {K_RIM, M_DELAY, 110}, {K_RIM, M_SPRING, 40},
    {K_SNARE2, M_SPRING, 80}, {K_SNARE2, M_DELAY, 40}, {K_HAT, M_DECAY, 44}, {K_OPEN, M_DELAY, 50}, {K_OPEN, M_PHASE, 60}, {K_CLAP, M_SPRING, 90}, {0, M_DELAY, 90}, {1, M_DELAY, 90}, {3, M_DELAY, 100},
    {KIT_, M_TIME, 5}, {KIT_, M_REPEAT, 72}, {KIT_, M_SIZE, 100}, {KIT_, M_RATE, 14}, {KIT_, M_FX(BB_FXM_DELAY_AGE), 90}, {KIT_, M_FX(BB_FXM_SPRING_DEPTH), 100}};
static const bb_more M_LOFI[] = {{ALL, M_DIST, 22}, {ALL, M_RAND, 26}, {ALL, M_DECAY, 52}, {K_KICK, M_DECAY, 60}, {K_KICK, M_PITCH, 58}, {K_SNARE, M_PITCH, 56}, {K_HAT, M_PITCH, 54}, {K_OPEN, M_PITCH, 54}, {K_OPEN, M_DECAY, 44},
    {K_SNARE, M_SPRING, 20}, {KIT_, M_SIZE, 30}, {KIT_, M_ENV_DECAY, 54}, {KIT_, M_FX(BB_FXM_DIST_AGE), 80}, {KIT_, M_FX(BB_FXM_DIST_CLIP), 40}};
static const bb_more M_BOSSA[] = {{K_SNARE, M_ENGINE, ERK_WB}, {K_SNARE, M_PITCH, 70}, {K_SNARE, M_DECAY, 44}, {K_RIM, M_ENGINE, ECR_CL}, {K_CLAP, M_ENGINE, ECR_MA}, {K_HAT, M_ENGINE, ECR_MA}, {K_HAT, M_DECAY, 44}, {K_HAT2, M_ENGINE, ECR_MA}, {K_HAT2, M_DECAY, 30},
    {K_OPEN, M_ENGINE, ECR_MA}, {K_OPEN, M_DECAY, 90}, {K_KICK, M_DECAY, 52}, {ALL, M_SPRING, 30}, {K_KICK, M_SPRING, 6}, {ALL, M_RAND, 10}, {KIT_, M_SIZE, 46}};
static const bb_more M_BALLAD[] = {{ALL, M_SPRING, 46}, {K_KICK, M_SPRING, 12}, {K_SNARE, M_SPRING, 70}, {K_SNARE, M_DECAY, 80}, {K_SNARE, M_PITCH, 58}, {K_HAT, M_VOL, 80}, {K_HAT2, M_VOL, 80}, {K_OPEN, M_DECAY, 80}, {K_CRASH, M_DECAY, 90},
    {K_KICK, M_PITCH, 60}, {KIT_, M_SIZE, 90}, {KIT_, M_ATTACK, 6}};
static const bb_more M_BASS808[] = {{K_KICK, M_DECAY, 124}, {K_KICK, M_PITCH, 52}, {K_KICK, M_DIST, 20}, {K_KICK2, M_DECAY, 110}, {K_KICK2, M_PITCH, 44}, {5, M_DECAY, 127}, {5, M_PITCH, 38}, {K_SNARE, M_DECAY, 50}, {K_SNARE, M_PITCH, 70},
    {K_HAT, M_DECAY, 40}, {K_HAT2, M_DECAY, 24}, {K_CLAP, M_SPRING, 30}, {KIT_, M_SIZE, 40}};
static const bb_more M_HOUSE[] = {{K_HAT, M_ENGINE, E808_CH}, {K_OPEN, M_ENGINE, E808_OH}, {K_OPEN, M_VOL, 112}, {K_OPEN, M_DECAY, 58}, {K_KICK, M_DECAY, 58}, {K_KICK, M_PITCH, 62}, {K_CLAP, M_SPRING, 44}, {K_CLAP, M_VOL, 108}, {K_SNARE, M_VOL, 88},
    {K_RIM, M_DELAY, 44}, {K_BELL, M_ENGINE, E808_CB}, {K_BELL, M_DELAY, 36}, {KIT_, M_TIME, 5}, {KIT_, M_REPEAT, 46}, {KIT_, M_SIZE, 56}};
static const bb_more M_TECHNO[] = {{K_KICK, M_DIST, 44}, {K_KICK, M_DECAY, 70}, {K_KICK, M_EMPH, 84}, {K_KICK2, M_DIST, 70}, {K_SNARE, M_DIST, 30}, {K_SNARE, M_DECAY, 50}, {K_RIM, M_DELAY, 70}, {K_RIM, M_DIST, 40}, {K_HAT, M_DECAY, 40},
    {K_OPEN, M_DIST, 30}, {K_OPEN, M_PHASE, 50}, {K_CLAP, M_SPRING, 30}, {K_TOM1, M_DELAY, 40}, {K_TOM2, M_DELAY, 40}, {K_TOM3, M_DELAY, 40}, {KIT_, M_TIME, 5}, {KIT_, M_REPEAT, 57}, {KIT_, M_RATE, 10}, {KIT_, M_SIZE, 44}};
static const bb_more M_ARENA[] = {{ALL, M_SPRING, 50}, {K_KICK, M_SPRING, 22}, {K_SNARE, M_SPRING, 90}, {K_SNARE, M_DECAY, 84}, {K_SNARE, M_PITCH, 56}, {K_KICK, M_DECAY, 74}, {K_TOM1, M_DECAY, 90}, {K_TOM2, M_DECAY, 88}, {K_TOM3, M_DECAY, 86},
    {K_TOM4, M_DECAY, 84}, {K_TOM5, M_DECAY, 82}, {K_TOM6, M_DECAY, 80}, {K_HAT, M_SPRING, 10}, {K_HAT2, M_SPRING, 10}, {KIT_, M_SIZE, 110}};
static const bb_more M_PHASEKIT[] = {{ALL, M_PHASE, 127}, {K_KICK, M_PHASE, 40}, {K_KICK2, M_PHASE, 60}, {K_HAT, M_ENGINE, EFU_HISS}, {K_HAT, M_DECAY, 40}, {K_HAT2, M_ENGINE, EFU_HISS}, {K_HAT2, M_DECAY, 24}, {K_OPEN, M_DECAY, 100}, {K_CRASH, M_DECAY, 120},
    {K_SNARE, M_ENGINE, EBB_BRUSH}, {K_SNARE, M_DECAY, 80}, {K_OPEN, M_DELAY, 30}, {KIT_, M_RATE, 18}, {KIT_, M_TIME, 4}, {KIT_, M_REPEAT, 49}};
static const bb_more M_ECHO[] = {{ALL, M_DECAY, 30}, {ALL, M_DELAY, 84}, {K_KICK, M_DELAY, 0}, {K_KICK, M_DECAY, 56}, {K_KICK2, M_DELAY, 30}, {K_SNARE, M_DELAY, 70}, {K_HAT, M_DELAY, 100}, {K_HAT2, M_DELAY, 110}, {ALL, M_RAND, 8},
    {KIT_, M_TIME, 5}, {KIT_, M_REPEAT, 68}};
static const bb_more M_DRIFT[] = {{ALL, M_LFO, 40}, {ALL, M_LFO_TO, BB_LFO_PITCH}, {ALL, M_RAND, 44}, {K_KICK, M_LFO, 10}, {K_KICK, M_RAND, 14}, {K_HAT, M_LFO_TO, BB_LFO_DECAY}, {K_HAT, M_LFO, 90}, {K_OPEN, M_LFO_TO, BB_LFO_EMPHASIS}, {K_OPEN, M_LFO, 100},
    {K_SNARE, M_LFO_TO, BB_LFO_EMPHASIS}, {K_SNARE, M_LFO, 70}, {ALL, M_PHASE, 40}, {K_KICK, M_PHASE, 0}, {ALL, M_SPRING, 20}, {KIT_, M_LFO_RATE, 22}, {KIT_, M_LFO_SHAPE, BB_SHAPE_RANDOM}, {KIT_, M_RATE, 8}, {KIT_, M_SIZE, 70}};

/* ---- Kits of eleven (from Build 22) ----
 * Written for the eleven black keys and nothing else: kick, snare, rim, clap, closed hat, open hat, low, mid and
 * high tom, crash, ride, in that order. None of these is a machine as it was; they are what the machines make
 * possible. HYBRID crosses machines that never met; ECHOES are kits made by an effect; DUST is machines worn out;
 * ALIEN has no drums in it at all. */
#define ELEVEN(k, s, r, c, h, o, l, md, hi, cr, rd) {[K_KICK] = k, [K_SNARE] = s, [K_RIM] = r, [K_CLAP] = c, [K_HAT] = h, [K_OPEN] = o, [K_TOM1] = l, [K_TOM3] = md, [K_TOM5] = hi, [K_CRASH] = cr, [K_RIDE] = rd}
static const bb_more M_66[] = {{K_SNARE, M_SPRING, 16}, {KIT_, M_SIZE, 36}};
static const bb_more M_VL[] = {{K_SNARE, M_DELAY, 20}, {KIT_, M_TIME, 2}, {KIT_, M_REPEAT, 36}};
static const bb_more M_88[] = {{K_SNARE, M_SPRING, 14}, {KIT_, M_SIZE, 34}};
static const bb_more M_MR[] = {{K_SNARE, M_SPRING, 16}, {K_TOM1, M_SPRING, 12}, {K_TOM5, M_SPRING, 12}, {KIT_, M_SIZE, 40}};
static const bb_more M_KPR[] = {{K_CLAP, M_SPRING, 24}, {K_SNARE, M_SPRING, 12}, {KIT_, M_SIZE, 44}};
static const bb_more M_S3[] = {{K_TOM1, M_DELAY, 26}, {K_TOM3, M_DELAY, 26}, {K_TOM5, M_DELAY, 26}, {K_SNARE, M_SPRING, 30}, {KIT_, M_TIME, 4}, {KIT_, M_REPEAT, 45}, {KIT_, M_SIZE, 50}};
static const bb_more M_X89[] = {{K_SNARE, M_SPRING, 18}, {K_CLAP, M_SPRING, 30}, {KIT_, M_SIZE, 40}};
static const bb_more M_BOX9[] = {{K_SNARE, M_SPRING, 20}, {K_RIM, M_SPRING, 26}, {K_RIDE, M_DELAY, 24}, {KIT_, M_SIZE, 44}, {KIT_, M_TIME, 3}, {KIT_, M_REPEAT, 43}};
static const bb_more M_TOY[] = {{ALL, M_RAND, 10}, {K_CLAP, M_SPRING, 30}, {K_RIDE, M_DELAY, 30}, {KIT_, M_SIZE, 30}, {KIT_, M_TIME, 2}, {KIT_, M_REPEAT, 40}};
static const bb_more M_ORGAN[] = {{ALL, M_SPRING, 30}, {K_KICK, M_SPRING, 10}, {KIT_, M_SIZE, 46}, {KIT_, M_FX(BB_FXM_SPRING_DEPTH), 80}};   /* everything through the organ's own spring */
static const bb_more M_PAWN[] = {{K_KICK, M_DIST, 24}, {K_SNARE, M_DIST, 30}, {K_SNARE, M_SPRING, 20}, {ALL, M_RAND, 8}, {KIT_, M_FX(BB_FXM_DIST_AGE), 60}, {KIT_, M_SIZE, 40}};
static const bb_more M_TAPE[] = {{ALL, M_DELAY, 44}, {K_KICK, M_DELAY, 12}, {K_SNARE, M_DELAY, 70}, {K_RIM, M_DELAY, 84}, {KIT_, M_TIME, 5}, {KIT_, M_REPEAT, 74}, {KIT_, M_FX(BB_FXM_DELAY_AGE), 112}, {ALL, M_RAND, 6}};
static const bb_more M_SPRINGS[] = {{ALL, M_SPRING, 50}, {K_KICK, M_SPRING, 14}, {K_SNARE, M_SPRING, 96}, {K_RIM, M_SPRING, 110}, {K_CLAP, M_SPRING, 100}, {KIT_, M_SIZE, 112}, {KIT_, M_FX(BB_FXM_SPRING_DEPTH), 120}, {KIT_, M_FX(BB_FXM_SPRING_SPACE), 127}};
static const bb_more M_PHASED[] = {{K_HAT, M_PHASE, 100}, {K_OPEN, M_PHASE, 120}, {K_CRASH, M_PHASE, 127}, {K_RIDE, M_PHASE, 90}, {K_SNARE, M_PHASE, 50}, {K_TOM1, M_PHASE, 70}, {K_TOM3, M_PHASE, 70}, {K_TOM5, M_PHASE, 70},
                                   {KIT_, M_RATE, 18}, {KIT_, M_FX(BB_FXM_PHASE_FBK), 112}, {KIT_, M_FX(BB_FXM_PHASE_DEPTH), 127}};
static const bb_more M_CAVE[] = {{ALL, M_SPRING, 70}, {ALL, M_DELAY, 30}, {K_KICK, M_DELAY, 0}, {KIT_, M_SIZE, 127}, {KIT_, M_FX(BB_FXM_SPRING_DEPTH), 127}, {KIT_, M_TIME, 7}, {KIT_, M_REPEAT, 55}, {KIT_, M_FX(BB_FXM_DELAY_AGE), 90}, {KIT_, M_RELEASE, 127}};
static const bb_more M_SLAP[] = {{K_SNARE, M_DELAY, 90}, {K_RIM, M_DELAY, 100}, {K_CLAP, M_DELAY, 80}, {K_KICK, M_DELAY, 30}, {K_HAT, M_DELAY, 40}, {KIT_, M_TIME, 1}, {KIT_, M_REPEAT, 22}, {KIT_, M_FX(BB_FXM_DELAY_AGE), 70},
                                 {K_SNARE, M_SPRING, 20}, {KIT_, M_SIZE, 30}};                   /* one quick repeat, as a tape machine's two heads gave */
static const bb_more M_CASSETTE[] = {{ALL, M_DIST, 56}, {ALL, M_RAND, 14}, {KIT_, M_FX(BB_FXM_DIST_CLIP), 30}, {KIT_, M_FX(BB_FXM_DIST_SAT), 80}, {KIT_, M_FX(BB_FXM_DIST_AGE), 112}, {K_SNARE, M_SPRING, 20}, {KIT_, M_SIZE, 40}};
static const bb_more M_BLOWN[] = {{K_KICK, M_DIST, 127}, {K_KICK, M_DECAY, 100}, {K_SNARE, M_DIST, 80}, {K_CLAP, M_DIST, 60}, {K_TOM1, M_DIST, 100}, {K_TOM3, M_DIST, 100}, {K_TOM5, M_DIST, 100},
                                  {KIT_, M_FX(BB_FXM_DIST_CLIP), 127}, {KIT_, M_FX(BB_FXM_DIST_SAT), 110}, {KIT_, M_FX(BB_FXM_DIST_AGE), 40}};
static const bb_more M_RADIO[] = {{ALL, M_DIST, 127}, {KIT_, M_FX(BB_FXM_DIST_CLIP), 44}, {KIT_, M_FX(BB_FXM_DIST_SAT), 30}, {KIT_, M_FX(BB_FXM_DIST_AGE), 127}, {ALL, M_SPRING, 16}, {KIT_, M_SIZE, 24}};   /* a rhythm box heard from the next room */
static const bb_more M_FUZZ[] = {{ALL, M_DIST, 100}, {K_HAT, M_DIST, 50}, {K_OPEN, M_DIST, 50}, {KIT_, M_FX(BB_FXM_DIST_CLIP), 112}, {KIT_, M_FX(BB_FXM_DIST_SAT), 127}, {KIT_, M_FX(BB_FXM_DIST_AGE), 70}};
static const bb_more M_WORN[] = {{ALL, M_DIST, 40}, {ALL, M_RAND, 22}, {K_KICK, M_PITCH, 58}, {K_SNARE, M_PITCH, 60}, {KIT_, M_FX(BB_FXM_DIST_CLIP), 60}, {KIT_, M_FX(BB_FXM_DIST_AGE), 96}, {K_CLAP, M_SPRING, 30}, {KIT_, M_SIZE, 50}};
static const bb_more M_INSECTS[] = {{ALL, M_RAND, 44}, {ALL, M_PHASE, 40}, {K_OPEN, M_DELAY, 50}, {K_RIDE, M_DELAY, 60}, {KIT_, M_RATE, 70}, {KIT_, M_TIME, 0}, {KIT_, M_REPEAT, 66}, {KIT_, M_FX(BB_FXM_PHASE_FBK), 90}};
static const bb_more M_UNDERSEA[] = {{ALL, M_SPRING, 60}, {ALL, M_DELAY, 36}, {ALL, M_LFO, 40}, {ALL, M_LFO_TO, BB_LFO_PITCH}, {KIT_, M_LFO_RATE, 14}, {KIT_, M_SIZE, 120}, {KIT_, M_FX(BB_FXM_SPRING_DEPTH), 120},
                                     {KIT_, M_TIME, 6}, {KIT_, M_REPEAT, 68}, {KIT_, M_FX(BB_FXM_DELAY_AGE), 120}, {KIT_, M_FX(BB_FXM_DIST_AGE), 100}, {ALL, M_DIST, 30}};
static const bb_more M_CLOCK[] = {{ALL, M_RAND, 4}, {K_CRASH, M_SPRING, 30}, {KIT_, M_SIZE, 20}};
static const bb_more M_THUNDER[] = {{ALL, M_SPRING, 64}, {K_KICK, M_DIST, 50}, {K_SNARE, M_DIST, 40}, {ALL, M_RAND, 26}, {KIT_, M_SIZE, 127}, {KIT_, M_FX(BB_FXM_SPRING_DEPTH), 127}, {KIT_, M_FX(BB_FXM_DIST_CLIP), 90}, {KIT_, M_FX(BB_FXM_DIST_AGE), 80}};
static const bb_more M_TINTOY[] = {{K_SNARE, M_DELAY, 24}, {K_CLAP, M_DELAY, 24}, {KIT_, M_TIME, 2}, {KIT_, M_REPEAT, 40}, {ALL, M_RAND, 6}};
static const bb_more M_HALL[] = {{ALL, M_SPRING, 22}, {K_KICK, M_SPRING, 6}, {K_SNARE, M_SPRING, 34}, {KIT_, M_SIZE, 70}};
static const bb_more M_SYNCITY[] = {{K_TOM1, M_DELAY, 30}, {K_TOM3, M_DELAY, 30}, {K_TOM5, M_DELAY, 30}, {K_CLAP, M_SPRING, 30}, {K_SNARE, M_SPRING, 20}, {KIT_, M_TIME, 4}, {KIT_, M_REPEAT, 43}, {KIT_, M_SIZE, 50}};
static const bb_more M_COLD[] = {{ALL, M_SPRING, 30}, {K_KICK, M_SPRING, 4}, {K_CLAP, M_SPRING, 60}, {K_SNARE, M_SPRING, 44}, {KIT_, M_SIZE, 90}, {K_HAT, M_PHASE, 30}, {K_OPEN, M_PHASE, 30}, {KIT_, M_RATE, 20}};
static const bb_more M_NIGHTBUS[] = {{ALL, M_DELAY, 44}, {K_KICK, M_DELAY, 0}, {ALL, M_SPRING, 30}, {KIT_, M_TIME, 5}, {KIT_, M_REPEAT, 55}, {KIT_, M_SIZE, 80}, {ALL, M_RAND, 14}};
static const bb_more M_HALFLIFE[] = {{ALL, M_PHASE, 90}, {K_KICK, M_PHASE, 0}, {KIT_, M_RATE, 40}, {K_SNARE, M_DELAY, 30}, {K_CLAP, M_DELAY, 30}, {KIT_, M_TIME, 3}, {KIT_, M_REPEAT, 49}, {ALL, M_RAND, 20}};
static const bb_more M_FIELD[] = {{K_SNARE, M_SPRING, 10}, {K_CLAP, M_SPRING, 16}, {KIT_, M_SIZE, 30}, {ALL, M_DIST, 20}, {KIT_, M_FX(BB_FXM_DIST_SAT), 60}};
static const bb_more M_PAPERCLIP[] = {{ALL, M_DELAY, 30}, {K_KICK, M_DELAY, 0}, {KIT_, M_TIME, 1}, {KIT_, M_REPEAT, 22}, {ALL, M_RAND, 8}};
static const bb_more M_RUBBER[] = {{ALL, M_LFO, 40}, {ALL, M_LFO_TO, BB_LFO_PITCH}, {KIT_, M_LFO_RATE, 30}, {ALL, M_DELAY, 24}, {K_KICK, M_DELAY, 0}, {KIT_, M_TIME, 3}, {KIT_, M_REPEAT, 49}, {ALL, M_PHASE, 30}, {KIT_, M_RATE, 14}, {ALL, M_RAND, 20}};
static const bb_more M_CRUSHED[] = {{ALL, M_DIST, 127}, {KIT_, M_FX(BB_FXM_DIST_CLIP), 110}, {KIT_, M_FX(BB_FXM_DIST_SAT), 40}, {KIT_, M_FX(BB_FXM_DIST_AGE), 100}, {K_CLAP, M_SPRING, 20}, {KIT_, M_SIZE, 24}};
static const bb_more M_EXPOSURE[] = {{ALL, M_DELAY, 90}, {KIT_, M_TIME, 6}, {KIT_, M_REPEAT, 74}, {KIT_, M_FX(BB_FXM_DELAY_AGE), 110}, {ALL, M_SPRING, 24}, {KIT_, M_SIZE, 110}, {ALL, M_RAND, 16}};
static const bb_more M_MAGNET[] = {{ALL, M_PHASE, 100}, {KIT_, M_RATE, 8}, {KIT_, M_FX(BB_FXM_PHASE_DEPTH), 110}, {KIT_, M_FX(BB_FXM_PHASE_FBK), 90}, {ALL, M_SPRING, 30}, {KIT_, M_SIZE, 80}, {ALL, M_RAND, 12}};
static const bb_more M_WORKBENCH[] = {{ALL, M_RAND, 6}};
static const bb_more M_PIKES[] = {{ALL, M_SPRING, 34}, {K_KICK, M_SPRING, 8}, {ALL, M_RAND, 6}};
static const bb_more M_LIGHTWHEEL[] = {{ALL, M_SPRING, 16}, {KIT_, M_SIZE, 60}};
static const bb_more M_VALVESHED[] = {{ALL, M_SPRING, 34}, {K_KICK, M_SPRING, 8}, {KIT_, M_SIZE, 60}, {ALL, M_DIST, 30}, {KIT_, M_FX(BB_FXM_DIST_SAT), 90}, {KIT_, M_FX(BB_FXM_DIST_AGE), 60}, {ALL, M_RAND, 8}};
static const bb_more M_TAPECLUB[] = {{ALL, M_DELAY, 70}, {K_KICK, M_DELAY, 20}, {KIT_, M_TIME, 5}, {KIT_, M_REPEAT, 66}, {KIT_, M_FX(BB_FXM_DELAY_AGE), 127}, {ALL, M_RAND, 12}};
static const bb_more M_BONGOROBOT[] = {{ALL, M_RAND, 40}, {ALL, M_SPRING, 14}, {KIT_, M_SIZE, 30}};
static const bb_more M_GARAGE[] = {{ALL, M_DIST, 90}, {KIT_, M_FX(BB_FXM_DIST_CLIP), 50}, {KIT_, M_FX(BB_FXM_DIST_SAT), 100}, {KIT_, M_FX(BB_FXM_DIST_AGE), 40}, {K_SNARE, M_SPRING, 20}, {KIT_, M_SIZE, 30}};
static const bb_more M_ZAPGUN[] = {{ALL, M_DELAY, 40}, {K_KICK, M_DELAY, 0}, {K_CRASH, M_PHASE, 80}, {K_RIDE, M_PHASE, 80}, {KIT_, M_TIME, 2}, {KIT_, M_REPEAT, 60}, {KIT_, M_RATE, 90}, {ALL, M_RAND, 12}};
/* ---- A second batch of kits of eleven (Build 26) ----
 * POCKET: the cheapest sounds there are, taken seriously. DISCO: the Synare's dive and what stood beside it.
 * GHOST: kits you can hardly hear hitting. METAL: struck metal, tuned, no skins. */
static const bb_more M_VLPOP[] = {{ALL, M_DELAY, 30}, {K_KICK, M_DELAY, 0}, {K_SNARE, M_SPRING, 36}, {KIT_, M_TIME, 3}, {KIT_, M_REPEAT, 49}, {KIT_, M_SIZE, 40}};
static const bb_more M_DADA[] = {{K_SNARE, M_SPRING, 20}, {K_CLAP, M_SPRING, 30}, {KIT_, M_SIZE, 30}};
static const bb_more M_BATTERY[] = {{ALL, M_DIST, 50}, {ALL, M_RAND, 30}, {KIT_, M_FX(BB_FXM_DIST_CLIP), 36}, {KIT_, M_FX(BB_FXM_DIST_AGE), 120}, {ALL, M_LFO, 20}, {ALL, M_LFO_TO, BB_LFO_PITCH}, {KIT_, M_LFO_RATE, 8}};   /* flat batteries: dull, unsteady, sagging */
static const bb_more M_ARCADE[] = {{ALL, M_DELAY, 24}, {K_KICK, M_DELAY, 0}, {K_CRASH, M_PHASE, 70}, {KIT_, M_TIME, 1}, {KIT_, M_REPEAT, 55}, {KIT_, M_RATE, 100}, {ALL, M_RAND, 6}};
static const bb_more M_DIVEBAR[] = {{K_TOM1, M_SPRING, 40}, {K_TOM3, M_SPRING, 40}, {K_TOM5, M_SPRING, 40}, {K_SNARE, M_SPRING, 24}, {K_CLAP, M_SPRING, 36}, {KIT_, M_SIZE, 60}, {KIT_, M_FX(BB_FXM_SPRING_DEPTH), 90}};
static const bb_more M_LASER[] = {{ALL, M_DELAY, 36}, {K_KICK, M_DELAY, 0}, {K_HAT, M_DELAY, 10}, {KIT_, M_TIME, 4}, {KIT_, M_REPEAT, 64}, {KIT_, M_FX(BB_FXM_DELAY_AGE), 30}, {K_CRASH, M_PHASE, 90}, {KIT_, M_RATE, 60}};
static const bb_more M_ROLLER[] = {{K_HAT, M_PHASE, 90}, {K_OPEN, M_PHASE, 110}, {K_CRASH, M_PHASE, 110}, {K_RIDE, M_PHASE, 80}, {K_CLAP, M_SPRING, 44}, {K_TOM1, M_DELAY, 20}, {K_TOM3, M_DELAY, 20}, {K_TOM5, M_DELAY, 20},
                                   {KIT_, M_RATE, 30}, {KIT_, M_FX(BB_FXM_PHASE_FBK), 96}, {KIT_, M_SIZE, 56}, {KIT_, M_TIME, 4}, {KIT_, M_REPEAT, 43}};
static const bb_more M_MIRROR[] = {{ALL, M_SPRING, 30}, {K_KICK, M_SPRING, 6}, {K_SNARE, M_SPRING, 60}, {K_CLAP, M_SPRING, 70}, {K_RIDE, M_DELAY, 40}, {KIT_, M_SIZE, 90}, {KIT_, M_FX(BB_FXM_SPRING_SPACE), 127}, {KIT_, M_TIME, 5}, {KIT_, M_REPEAT, 49}};
static const bb_more M_SEANCE[] = {{ALL, M_SPRING, 80}, {ALL, M_DELAY, 30}, {ALL, M_RAND, 20}, {KIT_, M_ATTACK, 40}, {KIT_, M_SIZE, 127}, {KIT_, M_FX(BB_FXM_SPRING_DEPTH), 127}, {KIT_, M_TIME, 7}, {KIT_, M_REPEAT, 60}, {KIT_, M_FX(BB_FXM_DELAY_AGE), 127}};
static const bb_more M_FOG[] = {{ALL, M_DIST, 127}, {KIT_, M_FX(BB_FXM_DIST_CLIP), 10}, {KIT_, M_FX(BB_FXM_DIST_AGE), 127}, {ALL, M_SPRING, 50}, {KIT_, M_SIZE, 100}, {KIT_, M_ATTACK, 24}, {ALL, M_RAND, 12}};   /* everything with its top taken off, in a large room */
static const bb_more M_ATTIC[] = {{ALL, M_RAND, 36}, {ALL, M_SPRING, 24}, {K_RIDE, M_DELAY, 50}, {K_CRASH, M_DELAY, 40}, {KIT_, M_SIZE, 44}, {KIT_, M_TIME, 6}, {KIT_, M_REPEAT, 57}, {KIT_, M_FX(BB_FXM_DELAY_AGE), 110}};
static const bb_more M_MUSICBOX[] = {{ALL, M_DELAY, 28}, {ALL, M_SPRING, 30}, {KIT_, M_TIME, 4}, {KIT_, M_REPEAT, 53}, {KIT_, M_SIZE, 70}, {ALL, M_RAND, 4}};
static const bb_more M_GAMELAN[] = {{ALL, M_SPRING, 40}, {ALL, M_RAND, 6}, {KIT_, M_SIZE, 100}, {KIT_, M_FX(BB_FXM_SPRING_DEPTH), 110}};
static const bb_more M_FOUNDRY[] = {{ALL, M_DIST, 36}, {ALL, M_SPRING, 44}, {KIT_, M_FX(BB_FXM_DIST_CLIP), 80}, {KIT_, M_SIZE, 110}, {ALL, M_RAND, 14}};
static const bb_more M_CHIMES[] = {{ALL, M_DELAY, 40}, {ALL, M_PHASE, 30}, {KIT_, M_TIME, 5}, {KIT_, M_REPEAT, 66}, {KIT_, M_RATE, 20}, {KIT_, M_FX(BB_FXM_DELAY_AGE), 20}};
static const bb_more M_BRAKE[] = {{K_KICK, M_DIST, 50}, {K_SNARE, M_DIST, 40}, {K_SNARE, M_SPRING, 30}, {KIT_, M_FX(BB_FXM_DIST_CLIP), 70}, {KIT_, M_SIZE, 50}, {ALL, M_RAND, 10}};
static const bb_kit KIT[] = {
    /* ---- STUDIO ---- */
    /* the default: the Big Beat's own kick, snare, clap and hats, the new sounds below them, the 808 beside them */
    {"BIG BEAT", 0, 64, 64, 0, {E(EBB_SKIN), E(EBB_GLASS), E(EBB_BRUSH), E(EBB_ZAP), E(EBB_SOFT), E(EBB_FM), E(E808_BD), E(EBB_BD), E(E808_RS), E(EBB_SD), E(EBB_CP), E(E808_SD),
        E(E808_LT), E(EBB_CH), E(E909_LT), E(E808_CH), E(E808_MT), E(EBB_OH), E(E909_MT), E(E808_HT), E(E808_CY), E(E909_HT), E(EGM_RIDE), E(EGM_CHINA), E(EGM_BELL), E(EGM_TAMB), E(EGM_SPLASH)}, MORE(M_BIG)},
    /* quiet: felt, brushes, skins and glass; almost no drive; every hit a little different */
    {"SOFT", 0, 6, 16, 18, {E(EBB_SKIN), E(EBB_GLASS), E(EBB_BRUSH), T(EBB_GLASS, 48, 80), T(EBB_SOFT, 56, 90), T(EBB_SOFT, 70, 50), T(EBB_SOFT, 60, 80), E(EBB_SOFT), T(ECR_CL, 40, 64), E(EBB_BRUSH), T(EBB_BRUSH, 80, 40), T(ERK_SD, 60, 60),
        T(EBB_SKIN, 44, 80), T(ECR_MA, 64, 50), T(EBB_SKIN, 52, 74), T(ERK_CH, 64, 40), T(EBB_SKIN, 60, 70), T(EFU_HISS, 64, 50), E(EBB_SKIN), T(EBB_SKIN, 72, 60), T(ERK_CY, 56, 90), T(EBB_SKIN, 80, 56), T(EBB_GLASS, 70, 90), T(EBB_GLASS, 36, 110), T(EBB_GLASS, 82, 70), E(EGM_TAMB), T(EBB_GLASS, 96, 50)}, LIFT(M_SOFT, 3)},
    /* everything driven: the FM kick, the big snare tuned down, zaps and clangs, the output stage near its top */
    {"HARD", 0, 112, 104, 0, {E(EFU_CLANG), T(EBB_ZAP, 44, 90), E(EFU_PULSE), T(E909_RS, 40, 64), T(EBB_SD, 50, 80), T(EBB_FM, 50, 100), T(EBB_BD, 56, 90), E(EBB_FM), E(E909_RS), T(EBB_SD, 56, 70), E(EBB_CP), T(E909_SD, 56, 70),
        T(E909_LT, 52, 80), E(EBB_CH), E(E909_LT), T(EBB_CH, 64, 36), E(E909_MT), E(EBB_OH), T(E909_MT, 72, 64), E(E909_HT), E(EGM_CHINA), T(E909_HT, 72, 64), E(EGM_RIDE), T(EGM_CHINA, 48, 100), T(EFU_CLANG, 64, 50), E(EGM_TAMB), E(EGM_SPLASH)}, MORE(M_HARD)},
    /* as little as possible: ticks, a sub, claves, short dry hits; clean */
    {"MINIMAL", 0, 0, 30, 0, {E(EFU_TICK), T(EFU_TICK, 90, 30), E(ECR_CL), E(EFU_PULSE), T(ECR_SD, 64, 40), E(EFU_SUB), T(ECR_BD, 60, 60), T(EBB_SOFT, 64, 56), E(E808_RS), T(E808_SD, 64, 40), T(E808_CP, 64, 40), T(ERK_SD, 70, 40),
        T(ECR_LC, 56, 60), T(ECR_CH, 64, 40), E(ECR_LC), E(EFU_TICK), E(ECR_LB), T(ECR_OH, 64, 40), T(ECR_LB, 72, 60), E(ECR_HB), T(ECR_CY, 64, 50), T(ECR_HB, 74, 60), T(EGM_RIDE, 64, 50), E(EFU_HISS), T(EBB_GLASS, 80, 40), E(ECR_MA), T(EFU_TICK, 100, 20)}, LIFT(M_MINIMAL, 3)},
    /* the Big Beat kit as a break off a record: driven, the snare in a spring, the hats through a slow phaser */
    {"BREAK", 0, 92, 96, 6, {{0, 0, 0}}, BASED(M_BREAK, "BIG BEAT", 0)},
    /* the Big Beat kit lower, shorter, rougher, and never twice the same */
    {"LOFI", 0, 84, 40, 0, {{0, 0, 0}}, BASED(M_LOFI, "BIG BEAT", 0)},
    /* ---- BOXES ---- */
    /* 1931, before there were drum machines: the first sixteen keys are the first sixteen harmonics of a low A, as on the instrument, which pulsed each as many times as its number. The same again, short, above. */
    {"COWELL", 1, 0, 10, 0, {T(ERH_LOW, 0, 64), E(ERH_LOW), T(ERH_LOW, 101, 64), T(ERH_LOW, 127, 64), T(ERH_HIGH, 21, 64), T(ERH_HIGH, 37, 64), T(ERH_HIGH, 52, 64), E(ERH_HIGH), T(ERH_HIGH, 75, 64),
        T(ERH_HIGH, 85, 64), T(ERH_HIGH, 93, 64), T(ERH_HIGH, 101, 64), T(ERH_HIGH, 109, 64), T(ERH_HIGH, 116, 64), T(ERH_HIGH, 122, 64), T(ERH_HIGH, 127, 64), T(ERH_LOW, 0, 24), T(ERH_LOW, 64, 24),
        T(ERH_LOW, 101, 24), T(ERH_LOW, 127, 24), T(ERH_HIGH, 21, 24), T(ERH_HIGH, 37, 24), T(ERH_HIGH, 52, 24), T(ERH_HIGH, 64, 24), T(ERH_HIGH, 75, 24), T(ERH_HIGH, 85, 24), T(ERH_HIGH, 93, 24)}, LIFT(M_DRY, 3)},
    /* 1959, valves: its ten sounds. It had no snare; its brush stands where a snare would. */
    {"SIDEMAN", 1, 0, 10, 0, {E(ESM_TB1), E(ESM_TB2), E(ESM_WB), E(ESM_CL), T(ESM_TB1, 50, 70), T(ESM_WB, 80, 40), T(ESM_BD, 72, 50), E(ESM_BD), E(ESM_CL),
        E(ESM_BR), T(ESM_WB, 64, 30), T(ESM_BR, 76, 44), T(ESM_T1, 48, 70), E(ESM_MA), E(ESM_T1), T(ESM_MA, 64, 36), T(ESM_T1, 80, 60), T(ESM_BR, 64, 100),
        E(ESM_T2), T(ESM_T2, 76, 60), E(ESM_CY), T(ESM_T2, 90, 50), T(ESM_CY, 74, 50), T(ESM_CY, 52, 90), T(ESM_TB2, 80, 60), T(ESM_MA, 80, 90), T(ESM_CY, 88, 36)}, LIFT(M_DRY, 5)},
    /* 1966: the quijada (on the clap key), guiro and tambourine it is known for; its bass drum is tuned up the tom keys */
    {"POPS", 1, 6, 16, 0, {E(EMP_QU), T(EMP_QU, 80, 50), E(EMP_GU), T(EMP_GU, 80, 50), T(EMP_TA, 50, 90), T(EMP_RS, 50, 90), T(EMP_BD, 72, 50), E(EMP_BD), E(EMP_RS),
        E(EMP_SD), T(EMP_QU, 64, 40), T(EMP_SD, 72, 56), T(EMP_BD, 84, 70), E(EMP_HH), T(EMP_BD, 90, 66), T(EMP_HH, 64, 36), T(EMP_BD, 96, 62), T(EMP_HH, 64, 110),
        T(EMP_BD, 102, 58), T(EMP_BD, 108, 54), E(EMP_CY), T(EMP_BD, 114, 50), T(EMP_CY, 74, 50), T(EMP_CY, 52, 90), T(EMP_RS, 80, 90), E(EMP_TA), T(EMP_CY, 88, 36)}, LIFT(M_DRY, 4)},
    /* 1967: five sounds (bass drum, snare, cymbal, claves, cowbell); the cymbal cut short stands in for hats */
    {"ACE", 1, 6, 16, 0, {E(EAC_CL), T(EAC_CL, 80, 50), E(EAC_CB), T(EAC_CB, 80, 60), T(EAC_CB, 50, 80), T(EAC_CL, 50, 80), T(EAC_BD, 72, 50), E(EAC_BD), T(EAC_CL, 70, 40),
        E(EAC_SD), T(EAC_SD, 80, 36), T(EAC_SD, 72, 56), T(EAC_BD, 84, 70), T(EAC_CY, 80, 14), T(EAC_BD, 90, 66), T(EAC_CY, 84, 8), T(EAC_BD, 96, 62), T(EAC_CY, 70, 40),
        T(EAC_BD, 102, 58), T(EAC_BD, 108, 54), E(EAC_CY), T(EAC_BD, 114, 50), T(EAC_CY, 74, 50), T(EAC_CY, 52, 90), E(EAC_CB), T(EAC_CY, 96, 20), T(EAC_CY, 88, 36)}, LIFT(M_DRY, 4)},
    /* the 1960s: the rhythm box on top of the organ, clean and small */
    {"KING", 1, 10, 20, 0, {E(ERK_WB), E(ERK_LB), E(ERK_HB), T(ERK_WB, 80, 64), T(ERK_SD, 56, 64), T(ERK_BD, 56, 80), T(ERK_BD, 72, 50), E(ERK_BD), T(ERK_WB, 72, 40), E(ERK_SD), T(ERK_SD, 80, 40), T(ERK_SD, 72, 56),
        T(ERK_LB, 48, 80), E(ERK_CH), E(ERK_LB), T(ERK_CH, 64, 36), T(ERK_LB, 76, 64), E(ERK_OH), E(ERK_HB), T(ERK_HB, 76, 64), E(ERK_CY), T(ERK_HB, 88, 56), T(ERK_CY, 72, 50), T(ERK_CY, 54, 90), T(ERK_WB, 96, 50), T(ERK_CH, 80, 40), T(ERK_CY, 90, 36)}, LIFT(M_RK, 4)},
    /* the rhythm box playing a bossa: wood block for the snare, claves, maracas for hats */
    {"BOSSA", 1, 6, 14, 0, {{0, 0, 0}}, BASED(M_BOSSA, "KING", 5)},
    /* the rhythm box late in the evening: a brush for a snare, everything quieter and further off */
    {"LOUNGE", 1, 4, 10, 8, {{0, 0, 0}}, BASED(M_LOUNGE, "KING", 5)},
    /* ---- PRESET ---- */
    /* 1972, the first Roland: sine drums and shaped noise; its claves and maracas are the CR's */
    {"77", 2, 8, 18, 0, {E(E77_GU), T(E77_GU, 80, 50), E(E77_CB), T(E77_CB, 80, 60), E(ECR_CL), E(ECR_MA), T(E77_BD, 72, 50), E(E77_BD), E(E77_RS),
        E(E77_SD), T(E77_GU, 64, 40), T(E77_SD, 72, 56), T(E77_LC, 48, 70), E(E77_HH), E(E77_LC), T(E77_HH, 64, 36), E(E77_LB), E(E77_OH),
        T(E77_LB, 76, 60), E(E77_HB), E(E77_CY), T(E77_HB, 78, 56), T(E77_CY, 74, 50), T(E77_CY, 52, 90), E(E77_CB), E(E77_TA), T(E77_CY, 88, 36)}, LIFT(M_DRY, 4)},
    /* 1978: congas, bongos, claves and maracas beside a short dry kit */
    {"CR", 2, 14, 24, 0, {E(ECR_CL), E(ECR_LC), E(ECR_LB), E(ECR_HB), E(ECR_MA), E(ECR_CB), T(ECR_BD, 58, 80), E(ECR_BD), T(ECR_CL, 52, 64), E(ECR_SD), T(ECR_SD, 76, 40), T(ECR_SD, 70, 60),
        T(ECR_LC, 52, 70), E(ECR_CH), E(ECR_LC), T(ECR_CH, 64, 36), E(ECR_LB), E(ECR_OH), T(ECR_LB, 72, 64), E(ECR_HB), E(ECR_CY), T(ECR_HB, 74, 60), T(ECR_CY, 72, 50), T(ECR_CY, 54, 90), E(ECR_CB), E(EGM_TAMB), T(ECR_MA, 64, 90)}, LIFT(M_CR, 4)},
    /* the CR slow and far away: everything in a long spring, the hats held back */
    {"BALLAD", 2, 8, 16, 6, {{0, 0, 0}}, BASED(M_BALLAD, "CR", 4)},
    /* 1976-79: the CR's dry kit with a drum synthesiser's falling toms on the six tom keys, its noise and its bell */
    {"DISCO", 2, 24, 40, 4, {E(ECR_CL), E(ECR_LC), E(ECR_LB), E(ECR_HB), E(ECR_MA), E(ECR_CB), T(ECR_BD, 58, 80), E(ECR_BD), T(ECR_CL, 52, 64), E(ECR_SD), E(E808_CP), E(ESY_NOISE),
        T(ESY_TOM, 40, 80), E(ECR_CH), T(ESY_TOM, 50, 76), T(ECR_CH, 64, 36), T(ESY_TOM, 60, 72), E(ECR_OH), T(ESY_TOM, 70, 68), T(ESY_TOM, 80, 64), E(ECR_CY), T(ESY_TOM, 92, 60), T(ECR_CY, 72, 50), T(ECR_CY, 54, 90), E(ESY_BELL), E(EGM_TAMB), T(ECR_MA, 64, 90)}, LIFT(M_DISCO, 3)},
    /* 1979: the KR-55's twelve tones */
    {"KR", 2, 20, 40, 0, {E(EKR_CL), T(EKR_CL, 80, 50), E(EKR_CB), T(EKR_CB, 80, 60), E(EKR_LC), E(EKR_HC), T(EKR_BD, 72, 50), E(EKR_BD), E(EKR_RS),
        E(EKR_SD), T(EKR_SD, 80, 36), T(EKR_SD, 72, 56), T(EKR_TT, 44, 70), E(EKR_CH), T(EKR_TT, 56, 66), T(EKR_CH, 64, 36), E(EKR_TT), E(EKR_OH),
        T(EKR_TT, 78, 60), E(EKR_LC), E(EKR_CY), E(EKR_HC), T(EKR_CY, 74, 50), T(EKR_CY, 52, 90), E(EKR_CB), T(EKR_CH, 80, 40), T(EKR_CY, 88, 36)}, LIFT(M_DRY, 3)},
    /* ---- ANALOGUE ---- */
    /* 1980: the whole 808 and nothing else, with long, short and tuned spares */
    {"66", 2, 14, 30, 0, ELEVEN(E(E66_BD), E(E66_SD), T(E66_SD, 96, 24), T(E66_SD, 50, 90), E(E66_HH), E(E66_OH), T(E66_BD, 84, 60), T(E66_BD, 96, 54), T(E66_BD, 108, 48), T(E66_HH, 50, 127), T(E66_HH, 80, 127)), LIFT(M_66, 3)},
    {"VL-1", 2, 0, 20, 0, ELEVEN(E(EVL_PO), E(EVL_SHA), E(EVL_PI), T(EVL_SHA, 80, 40), T(EVL_PI, 100, 40), T(EVL_SHA, 64, 100), T(EVL_PO, 76, 64), T(EVL_PO, 90, 64), T(EVL_PO, 104, 64), T(EVL_SHA, 50, 127), T(EVL_PI, 84, 90)), LIFT(M_VL, 9)},
    {"808", 3, 30, 40, 0, {E(E808_CB), T(E808_CP, 50, 64), T(E808_RS, 54, 64), T(E808_CY, 76, 40), T(E808_SD, 52, 64), T(E808_BD, 56, 100), T(E808_BD, 64, 40), E(E808_BD), E(E808_RS), E(E808_SD), E(E808_CP), T(E808_SD, 72, 64),
        E(E808_LT), E(E808_CH), T(E808_LT, 72, 64), T(E808_CH, 64, 30), E(E808_MT), E(E808_OH), T(E808_MT, 72, 64), E(E808_HT), E(E808_CY), T(E808_HT, 72, 64), T(E808_CY, 74, 50), T(E808_CY, 52, 90), E(E808_CB), T(E808_CB, 84, 40), T(E808_CY, 88, 36)}, MORE(M_808)},
    /* 1980: the DR-55's four sounds, with a clap box of the same year beside it for the clap and crash it lacked */
    {"55", 3, 24, 44, 0, {T(E55_RS, 50, 80), T(E55_RS, 80, 50), T(ECT_CLAP, 50, 70), T(ECT_CLAP, 80, 50), T(ECT_CRASH, 50, 90), T(ECT_CRASH, 90, 40), T(E55_BD, 72, 50), E(E55_BD), E(E55_RS),
        E(E55_SD), E(ECT_CLAP), T(E55_SD, 72, 56), T(E55_BD, 84, 70), E(E55_HH), T(E55_BD, 90, 66), T(E55_HH, 64, 36), T(E55_BD, 96, 62), T(E55_HH, 64, 110),
        T(E55_BD, 102, 58), T(E55_BD, 108, 54), E(ECT_CRASH), T(E55_BD, 114, 50), T(ECT_CRASH, 76, 70), T(ECT_CRASH, 44, 110), T(E55_RS, 40, 100), T(E55_HH, 90, 30), T(ECT_CRASH, 96, 40)}, LIFT(M_55, 3)},
    /* 1981: the seven sounds of the 606, with tuned spares where it had none (it had no rim shot and no clap) */
    {"606", 3, 30, 50, 0, {T(E606_HT, 96, 40), T(E606_SD, 80, 40), T(E606_LT, 40, 90), T(E606_CY, 80, 40), T(E606_SD, 52, 70), T(E606_BD, 54, 90), T(E606_BD, 70, 44), E(E606_BD), T(E606_HT, 110, 24), E(E606_SD), T(E606_SD, 76, 36), T(E606_SD, 72, 56),
        T(E606_LT, 52, 70), E(E606_CH), E(E606_LT), T(E606_CH, 64, 30), T(E606_LT, 76, 64), E(E606_OH), T(E606_HT, 56, 64), E(E606_HT), E(E606_CY), T(E606_HT, 76, 60), T(E606_CY, 74, 50), T(E606_CY, 52, 90), T(E606_HT, 100, 50), T(E606_CH, 80, 40), T(E606_CY, 88, 36)}, LIFT(M_606, 2)},
    /* 1983: the 909's drums over the 808's metal, pushed the way that machine was used */
    {"909", 3, 70, 80, 0, {T(E909_RS, 52, 64), T(E909_CP, 54, 64), T(E909_SD, 50, 70), T(E909_BD, 52, 90), T(E909_SD, 76, 50), T(E909_BD, 70, 50), T(E909_BD, 60, 80), E(E909_BD), E(E909_RS), E(E909_SD), E(E909_CP), T(E909_SD, 72, 56),
        E(E909_LT), E(E808_CH), T(E909_LT, 72, 64), T(E808_CH, 64, 30), E(E909_MT), E(E808_OH), T(E909_MT, 72, 64), E(E909_HT), E(E808_CY), T(E909_HT, 72, 64), E(EGM_RIDE), E(EGM_CHINA), E(EGM_BELL), E(EGM_TAMB), E(EGM_SPLASH)}, MORE(M_909)},
    /* 1983: the DR-110's six sounds; it had no toms, so its bass drum is tuned up the tom keys */
    {"110", 3, 30, 50, 0, {T(E110_BD, 100, 30), T(E110_CP, 50, 64), T(E110_SD, 50, 70), T(E110_CY, 80, 40), T(E110_SD, 52, 70), T(E110_BD, 54, 90), T(E110_BD, 70, 44), E(E110_BD), T(E110_SD, 90, 24), E(E110_SD), E(E110_CP), T(E110_SD, 72, 56),
        T(E110_BD, 80, 70), E(E110_CH), T(E110_BD, 86, 66), T(E110_CH, 64, 30), T(E110_BD, 92, 62), E(E110_OH), T(E110_BD, 98, 58), T(E110_BD, 104, 54), E(E110_CY), T(E110_BD, 110, 50), T(E110_CY, 74, 50), T(E110_CY, 52, 90), T(E110_CH, 90, 50), T(E110_CH, 80, 40), T(E110_CY, 88, 36)}, LIFT(M_110, 2)},
    /* the 808 with its kick as long and low as it goes, the rest short around it */
    {"BASS 808", 3, 56, 60, 0, {{0, 0, 0}}, BASED(M_BASS808, "808", 0)},
    /* ---- PADS ---- */
    /* 1981: six-sided pads; one falling tom tuned across the keys */
    {"88", 3, 20, 40, 0, ELEVEN(E(E88_BD), E(E88_SD), T(E88_SD, 96, 24), T(E88_SD, 56, 90), E(E88_HH), E(E88_CY), T(E88_BD, 84, 70), T(E88_BD, 96, 64), T(E88_BD, 108, 58), T(E88_CY, 56, 127), T(E88_CY, 80, 110)), LIFT(M_88, 3)},
    {"MR10", 3, 20, 44, 0, ELEVEN(E(EMR_BD), E(EMR_SD), T(EMR_SD, 96, 24), T(EMR_SD, 56, 90), T(EMR_CY, 84, 14), T(EMR_CY, 76, 50), E(EMR_LT), T(EMR_HT, 48, 70), E(EMR_HT), E(EMR_CY), T(EMR_CY, 80, 100)), MORE(M_MR)},
    {"KPR", 3, 24, 44, 0, ELEVEN(E(EKP_BD), E(EKP_SD), T(EKP_SD, 96, 24), E(EKP_CP), E(EKP_CH), E(EKP_OH), E(EKP_LT), T(EKP_HT, 48, 70), E(EKP_HT), E(EKP_CY), T(EKP_CY, 84, 90)), MORE(M_KPR)},
    {"HEX", 4, 60, 70, 0, {T(EHX_TOM, 34, 80), T(EHX_TOM, 100, 40), E(EBB_ZAP), T(EBB_ZAP, 84, 50), T(EHX_SD, 52, 70), T(EHX_BD, 54, 90), T(EHX_BD, 72, 50), E(EHX_BD), T(EHX_TOM, 110, 20), E(EHX_SD), E(E909_CP), T(EHX_SD, 74, 50),
        T(EHX_TOM, 40, 70), E(EHX_CH), T(EHX_TOM, 48, 68), T(EHX_CH, 64, 36), T(EHX_TOM, 56, 66), E(EHX_OH), E(EHX_TOM), T(EHX_TOM, 72, 62), E(E808_CY), T(EHX_TOM, 82, 58), E(EGM_RIDE), E(EGM_CHINA), E(E808_CB), E(EGM_TAMB), E(EGM_SPLASH)}, MORE(M_HEX)},
    /* the six-sided pads in a very large room */
    {"ARENA", 4, 70, 84, 0, {{0, 0, 0}}, BASED(M_ARENA, "HEX", 0)},
    /* nothing but a drum synthesiser: its tom on every drum key, its noise for snares and hats, its bell above */
    {"SYN", 4, 40, 50, 6, {T(ESY_BELL, 40, 80), T(ESY_BELL, 52, 76), T(ESY_BELL, 76, 70), T(ESY_BELL, 90, 60), T(ESY_NOISE, 50, 80), T(ESY_TOM, 20, 90), T(ESY_TOM, 34, 60), T(ESY_TOM, 28, 56), T(ESY_NOISE, 100, 20), E(ESY_NOISE), T(ESY_NOISE, 80, 44), T(ESY_NOISE, 72, 56),
        T(ESY_TOM, 44, 80), T(ESY_NOISE, 120, 16), T(ESY_TOM, 54, 76), T(ESY_NOISE, 124, 10), T(ESY_TOM, 64, 72), T(ESY_NOISE, 116, 60), T(ESY_TOM, 74, 68), T(ESY_TOM, 84, 64), T(ESY_NOISE, 110, 100), T(ESY_TOM, 96, 60), T(ESY_BELL, 64, 90), T(ESY_BELL, 30, 110), E(ESY_BELL), T(ESY_BELL, 100, 40), T(ESY_BELL, 110, 50)}, MORE(M_SYN)},
    /* 1979: one swept oscillator on every drum key, falling for drums and rising for effects, and filtered noise for the rest */
    {"SPACE", 4, 30, 40, 4, {T(ESP_RISE, 40, 80), E(ESP_RISE), T(ESP_RISE, 90, 50), T(ESP_FALL, 110, 30), T(ESP_FALL, 120, 20), T(ESP_FALL, 30, 110), T(ESP_FALL, 50, 50), T(ESP_FALL, 40, 60), T(ESP_RISE, 100, 20),
        E(ESP_CRASH), T(ESP_CRASH, 84, 40), T(ESP_CRASH, 52, 80), T(ESP_FALL, 56, 70), T(ESP_CRASH, 120, 14), T(ESP_FALL, 64, 66), T(ESP_CRASH, 124, 8), T(ESP_FALL, 72, 62), T(ESP_CRASH, 110, 70),
        T(ESP_FALL, 80, 58), T(ESP_FALL, 88, 54), T(ESP_CRASH, 64, 120), T(ESP_FALL, 96, 50), T(ESP_CRASH, 90, 90), T(ESP_CRASH, 40, 120), T(ESP_RISE, 76, 70), T(ESP_RISE, 110, 30), T(ESP_CRASH, 100, 50)}, MORE(M_SPACE)},
    /* about 1980: nothing but claps (low to high on the left) and noise crashes (on the right) */
    {"TRAP", 4, 30, 50, 0, {T(ECT_CLAP, 20, 90), T(ECT_CLAP, 28, 80), T(ECT_CLAP, 36, 76), T(ECT_CLAP, 44, 72), T(ECT_CLAP, 50, 70), T(ECT_CLAP, 56, 66), T(ECT_CLAP, 60, 64), E(ECT_CLAP), T(ECT_CLAP, 68, 60),
        T(ECT_CLAP, 72, 56), T(ECT_CLAP, 76, 52), T(ECT_CLAP, 82, 48), T(ECT_CLAP, 90, 40), T(ECT_CLAP, 100, 30), T(ECT_CRASH, 30, 120), T(ECT_CRASH, 40, 110), T(ECT_CRASH, 50, 100), T(ECT_CRASH, 58, 90),
        E(ECT_CRASH), T(ECT_CRASH, 64, 30), T(ECT_CRASH, 72, 60), T(ECT_CRASH, 80, 50), T(ECT_CRASH, 88, 40), T(ECT_CRASH, 96, 30), T(ECT_CRASH, 104, 24), T(ECT_CRASH, 112, 18), T(ECT_CRASH, 120, 12)}, LIFT(M_CLAPTRAP, 2)},
    /* 1981: a click for a kick, one tuneable tom, white noise for the rest */
    {"MATTEL", 4, 30, 40, 0, {T(ESN_TT, 110, 30), T(ESN_TT, 120, 20), T(ESN_TT, 30, 100), T(ESN_BD, 90, 30), T(ESN_SD, 100, 20), T(ESN_HH, 100, 20), T(ESN_BD, 80, 50), E(ESN_BD), T(ESN_BD, 110, 20),
        E(ESN_SD), T(ESN_SD, 84, 30), T(ESN_SD, 72, 50), T(ESN_TT, 44, 76), E(ESN_HH), T(ESN_TT, 54, 72), T(ESN_HH, 64, 36), E(ESN_TT), T(ESN_HH, 64, 110),
        T(ESN_TT, 74, 64), T(ESN_TT, 84, 60), E(ESN_CY), T(ESN_TT, 94, 56), T(ESN_CY, 74, 50), T(ESN_CY, 52, 90), T(ESN_TT, 104, 40), T(ESN_HH, 90, 40), T(ESN_CY, 88, 36)}, LIFT(M_DRY, 2)},
    /* ---- CLUB ---- */
    /* 1982-84: the 808 as the electro records used it: the kick long and low, the snare tight, cowbells and zaps */
    {"SYNARE", 4, 30, 50, 6, ELEVEN(T(ES3_TOM, 30, 90), E(ES3_BLAST), T(ES3_BELL, 90, 30), T(ES3_BLAST, 80, 50), T(ES3_BLAST, 110, 20), T(ES3_BLAST, 100, 80), T(ES3_DIVE, 44, 70), E(ES3_DIVE), T(ES3_DIVE, 84, 56), T(ES3_BLAST, 50, 127), E(ES3_BELL)), MORE(M_S3)},
    {"ELECTRO", 5, 50, 70, 0, {E(EBB_ZAP), T(EBB_ZAP, 90, 40), T(E808_CB, 52, 64), T(E808_CB, 76, 50), E(EHX_SD), T(E808_BD, 48, 120), T(E808_BD, 60, 110), T(E808_BD, 64, 96), E(E808_RS), T(E808_SD, 70, 50), E(E808_CP), E(E909_SD),
        E(E808_LT), T(E808_CH, 64, 40), T(E808_LT, 72, 64), T(E808_CH, 70, 24), E(E808_MT), T(E808_OH, 64, 50), T(E808_MT, 72, 64), E(E808_HT), E(E808_CY), T(E808_HT, 72, 64), E(EGM_RIDE), T(E808_CY, 50, 100), E(E808_CB), E(EGM_TAMB), E(EGM_SPLASH)}, MORE(M_ELECTRO)},
    /* mid 1980s: the 909's kick and clap with the 808's hats, the open hat forward */
    {"HOUSE", 5, 60, 84, 0, {{0, 0, 0}}, BASED(M_HOUSE, "909", 0)},
    /* the 909 overdriven: a distorted kick, an echoing rim shot, toms in the echo */
    {"TECHNO", 5, 96, 100, 0, {{0, 0, 0}}, BASED(M_TECHNO, "909", 0)},
    /* the 606 beside its usual partner's world: driven, phased hats, toms in the echo */
    {"ACID", 5, 88, 90, 0, {{0, 0, 0}}, BASED(M_ACID, "606", 0)},
    /* a sub for a kick, a rim shot for a snare, and nearly everything else thrown into a long echo and a long spring */
    {"DUB", 5, 30, 50, 4, {{0, 0, 0}}, BASED(M_DUB, "BIG BEAT", 0)},
    /* ---- TUNED ---- */
    /* tuned: skins below, glass through the middle in a five-note scale, clangs above. Any pattern becomes a melody. */
    {"WORKS", 6, 0, 10, 8, {T(EBB_SKIN, 16, 80), T(EBB_SKIN, 27, 80), T(EBB_SKIN, 43, 76), T(EBB_SKIN, 53, 72), T(EBB_SKIN, 64, 70), T(EBB_SKIN, 80, 66), T(EBB_SKIN, 91, 64), T(EBB_SOFT, 64, 70), T(EBB_SKIN, 107, 60),
        T(EBB_GLASS, 0, 80), T(EBB_GLASS, 11, 80), T(EBB_GLASS, 27, 78), T(EBB_GLASS, 37, 76), T(EBB_GLASS, 48, 74), T(EBB_GLASS, 64, 72), T(EBB_GLASS, 75, 70), T(EBB_GLASS, 91, 68), T(EBB_GLASS, 101, 66), T(EBB_GLASS, 112, 64), T(EBB_GLASS, 127, 60),
        T(EFU_CLANG, 27, 90), T(EFU_CLANG, 37, 88), T(EFU_CLANG, 48, 86), T(EFU_CLANG, 64, 84), T(EFU_CLANG, 75, 82), T(EFU_CLANG, 91, 80), T(EFU_CLANG, 101, 78)}, LIFT(M_GLASS, 3)},
    /* tuned, in bronze: the drum synthesiser's bell over two octaves of a five-note scale (C D E G A), the clang
     * above it from G, five low skins as drones on the top keys. Struck metal, with no metal in it. */
    {"BRONZE", 6, 0, 14, 4, {T(ESY_BELL, 1, 90), T(ESY_BELL, 11, 88), T(ESY_BELL, 22, 86), T(ESY_BELL, 38, 84), T(ESY_BELL, 49, 82), T(ESY_BELL, 65, 80), T(ESY_BELL, 75, 78), T(ESY_BELL, 86, 76), T(ESY_BELL, 102, 74),
        T(ESY_BELL, 113, 72), T(ESY_BELL, 127, 70), T(EFU_CLANG, 0, 90), T(EFU_CLANG, 9, 88), T(EFU_CLANG, 25, 86), T(EFU_CLANG, 35, 84), T(EFU_CLANG, 46, 82), T(EFU_CLANG, 62, 80), T(EFU_CLANG, 73, 78),
        T(EFU_CLANG, 89, 76), T(EFU_CLANG, 99, 74), T(EFU_CLANG, 110, 72), T(EFU_CLANG, 126, 70), T(EBB_SKIN, 16, 90), T(EBB_SKIN, 53, 90), T(EBB_SKIN, 80, 90), T(EBB_SKIN, 101, 90), T(EBB_SKIN, 117, 90)}, LIFT(M_BRONZE, 3)},
    /* ---- FUTURE ---- */
    /* none of these was ever a drum */
    {"FUTURE", 7, 50, 60, 10, {E(EFU_CHIRP), E(EFU_CLANG), E(EFU_PULSE), E(EFU_TICK), E(EFU_HISS), E(EFU_SUB), T(EFU_SUB, 76, 50), E(EBB_FM), E(EFU_TICK), T(EHX_SD, 60, 50), T(EFU_PULSE, 52, 64), T(EBB_BRUSH, 90, 30),
        T(EBB_ZAP, 40, 80), E(EFU_TICK), T(EBB_ZAP, 52, 70), T(EFU_TICK, 84, 40), E(EBB_ZAP), E(EFU_HISS), T(EFU_CHIRP, 52, 64), T(EFU_CHIRP, 72, 64), T(EFU_CLANG, 76, 100), T(EFU_CHIRP, 92, 50), T(EFU_CLANG, 96, 60), T(EFU_CLANG, 30, 120), E(EBB_GLASS), T(EFU_PULSE, 90, 40), T(EFU_HISS, 90, 30)}, MORE(M_FUTURE)},
    /* everything through the phaser, hiss for hats, a brush for a snare */
    {"PHASE", 7, 30, 40, 6, {{0, 0, 0}}, BASED(M_PHASEKIT, "FUTURE", 0)},
    /* every sound cut short and echoed: the echoes are the rhythm */
    {"ECHO", 7, 20, 40, 0, {{0, 0, 0}}, BASED(M_ECHO, "MINIMAL", 3)},
    /* ---- STRANGE ---- */
    /* nothing stays put: every sound is moved by the LFO and by chance */
    {"DRIFT", 8, 40, 50, 30, {{0, 0, 0}}, BASED(M_DRIFT, "SOFT", 0)},
    /* twenty-seven kicks and nothing else: every bass drum here, low to high, short to long. Play it as a bass. */
    {"KICKS", 8, 50, 70, 0, {T(EFU_SUB, 50, 90), T(EFU_SUB, 64, 64), T(EFU_SUB, 80, 44), T(E808_BD, 44, 120), T(E808_BD, 54, 100), E(E808_BD), T(E808_BD, 76, 40), T(E808_BD, 90, 30), T(E909_BD, 50, 90),
        E(E909_BD), T(E909_BD, 78, 44), T(ERK_BD, 56, 80), E(ERK_BD), T(ECR_BD, 56, 80), E(ECR_BD), T(E606_BD, 52, 90), E(E606_BD), T(E110_BD, 54, 90),
        E(E110_BD), T(EHX_BD, 50, 90), E(EHX_BD), T(EBB_SOFT, 54, 90), E(EBB_SOFT), T(EBB_FM, 50, 90), E(EBB_FM), T(EBB_BD, 54, 90), E(EBB_BD)}, MORE(M_KICKS)},
    /* twenty-seven hats, cymbals and kinds of air, closed on the left, open on the right */
    {"HATS", 8, 20, 40, 6, {T(EFU_TICK, 64, 40), T(EFU_TICK, 90, 20), T(ECR_MA, 64, 40), T(ECR_MA, 64, 90), T(E808_CH, 64, 30), E(E808_CH), T(E808_CH, 84, 64), T(E606_CH, 64, 40), E(E606_CH),
        T(E110_CH, 64, 40), E(E110_CH), E(ERK_CH), E(ECR_CH), E(EHX_CH), E(EBB_CH), T(EBB_CH, 80, 50), E(E808_OH), E(E606_OH),
        E(E110_OH), E(ERK_OH), E(ECR_OH), E(EHX_OH), E(EBB_OH), E(EFU_HISS), E(E606_CY), E(E808_CY), E(EGM_RIDE)}, LIFT(M_HATS, 4)},
    /* small sounds, each a little different every time, falling into a long echo */
    {"RAIN", 8, 0, 10, 50, {E(EFU_TICK), T(EFU_TICK, 80, 30), T(EFU_TICK, 100, 20), E(ECR_CL), T(ECR_CL, 80, 40), T(ECR_CL, 100, 30), T(ERK_WB, 50, 64), E(ERK_WB), T(ERK_WB, 84, 50),
        T(EBB_GLASS, 90, 30), T(EBB_GLASS, 104, 24), T(EBB_GLASS, 118, 20), T(ECR_MA, 64, 30), T(ECR_MA, 90, 20), T(EFU_PULSE, 90, 30), T(EFU_PULSE, 110, 20), T(EFU_CHIRP, 100, 30), T(EFU_CHIRP, 120, 20),
        T(ESY_BELL, 100, 30), T(ESY_BELL, 120, 20), T(E808_RS, 90, 40), T(E909_RS, 100, 30), T(EFU_HISS, 100, 20), T(EFU_HISS, 120, 14), T(EBB_ZAP, 110, 20), T(EBB_ZAP, 124, 14), T(EFU_TICK, 120, 10)}, LIFT(M_RAIN, 5)},
    /* the Big Beat kit with a fault: lengths that jump, pitches that slip, some hits in the wrong place in the mix */
    {"BROKEN", 8, 80, 60, 60, {{0, 0, 0}}, BASED(M_BROKEN, "BIG BEAT", 0)},
    /* ---- LATIN ---- */
    /* a samba percussion section: surdos, tamborim, agogo, cuica, cabasa, guiro, timbales */
    {"BATERIA", 9, 10, 30, 0, {T(ELA_CUICA, 52, 70), E(ELA_CUICA), T(ELA_CUICA, 84, 50), T(ELA_AGOGO, 52, 64), T(ELA_AGOGO, 76, 64), T(ELA_SURDO, 76, 50), T(ELA_SURDO, 52, 90), E(ELA_SURDO), T(ELA_TAMBORIM, 80, 40),
        E(ELA_TAMBORIM), E(ELA_SLAP), T(ELA_TAMBORIM, 52, 70), T(ELA_TIMBALE, 40, 70), E(ELA_CABASA), T(ELA_TIMBALE, 52, 66), T(ELA_CABASA, 64, 30), E(ELA_TIMBALE), E(ELA_GUIRO),
        E(ECR_LC), E(ECR_LB), T(ELA_GUIRO, 52, 90), E(ECR_HB), E(ELA_AGOGO), T(ELA_AGOGO, 90, 50), E(ECR_CB), E(EGM_TAMB), T(ECR_MA, 64, 90)}, LIFT(M_BATERIA, 3)},
    /* timbales out front, with the CR's congas, bongos, claves, cowbell and maracas around them */
    {"TIMBALES", 9, 14, 34, 0, {E(ECR_CL), T(ECR_CL, 76, 50), E(ELA_GUIRO), T(ELA_GUIRO, 76, 40), E(ECR_MA), E(ELA_CABASA), T(ECR_BD, 58, 80), E(ECR_BD), T(ELA_TIMBALE, 100, 24),
        T(ELA_TIMBALE, 76, 56), E(ELA_SLAP), T(ELA_TIMBALE, 58, 64), T(ECR_LC, 52, 70), T(ELA_CABASA, 64, 40), E(ECR_LC), T(ECR_MA, 64, 36), E(ECR_LB), T(ELA_GUIRO, 64, 90),
        E(ECR_HB), T(ELA_TIMBALE, 44, 80), E(ECR_CY), T(ELA_TIMBALE, 88, 50), E(ECR_CB), T(ECR_CB, 80, 50), E(ELA_AGOGO), T(ELA_AGOGO, 80, 56), E(EGM_TAMB)}, LIFT(M_TIMBALES, 3)},
    /* hand percussion over an 808 kick, most of it thrown into a long echo and a long spring */
    {"LATIN", 9, 40, 60, 4, {E(ELA_CUICA), E(ELA_AGOGO), E(ELA_GUIRO), E(ECR_CL), E(ELA_SLAP), T(EFU_SUB, 64, 80), T(E808_BD, 52, 110), T(E808_BD, 60, 96), T(ECR_CL, 52, 64),
        T(ELA_TIMBALE, 76, 56), E(E808_CP), E(ELA_TAMBORIM), T(ECR_LC, 52, 70), E(ELA_CABASA), E(ECR_LC), T(ECR_MA, 64, 36), E(ECR_LB), T(ELA_GUIRO, 64, 90),
        E(ECR_HB), T(ELA_TIMBALE, 44, 80), E(E808_CY), T(ELA_TIMBALE, 88, 50), E(E808_CB), T(ECR_CB, 80, 50), T(ELA_AGOGO, 80, 56), E(EGM_TAMB), T(ELA_CUICA, 90, 40)}, MORE(M_LATINDUB)},
    /* ---- MACHINE ---- */
    /* a production line: a press for a kick, an anvil for a snare, sparks and steam for hats, pipes for toms */
    {"FACTORY", 10, 60, 80, 4, {T(EWR_SERVO, 50, 80), E(EWR_SERVO), T(EWR_SERVO, 84, 50), T(EWR_RATCHET, 52, 90), E(EWR_RATCHET), T(EWR_PISTON, 50, 90), T(EWR_PISTON, 56, 80), E(EWR_PISTON), E(EWR_SPARK),
        T(EWR_ANVIL, 70, 44), T(EWR_RATCHET, 80, 36), T(EWR_ANVIL, 84, 36), T(EWR_PIPE, 52, 50), T(EWR_SPARK, 80, 40), T(EWR_PIPE, 64, 46), T(EWR_SPARK, 100, 30), T(EWR_PIPE, 76, 42), T(EWR_STEAM, 64, 50),
        T(EWR_PIPE, 88, 38), T(EWR_ANVIL, 52, 60), T(EWR_SHEET, 70, 60), T(EWR_ANVIL, 100, 30), T(EWR_STEAM, 80, 90), T(EWR_SHEET, 50, 90), E(EWR_ANVIL), T(EWR_RATCHET, 100, 24), T(EWR_STEAM, 100, 30)}, MORE(M_FACTORY)},
    /* below decks: pistons, motors and steam, everything throbbing with the LFO and turning slowly in the phaser */
    {"ENGINE", 10, 50, 60, 8, {T(EWR_RUMBLE, 50, 90), E(EWR_RUMBLE), T(EWR_RUMBLE, 80, 60), T(EWR_SERVO, 40, 110), T(EWR_SERVO, 56, 100), T(EWR_PISTON, 44, 110), T(EWR_PISTON, 50, 100), T(EWR_PISTON, 56, 90), T(EWR_SPARK, 50, 64),
        T(EWR_PISTON, 80, 50), T(EWR_RATCHET, 44, 90), T(EWR_PISTON, 96, 40), T(EWR_SERVO, 64, 90), T(EWR_STEAM, 64, 24), T(EWR_SERVO, 72, 86), T(EWR_STEAM, 80, 16), T(EWR_SERVO, 80, 82), T(EWR_STEAM, 64, 90),
        T(EWR_SERVO, 88, 78), T(EWR_SERVO, 96, 74), T(EWR_SHEET, 44, 110), T(EWR_SERVO, 104, 70), T(EWR_STEAM, 44, 120), T(EWR_SHEET, 34, 120), T(EWR_PIPE, 40, 100), T(EWR_RATCHET, 60, 70), T(EWR_STEAM, 110, 40)}, MORE(M_ENGINEROOM)},
    /* a short circuit: cracks, motors running up and ticks, echoing fast */
    {"SPARKS", 10, 30, 50, 20, {T(EWR_SPARK, 40, 64), T(EWR_SPARK, 52, 64), E(EWR_SPARK), T(EWR_SPARK, 76, 64), T(EWR_SPARK, 90, 50), T(EFU_SUB, 64, 50), T(EFU_SUB, 80, 40), T(EWR_SERVO, 40, 30), E(EFU_TICK),
        T(EWR_SPARK, 64, 110), T(EWR_RATCHET, 100, 20), T(EWR_SPARK, 110, 90), T(EWR_SERVO, 70, 40), T(EFU_TICK, 90, 20), T(EWR_SERVO, 84, 36), T(EWR_SPARK, 120, 20), T(EWR_SERVO, 98, 32), T(EWR_STEAM, 110, 36),
        T(EWR_SERVO, 112, 28), T(EFU_PULSE, 90, 30), T(EWR_SMASH, 110, 30), T(EFU_PULSE, 110, 24), T(EFU_CHIRP, 110, 30), T(EFU_HISS, 110, 40), T(EBB_ZAP, 110, 24), T(EWR_RATCHET, 120, 14), T(EWR_SPARK, 127, 30)}, LIFT(M_SPARKS, 3)},
    /* ---- WRECK ---- */
    /* explosions on every drum key, low to high, in the largest spring there is; glass and sheet steel above */
    {"BLAST", 11, 70, 70, 10, {T(EWR_RUMBLE, 44, 110), E(EWR_RUMBLE), T(EWR_RUMBLE, 84, 70), T(EWR_BLAST, 30, 127), T(EWR_BLAST, 40, 110), T(EWR_BLAST, 48, 100), T(EWR_BLAST, 56, 90), E(EWR_BLAST), T(EWR_SPARK, 50, 64),
        T(EWR_BLAST, 90, 40), T(EWR_SMASH, 64, 50), T(EWR_BLAST, 104, 30), T(EWR_BLAST, 70, 60), T(EWR_SMASH, 110, 20), T(EWR_BLAST, 76, 56), T(EWR_SPARK, 90, 40), T(EWR_BLAST, 82, 52), E(EWR_SMASH),
        T(EWR_BLAST, 88, 48), T(EWR_BLAST, 96, 44), T(EWR_SHEET, 50, 110), T(EWR_BLAST, 112, 36), T(EWR_SMASH, 44, 110), T(EWR_SHEET, 34, 127), T(EWR_PIPE, 40, 110), T(EWR_SMASH, 90, 40), T(EWR_SMASH, 120, 30)}, MORE(M_BLAST)},
    /* struck metal: pipes on the low keys, an anvil tuned across the drum keys, sheet steel for cymbals */
    {"KLANG", 11, 20, 40, 4, {T(EWR_PIPE, 30, 110), T(EWR_PIPE, 42, 100), T(EWR_PIPE, 54, 90), E(EWR_PIPE), T(EWR_PIPE, 76, 80), T(EWR_PIPE, 90, 70), T(EWR_ANVIL, 20, 90), T(EWR_ANVIL, 34, 80), T(EWR_ANVIL, 110, 20),
        E(EWR_ANVIL), T(EWR_ANVIL, 80, 44), T(EWR_ANVIL, 92, 40), T(EWR_ANVIL, 44, 76), T(EWR_SPARK, 70, 50), T(EWR_ANVIL, 52, 72), T(EWR_SPARK, 96, 30), T(EWR_ANVIL, 58, 68), T(EWR_SHEET, 90, 40),
        T(EWR_ANVIL, 70, 60), T(EWR_ANVIL, 76, 56), T(EWR_SHEET, 64, 80), T(EWR_ANVIL, 104, 30), T(EWR_SHEET, 44, 110), T(EWR_SHEET, 30, 127), E(EFU_CLANG), T(ELA_AGOGO, 50, 90), T(EWR_SHEET, 110, 30)}, MORE(M_KLANG)},
    /* metal, glass and ratchets, distorted and never the same twice */
    {"SCRAP", 11, 72, 80, 30, {T(EWR_RATCHET, 40, 110), E(EWR_RATCHET), T(EWR_SERVO, 40, 100), T(EWR_PIPE, 44, 100), T(EWR_SMASH, 44, 90), T(EWR_PISTON, 44, 110), T(EWR_PISTON, 56, 90), T(EWR_PIPE, 24, 60), E(EWR_SPARK),
        T(EWR_ANVIL, 44, 60), T(EWR_SMASH, 80, 40), T(EWR_SHEET, 100, 24), T(EWR_PIPE, 50, 56), T(EWR_RATCHET, 110, 14), T(EWR_ANVIL, 36, 64), T(EWR_SPARK, 100, 30), T(EWR_PIPE, 70, 50), T(EWR_SHEET, 76, 60),
        T(EWR_ANVIL, 60, 56), T(EWR_PIPE, 90, 44), E(EWR_SMASH), T(EWR_ANVIL, 96, 36), T(EWR_SHEET, 50, 110), T(EWR_SHEET, 34, 127), T(EWR_ANVIL, 120, 24), T(EWR_RATCHET, 84, 40), T(EWR_SMASH, 120, 24)}, MORE(M_SCRAP)},
    /* a blast for a kick, breaking glass for a snare, falling steel for a crash, the output stage at its top */
    {"WRECK", 11, 100, 100, 14, {E(EWR_RUMBLE), T(EWR_RUMBLE, 84, 70), T(EWR_SERVO, 30, 120), T(EWR_RATCHET, 44, 100), T(EWR_PIPE, 30, 120), T(EWR_BLAST, 40, 120), T(EWR_BLAST, 54, 100), T(EWR_BLAST, 66, 70), T(EWR_SPARK, 50, 64),
        T(EWR_SMASH, 56, 60), T(EWR_SMASH, 90, 36), T(EWR_ANVIL, 40, 70), T(EWR_PISTON, 50, 100), T(EWR_SPARK, 90, 40), T(EWR_PISTON, 60, 90), T(EWR_RATCHET, 110, 14), T(EWR_PISTON, 70, 80), T(EWR_STEAM, 70, 80),
        T(EWR_PISTON, 80, 70), T(EWR_PISTON, 90, 60), T(EWR_SHEET, 44, 120), T(EWR_PISTON, 100, 50), T(EWR_SHEET, 70, 90), T(EWR_SHEET, 30, 127), E(EWR_PIPE), T(EWR_SMASH, 120, 24), T(EWR_SMASH, 44, 110)}, MORE(M_DEMO)},
    /* HYBRID: machines that never met */
    {"808+909", 12, 40, 60, 0, ELEVEN(E(E909_BD), E(E808_SD), E(E808_RS), E(E909_CP), E(E808_CH), E(E808_OH), E(E909_LT), E(E909_MT), E(E909_HT), E(E808_CY), E(E808_CB)), MORE(M_X89)},
    {"BOX 909", 12, 30, 50, 4, ELEVEN(E(E909_BD), E(ECR_SD), E(ECR_CL), E(E808_CP), E(ECR_CH), E(ECR_OH), E(ECR_LC), E(ECR_LB), E(ECR_HB), E(ECR_CY), E(ECR_CB)), MORE(M_BOX9)},
    {"TOY", 12, 20, 36, 10, ELEVEN(E(E55_BD), E(ESN_SD), E(E55_RS), E(ECT_CLAP), E(EMP_HH), T(E55_HH, 64, 90), T(ESN_TT, 44, 70), E(ESN_TT), T(ESN_TT, 84, 56), E(ESN_CY), E(EMP_QU)), LIFT(M_TOY, 3)},
    {"ORGAN", 12, 10, 24, 6, ELEVEN(E(ESM_BD), E(EAC_SD), E(ESM_CL), E(ESM_WB), E(ESM_MA), E(ESM_BR), E(ERK_LB), E(ERK_HB), E(ESM_TB1), E(EAC_CY), E(EAC_CB)), LIFT(M_ORGAN, 3)},
    {"PAWN", 12, 56, 64, 8, ELEVEN(E(E606_BD), E(E110_SD), E(EKR_RS), E(E110_CP), E(E606_CH), E(E606_OH), E(E77_LC), E(E77_LB), E(E77_HB), E(EKR_CY), E(E77_CB)), MORE(M_PAWN)},
    /* ECHOES: kits an effect makes */
    {"TAPE", 13, 16, 30, 6, ELEVEN(E(EBB_SOFT), E(EBB_BRUSH), E(ECR_CL), E(EBB_CP), E(ECR_CH), E(ECR_OH), T(EBB_SKIN, 44, 70), E(EBB_SKIN), T(EBB_SKIN, 84, 56), E(ERK_CY), E(EBB_GLASS)), MORE(M_TAPE)},
    {"SPRINGS", 13, 14, 30, 0, ELEVEN(E(ECR_BD), E(ECR_SD), E(ECR_CL), E(E808_CP), E(ECR_CH), E(ECR_OH), E(ECR_LC), E(ECR_LB), E(ECR_HB), E(ECR_CY), E(ERK_WB)), MORE(M_SPRINGS)},
    {"PHASED", 13, 30, 50, 0, ELEVEN(E(E808_BD), E(E808_SD), E(E808_RS), E(E808_CP), E(E808_CH), E(E808_OH), E(E808_LT), E(E808_MT), E(E808_HT), E(E808_CY), E(EGM_RIDE)), MORE(M_PHASED)},
    {"CAVE", 13, 20, 40, 10, ELEVEN(T(ELA_SURDO, 50, 90), T(EBB_SKIN, 56, 80), T(ERK_WB, 50, 70), E(ELA_SLAP), E(ELA_CABASA), T(EFU_HISS, 50, 90), T(EBB_SKIN, 30, 100), T(EBB_SKIN, 44, 90), T(EBB_SKIN, 60, 80), T(EWR_SHEET, 50, 110), T(EBB_GLASS, 50, 100)), MORE(M_CAVE)},
    {"BACK", 13, 30, 56, 4, ELEVEN(E(EAC_BD), E(E55_SD), E(E55_RS), E(ECT_CLAP), E(E55_HH), T(E55_HH, 64, 96), T(ESM_T1, 54, 64), E(ESM_T1), E(ESM_T2), E(EAC_CY), E(EAC_CB)), MORE(M_SLAP)},
    /* DUST: machines worn out */
    {"CASSETTE", 14, 30, 50, 14, ELEVEN(E(EBB_BD), E(EBB_SD), E(E808_RS), E(EBB_CP), E(EBB_CH), E(EBB_OH), E(E808_LT), E(E808_MT), E(E808_HT), E(E808_CY), E(EGM_RIDE)), MORE(M_CASSETTE)},
    {"BLOWN", 14, 90, 100, 0, ELEVEN(E(E808_BD), E(E808_SD), E(E808_RS), E(E808_CP), E(E808_CH), E(E808_OH), E(E808_LT), E(E808_MT), E(E808_HT), E(E808_CY), E(E808_CB)), MORE(M_BLOWN)},
    {"RADIO", 14, 0, 20, 8, ELEVEN(E(ERK_BD), E(ERK_SD), E(ERK_WB), E(ESM_BR), E(ERK_CH), E(ERK_OH), E(ERK_LB), T(ERK_LB, 80, 60), E(ERK_HB), E(ERK_CY), E(ESM_MA)), LIFT(M_RADIO, 3)},
    {"FUZZ BOX", 14, 80, 70, 6, ELEVEN(E(EMP_BD), E(EMP_SD), E(EMP_RS), E(EMP_QU), E(EMP_HH), T(EMP_HH, 64, 96), T(EMP_BD, 80, 50), T(EMP_BD, 96, 44), T(EMP_BD, 112, 40), E(EMP_CY), E(EMP_GU)), MORE(M_FUZZ)},
    {"OLD 909", 14, 50, 60, 22, ELEVEN(E(E909_BD), E(E909_SD), E(E909_RS), E(E909_CP), E(E808_CH), E(E808_OH), E(E909_LT), E(E909_MT), E(E909_HT), E(E808_CY), E(EGM_RIDE)), MORE(M_WORN)},
    /* ALIEN: no drums at all */
    {"INSECTS", 15, 0, 20, 44, ELEVEN(T(EFU_TICK, 30, 60), T(EFU_CHIRP, 90, 40), T(EFU_TICK, 100, 20), T(EWR_RATCHET, 100, 40), T(ELA_CABASA, 90, 30), T(ELA_GUIRO, 96, 70), T(EFU_CHIRP, 60, 50), T(EFU_CHIRP, 76, 44), T(EFU_CHIRP, 104, 36), T(EWR_SPARK, 96, 60), T(ELA_CUICA, 100, 50)), LIFT(M_INSECTS, 8)},
    {"DEEP", 15, 10, 30, 16, ELEVEN(T(EFU_SUB, 50, 100), T(ESP_FALL, 44, 90), T(EBB_GLASS, 40, 90), T(ESP_RISE, 50, 80), T(EFU_HISS, 30, 50), T(EFU_HISS, 40, 110), T(EBB_SKIN, 24, 110), T(EBB_SKIN, 36, 100), T(ESY_BELL, 40, 110), T(EWR_SHEET, 30, 120), T(ERH_LOW, 50, 110)), MORE(M_UNDERSEA)},
    {"CLOCK", 15, 0, 30, 4, ELEVEN(T(ERK_WB, 30, 50), T(EFU_TICK, 64, 30), T(ESM_CL, 80, 40), T(EWR_RATCHET, 64, 30), T(EFU_TICK, 96, 16), T(EWR_SERVO, 90, 40), T(ESM_TB1, 50, 50), T(ESM_TB2, 64, 50), T(ESM_TB2, 84, 44), T(EWR_ANVIL, 100, 60), T(EAC_CB, 90, 40)), LIFT(M_CLOCK, 10)},
    {"THUNDER", 15, 70, 90, 26, ELEVEN(T(EWR_RUMBLE, 50, 110), T(EWR_BLAST, 60, 90), T(EWR_SPARK, 50, 60), T(EWR_SMASH, 50, 90), T(EWR_STEAM, 80, 40), T(EWR_STEAM, 56, 110), T(ELA_SURDO, 30, 110), T(ELA_SURDO, 44, 100), T(EWR_BLAST, 90, 60), T(EWR_SHEET, 40, 127), T(EWR_RUMBLE, 90, 90)), MORE(M_THUNDER)},
    {"ZAP GUN", 15, 40, 50, 12, ELEVEN(E(EBB_FM), T(EBB_ZAP, 64, 50), T(EFU_PULSE, 80, 40), T(ESP_RISE, 80, 40), T(EFU_TICK, 80, 20), T(EBB_ZAP, 100, 80), T(ESP_FALL, 50, 70), T(ESP_FALL, 70, 60), T(ESP_FALL, 96, 50), T(EFU_CLANG, 64, 90), T(ESY_TOM, 100, 60)), MORE(M_ZAPGUN)},
    /* POCKET: the cheapest sounds there are, taken seriously */
    {"VL POP", 16, 10, 30, 0, ELEVEN(E(EVL_PO), E(EVL_SHA), E(EVL_PI), T(EVL_SHA, 84, 36), T(EVL_PI, 104, 30), T(EVL_SHA, 64, 110), T(EVL_PO, 80, 80), T(EVL_PO, 92, 80), T(EVL_PO, 106, 80), T(EVL_SHA, 44, 127), T(EVL_PI, 76, 110)), LIFT(M_VLPOP, 8)},
    {"DA DA", 16, 20, 40, 0, ELEVEN(E(E55_BD), E(EVL_SHA), E(EVL_PI), E(ECT_CLAP), E(E55_HH), T(EVL_SHA, 70, 100), T(EVL_PO, 70, 90), T(EVL_PO, 84, 90), T(EVL_PO, 100, 90), E(E88_CY), E(EVL_PO)), LIFT(M_DADA, 4)},
    {"BATTERY", 16, 30, 30, 30, ELEVEN(E(EMR_BD), E(EMR_SD), E(EVL_PI), T(EVL_SHA, 60, 80), T(EMR_CY, 84, 14), T(EMR_CY, 70, 60), E(EMR_LT), T(EMR_HT, 48, 70), E(EMR_HT), E(EMR_CY), E(EVL_PO)), LIFT(M_BATTERY, 3)},
    {"ARCADE", 16, 30, 40, 6, ELEVEN(T(EVL_PO, 40, 90), T(EBB_ZAP, 80, 40), T(EVL_PI, 110, 20), T(EFU_PULSE, 90, 40), T(EVL_PI, 120, 14), T(EVL_SHA, 96, 70), T(ESP_FALL, 60, 50), T(ESP_FALL, 80, 44), T(ESP_RISE, 80, 40), T(EFU_CHIRP, 80, 60), T(EBB_ZAP, 110, 60)), LIFT(M_ARCADE, 4)},
    /* DISCO: the Synare's dive and what stood beside it */
    {"DIVE BAR", 17, 30, 50, 0, ELEVEN(E(ECR_BD), E(ECR_SD), E(ECR_CL), E(E808_CP), E(ECR_CH), E(ECR_OH), T(ES3_DIVE, 44, 70), E(ES3_DIVE), T(ES3_DIVE, 84, 56), E(ECR_CY), E(ECR_CB)), MORE(M_DIVEBAR)},
    {"LASER", 17, 40, 50, 4, ELEVEN(E(EHX_BD), E(ES3_BLAST), T(ES3_BELL, 96, 30), T(ESP_RISE, 70, 50), E(EHX_CH), E(EHX_OH), T(ES3_DIVE, 60, 60), T(ES3_DIVE, 90, 50), T(ES3_DIVE, 116, 40), T(EFU_CLANG, 70, 90), T(EBB_ZAP, 90, 70)), MORE(M_LASER)},
    {"RINK", 17, 30, 50, 0, ELEVEN(E(EKP_BD), E(EKP_SD), T(EKP_SD, 96, 24), E(EKP_CP), E(EKP_CH), E(EKP_OH), E(ES3_TOM), T(ES3_TOM, 80, 60), T(ES3_TOM, 100, 56), E(EKP_CY), E(ES3_BELL)), MORE(M_ROLLER)},
    {"MIRROR", 17, 30, 56, 0, ELEVEN(E(E808_BD), E(E808_SD), E(E808_RS), E(E808_CP), E(E808_CH), E(E808_OH), T(ES3_DIVE, 40, 80), T(ES3_DIVE, 64, 70), T(ES3_DIVE, 90, 60), E(E808_CY), E(ES3_BELL)), MORE(M_MIRROR)},
    /* GHOST: kits you can hardly hear hitting */
    {"SEANCE", 18, 0, 10, 20, ELEVEN(T(ERH_LOW, 40, 110), T(EBB_BRUSH, 50, 100), T(ESM_TB1, 50, 80), T(EBB_BRUSH, 80, 60), T(ESM_MA, 70, 50), T(EFU_HISS, 40, 120), T(EBB_SKIN, 30, 110), T(EBB_SKIN, 44, 100), T(ERH_HIGH, 50, 110), T(ERK_CY, 40, 127), T(EBB_GLASS, 40, 120)), LIFT(M_SEANCE, 6)},
    {"FOG", 18, 0, 20, 12, ELEVEN(E(EBB_SOFT), T(ESN_SD, 50, 90), T(ECR_CL, 44, 70), T(ECT_CLAP, 50, 90), T(ECR_MA, 50, 60), T(EFU_HISS, 50, 110), T(ECR_LC, 50, 90), T(ECR_LB, 50, 90), T(ECR_HB, 50, 90), T(E808_CY, 40, 127), T(EGM_RIDE, 44, 120)), LIFT(M_FOG, 6)},
    {"ATTIC", 18, 6, 20, 36, ELEVEN(T(ESM_BD, 56, 80), T(ESM_BR, 64, 70), T(ESM_WB, 60, 60), T(EMP_QU, 60, 70), T(EMP_TA, 70, 40), T(EMP_GU, 60, 80), T(ESM_T1, 50, 80), T(ESM_T2, 56, 80), T(ESM_TB2, 60, 70), T(EAC_CY, 50, 110), T(ES3_BELL, 40, 100)), LIFT(M_ATTIC, 4)},
    {"MUSIC", 18, 0, 20, 4, ELEVEN(T(ESY_BELL, 30, 80), T(ES3_BELL, 70, 50), T(EFU_TICK, 80, 30), T(EBB_GLASS, 80, 50), T(EFU_TICK, 104, 16), T(EBB_GLASS, 100, 90), T(ESY_BELL, 50, 70), T(ESY_BELL, 64, 70), T(ESY_BELL, 80, 70), T(EBB_GLASS, 60, 120), T(ESY_BELL, 100, 90)), LIFT(M_MUSICBOX, 5)},
    /* METAL: struck metal, tuned, no skins */
    {"GAMELAN", 19, 10, 30, 6, ELEVEN(T(EWR_PIPE, 30, 110), T(ELA_AGOGO, 50, 80), T(EWR_ANVIL, 90, 40), T(E808_CB, 50, 70), T(ELA_AGOGO, 90, 40), T(EGM_BELL, 60, 100), T(ES3_BELL, 40, 90), T(ES3_BELL, 54, 90), T(ES3_BELL, 70, 90), T(EWR_SHEET, 50, 120), T(EGM_BELL, 80, 110)), LIFT(M_GAMELAN, 3)},
    {"FOUNDRY", 19, 70, 80, 14, ELEVEN(T(EWR_PISTON, 40, 100), T(EWR_ANVIL, 50, 80), T(EWR_SPARK, 64, 50), T(EWR_SMASH, 70, 60), T(EWR_RATCHET, 80, 40), T(EWR_STEAM, 64, 100), T(EWR_PIPE, 30, 100), T(EWR_PIPE, 46, 90), T(EWR_ANVIL, 80, 70), T(EWR_SHEET, 44, 127), T(EFU_CLANG, 50, 110)), MORE(M_FOUNDRY)},
    {"CHIMES", 19, 0, 20, 4, ELEVEN(T(ESY_BELL, 20, 110), T(EGM_BELL, 50, 100), T(EKR_CB, 90, 40), T(EAC_CB, 70, 60), T(EFU_TICK, 110, 14), T(EGM_BELL, 100, 110), T(EWR_PIPE, 60, 100), T(EWR_PIPE, 76, 100), T(EWR_PIPE, 92, 100), T(EFU_CLANG, 90, 120), T(EBB_GLASS, 90, 110)), LIFT(M_CHIMES, 4)},
    {"BRAKE", 19, 50, 70, 10, ELEVEN(T(EWR_PIPE, 20, 70), T(EWR_ANVIL, 40, 60), T(E77_CB, 80, 40), T(EWR_SMASH, 90, 40), T(EKR_CB, 100, 24), T(EWR_SHEET, 90, 60), T(EWR_ANVIL, 24, 80), T(EWR_ANVIL, 60, 70), T(EWR_ANVIL, 96, 60), T(EWR_SHEET, 60, 110), T(E808_CB, 64, 70)), MORE(M_BRAKE)},
    /* ---- six more of ours (Build 39): machines put together that never met, and two with no machine in them ---- */
    /* the toy shelf: the calculator, the guitar-shaped box and the organ-top preset box, played as one kit */
    {"TIN TOY", 19, 10, 40, 6, ELEVEN(E(ESN_BD), E(EVL_SHA), E(EVL_PI), T(ESN_SD, 90, 30), T(EMP_HH, 90, 30), T(ESN_HH, 70, 80), E(ESN_TT), T(ESN_TT, 80, 60), T(EVL_PO, 100, 50), E(ESN_CY), T(EMP_CY, 80, 80)), MORE(M_TINTOY)},
    /* a preset box that was never built: the best voice of each of the first five, in the hall they were sold for */
    {"HALL", 19, 16, 44, 4, ELEVEN(E(EAC_BD), E(E77_SD), E(E77_RS), T(EAC_CL, 64, 40), E(E66_HH), E(E66_OH), E(ERK_LB), T(ERK_HB, 50, 64), E(ERK_HB), E(EMP_CY), E(E77_CY)), MORE(M_HALL)},
    /* the drum synthesisers of 1977 to 1979 as the toms and crashes of a disco kit, over an 808's kick */
    {"SYN CITY", 19, 30, 56, 4, ELEVEN(E(E808_BD), E(EHX_SD), T(ES3_BELL, 90, 30), E(ECT_CLAP), E(ECR_CH), E(ECR_OH), T(ESY_TOM, 40, 80), E(ES3_DIVE), E(ESP_FALL), E(ESP_CRASH), E(ESY_BELL)), MORE(M_SYNCITY)},
    /* 1981 to 1983, the cheap end: Korg's kick and clap, the 606's snare and hats, everything in a cold plate */
    {"COLD", 19, 24, 50, 0, ELEVEN(E(EKP_BD), E(E606_SD), T(EKP_SD, 100, 20), E(EKP_CP), E(E606_CH), E(E606_OH), E(EKP_LT), T(EKP_HT, 50, 70), E(EKP_HT), E(E606_CY), T(E88_CY, 80, 90)), MORE(M_COLD)},
    /* no machine: a felt kick, a brush, a tick for a hat, far-off echoes */
    {"BUS", 19, 6, 20, 14, ELEVEN(E(EBB_SOFT), T(EBB_BRUSH, 60, 70), T(EFU_TICK, 70, 30), T(EBB_BRUSH, 90, 40), T(EFU_TICK, 100, 16), T(EFU_HISS, 80, 70), T(EBB_SKIN, 40, 80), T(EBB_SKIN, 56, 70), T(EBB_SKIN, 72, 60), T(EBB_GLASS, 60, 110), T(EGM_RIDE, 50, 100)), LIFT(M_NIGHTBUS, 4)},
    /* no machine: pulses, a sub and chirps, all of it turning through the phaser */
    {"HALF LIFE", 19, 20, 60, 20, ELEVEN(E(EFU_SUB), T(EFU_PULSE, 64, 50), T(EFU_TICK, 64, 24), T(EFU_CHIRP, 80, 40), T(EFU_TICK, 96, 14), T(EFU_HISS, 100, 60), T(EFU_PULSE, 30, 70), T(EFU_PULSE, 44, 64), T(EFU_CHIRP, 50, 60), T(EFU_CLANG, 70, 100), T(EFU_CHIRP, 110, 80)), MORE(M_HALFLIFE)},
    /* ---- NORTH (Build 40): six kits to one recipe. Every drum is an oscillator whose pitch is moved while it sounds, a
     * band of noise and a drive; nothing imitates a drum. Kick and snare are not from one registered machine's list, so
     * they stand with ours. ---- */
    /* the recipe plain: eleven voices as written, hard punch, nearly dry */
    {"FIELD", 19, 20, 90, 4, ELEVEN(E(ENO_THUD), E(ENO_SNAP), E(ENO_BLIP), E(ENO_FLAM), E(ENO_TSK), E(ENO_TSSH), T(ENO_BOING, 40, 70), E(ENO_BOING), T(ENO_BOING, 88, 56), E(ENO_SPRAY), E(ENO_PING)), MORE(M_FIELD)},
    /* everything an octave up and a third as long: a kit the size of a paperclip, with one slap of echo */
    {"CLIP", 19, 6, 60, 8, ELEVEN(T(ENO_THUD, 96, 30), T(ENO_SNAP, 100, 24), T(ENO_BLIP, 100, 30), T(ENO_FLAM, 100, 20), T(ENO_TSK, 100, 20), T(ENO_TSK, 80, 90), T(ENO_BLIP, 40, 40), T(ENO_BLIP, 56, 40), T(ENO_BLIP, 72, 40), T(ENO_PING, 110, 30), T(ENO_PING, 96, 40)), MORE(M_PAPERCLIP)},
    /* nothing holds its pitch: wobbling notes for toms, a rising rim, the kick dropping from far above, all leaning */
    {"RUBBER", 19, 14, 70, 20, ELEVEN(T(ENO_THUD, 56, 90), T(ENO_BOING, 100, 30), E(ENO_BLIP), T(ENO_WOB, 90, 30), T(ENO_TSK, 50, 40), T(ENO_WOB, 110, 60), T(ENO_WOB, 30, 80), T(ENO_WOB, 48, 76), T(ENO_WOB, 66, 70), T(ENO_BOING, 20, 127), T(ENO_WOB, 100, 110)), MORE(M_RUBBER)},
    /* the square kick, and every other voice through a hard clip with the top worn off: small, loud and broken */
    {"ICE", 19, 60, 100, 10, ELEVEN(E(ENO_GRIT), T(ENO_SNAP, 70, 60), T(ENO_TSK, 30, 30), E(ENO_FLAM), E(ENO_TSK), E(ENO_TSSH), T(ENO_GRIT, 80, 40), T(ENO_GRIT, 96, 36), T(ENO_GRIT, 112, 30), T(ENO_SPRAY, 50, 60), T(ENO_PING, 30, 70)), MORE(M_CRUSHED)},
    /* five voices and a great deal of tape: each hit comes back darker and later, and the gaps are the rhythm */
    {"SHUTTER", 19, 4, 30, 16, ELEVEN(T(ENO_THUD, 50, 100), T(ENO_SNAP, 56, 90), T(ENO_BLIP, 50, 70), T(ENO_PING, 50, 60), T(ENO_TSK, 60, 50), T(ENO_TSSH, 50, 100), T(ENO_BOING, 30, 110), T(ENO_BOING, 44, 100), T(ENO_WOB, 40, 120), T(ENO_SPRAY, 40, 127), T(ENO_PING, 70, 127)), LIFT(M_EXPOSURE, 3)},
    /* bells and clangs only, kick included, turning slowly in the phaser: struck metal that was never metal */
    {"MAGNET", 19, 16, 50, 12, ELEVEN(T(ENO_PING, 8, 90), T(ENO_PING, 60, 50), T(ENO_TSK, 40, 60), T(ENO_SPRAY, 90, 20), E(ENO_TSK), E(ENO_TSSH), T(ENO_PING, 30, 80), T(ENO_PING, 44, 76), T(ENO_PING, 58, 70), E(ENO_SPRAY), T(ENO_PING, 90, 120)), MORE(M_MAGNET)},
    /* ---- BENCH (Build 41): six kits of homemade synthesis, out from the 1931 and 1959 kits. Things that only vaguely
     * sound like a drum. Each is one moment in the history of people building a rhythm out of what they had. ---- */
    /* the bench itself: hum, static, a relay, a spark, a doorbell. Nothing treated */
    {"BENCH", 19, 6, 30, 6, ELEVEN(E(EBE_HUM), E(EBE_STATIC), E(EBE_RELAY), E(EBE_SPARK), E(EBE_CRACKLE), E(EBE_SHORTWAVE), T(EBE_TWINT, 40, 70), E(EBE_TWINT), T(EBE_TWINT, 88, 56), E(EBE_WIRE), E(EBE_DOORBELL)), MORE(M_WORKBENCH)},
    /* 1931, the Rhythmicon's idea carried on: every sound a pure tone on one harmonic series. The kick is 110 Hz; the
     * rest are set to its 4th to 16th harmonics (snare 5, toms 6, 8, 9, clap 7, rim and ride 12, hat 16, open hat 4, crash 8) */
    {"WHEEL", 19, 0, 10, 0, ELEVEN(E(ERH_LOW), T(EBE_TONE, 9, 40), T(EBE_TONE, 90, 20), T(EBE_TONE, 40, 30), T(EBE_TONE, 116, 12), T(ERH_HIGH, 64, 90), T(EBE_TONE, 26, 60), T(EBE_TONE, 52, 56), T(EBE_TONE, 63, 50), T(ERH_HIGH, 127, 127), T(EBE_TONE, 90, 110)), LIFT(M_LIGHTWHEEL, 6)},
    /* the 1950s: valve voices from the 1959 cabinet with the bench's hum under them, in the spring of a home organ */
    {"VALVE", 19, 12, 30, 8, ELEVEN(E(EBE_HUM), E(ESM_BR), E(ESM_CL), T(EBE_SPARK, 50, 60), E(ESM_MA), T(EBE_CRACKLE, 50, 110), E(ESM_T1), E(ESM_T2), E(ESM_TB1), E(ESM_CY), T(EBE_DOORBELL, 50, 90)), MORE(M_VALVESHED)},
    /* the late 1950s tape studio: test tones and static cut to length, and the tape coming round again darker each time */
    {"CLUB", 19, 4, 20, 12, ELEVEN(T(EBE_HUM, 70, 50), T(EBE_STATIC, 60, 40), T(EBE_TONE, 100, 14), T(EBE_STATIC, 100, 24), T(EBE_RELAY, 64, 64), T(EBE_SHORTWAVE, 80, 80), T(EBE_TONE, 30, 50), T(EBE_TONE, 42, 46), T(EBE_TONE, 54, 40), T(EBE_WIRE, 50, 120), T(EBE_SHORTWAVE, 40, 127)), LIFT(M_TAPECLUB, 3)},
    /* 1963: Raymond Scott built a machine to improvise on the bongos by itself. This is not his circuit: it is a rack
     * of tuned twin-T rings, each hit a little different from the last, left to get on with it */
    {"ROBOT", 19, 10, 50, 40, ELEVEN(T(EBE_TWINT, 20, 80), T(EBE_TWINT, 96, 30), E(EBE_RELAY), T(EBE_TWINT, 110, 20), T(EBE_RELAY, 100, 40), T(EBE_NEON, 100, 30), T(EBE_TWINT, 44, 60), T(EBE_TWINT, 60, 50), T(EBE_TWINT, 76, 40), T(EBE_NEON, 40, 90), T(EBE_TWINT, 120, 24)), MORE(M_BONGOROBOT)},
    /* the 1970s magazine project on a strip of board: a neon buzz for a kick, twin-T toms, everything a little overdriven by the amplifier it was plugged into */
    {"GARAGE", 19, 50, 70, 10, ELEVEN(T(EBE_NEON, 30, 90), E(EBE_STATIC), E(EBE_RELAY), E(EBE_SPARK), E(EBE_CRACKLE), E(EBE_SHORTWAVE), T(EBE_TWINT, 36, 80), T(EBE_TWINT, 52, 76), T(EBE_TWINT, 70, 70), E(EBE_WIRE), T(EBE_NEON, 90, 60)), MORE(M_GARAGE)},
    /* ---- NIKOLA (Build 44): three kits on Tesla's apparatus, one for each laboratory ---- */
    /* South Fifth Avenue and Houston Street, New York, the 1890s: every source as it is, dry */
    {"POLY", 19, 6, 40, 4, ELEVEN(E(ENK_QUAKE), E(ENK_GAP), E(ENK_BREAKER), E(ENK_ROTARY), E(ENK_BRUSH), E(ENK_STREAMER), T(ENK_TURBINE, 40, 72), E(ENK_TURBINE), T(ENK_TURBINE, 88, 56), E(ENK_TOWER), E(ENK_LAMP)), MORE(M_WORKBENCH)},
    /* Colorado Springs, 1899: everything rings longer, in a big wooden room, with the standing wave for toms */
    {"PIKES", 19, 0, 20, 10, ELEVEN(T(ENK_QUAKE, 56, 90), T(ENK_GAP, 56, 84), E(ENK_EGG), T(ENK_ROTARY, 60, 80), E(ENK_BRUSH), T(ENK_STREAMER, 60, 100), T(ENK_STANDING, 0, 50), T(ENK_STANDING, 22, 46), T(ENK_STANDING, 38, 42), T(ENK_TOWER, 56, 100), T(ENK_STANDING, 96, 70)), MORE(M_PIKES)},
    /* Wardenclyffe, Long Island, and the "World System" it was to serve (his name for it, 1900): the tower driven hard, the gap tuned down for a low tom, the turbine for the high end */
    {"WORLD", 19, 50, 70, 8, ELEVEN(T(ENK_QUAKE, 50, 44), T(ENK_GAP, 76, 50), E(ENK_BREAKER), T(ENK_ROTARY, 80, 50), T(ENK_BREAKER, 100, 30), T(ENK_BRUSH, 56, 110), T(ENK_GAP, 12, 80), T(ENK_TURBINE, 76, 50), T(ENK_TURBINE, 104, 40), E(ENK_TOWER), T(ENK_LAMP, 76, 50)), MORE(M_WORKBENCH)},
    /* ---- BELL (Build 44): three kits on Bell's apparatus, laid out sound for sound against the three above ---- */
    /* Exeter Place, Boston, 1876: every source as it is, dry. Against POLYPHASE */
    {"WATSON", 19, 4, 40, 4, ELEVEN(E(EAB_GALLOWS), E(EAB_LIQUID), E(EAB_REED), E(EAB_CHOPPER), E(EAB_WAX), E(EAB_GROOVE), T(EAB_FORK, 40, 72), E(EAB_FORK), T(EAB_FORK, 88, 56), E(EAB_LINE), E(EAB_RINGER)), MORE(M_WORKBENCH)},
    /* the Volta Laboratory, Washington, the 1880s: wax and light. Longer, with the reeds for toms. Against PIKES PEAK */
    {"VOLTA", 19, 0, 20, 10, ELEVEN(T(EAB_GALLOWS, 56, 90), T(EAB_LIQUID, 56, 84), E(EAB_BALANCE), T(EAB_CHOPPER, 60, 80), E(EAB_WAX), T(EAB_GROOVE, 60, 100), T(EAB_HARMONIC, 0, 50), T(EAB_HARMONIC, 22, 46), T(EAB_HARMONIC, 38, 42), T(EAB_LINE, 56, 100), T(EAB_HARMONIC, 96, 70)), MORE(M_PIKES)},
    /* 1915, coast to coast: the line itself driven hard. Against WORLD SYSTEM */
    {"LINES", 19, 50, 70, 8, ELEVEN(T(EAB_GALLOWS, 50, 44), T(EAB_LIQUID, 76, 50), E(EAB_REED), T(EAB_CHOPPER, 80, 50), T(EAB_REED, 100, 30), T(EAB_WAX, 56, 110), T(EAB_LIQUID, 12, 80), T(EAB_BALANCE, 76, 50), T(EAB_BALANCE, 104, 40), E(EAB_LINE), T(EAB_RINGER, 76, 50)), MORE(M_WORKBENCH)},
    /* ---- FM (Build 66): three kits of Big Beat's own six-operator FM sounds (Builds 63 and 65) ---- */
    /* each FM sound in its own place, in a small room: the bank as it was written */
    {"FM", 19, 10, 40, 0, ELEVEN(E(EFM_KICK), E(EFM_SNR), E(EFM_BLOCK), E(EFM_CLAP), E(EFM_HAT), E(EFM_FIZZ), E(EFM_FLOOR), E(EFM_TOM), E(EFM_HIGH), E(EFM_CYM), E(EFM_BELL)), LIFT(M_FMKIT, 5)},
    /* the material sounds (Will, 26 November: "sophie esque sounds", "more sub-bassy"): a sub for the kick, zaps and
     * pops, latex and PVC, glass, in echoes and a turning phaser */
    {"PLASTIC", 19, 20, 60, 10, ELEVEN(E(EFM_SUB), E(EFM_ZAP), E(EFM_POP), E(EFM_LATEX), E(EFM_TICK), E(EFM_HISS), E(EFM_DROP), E(EFM_PVC), E(EFM_GLASS), E(EFM_STEEL), E(EFM_PIPE)), MORE(M_PLASTIC)},
    /* the clang (Will, 26 November: "more clang", "metal"): struck and dropped metal, the noise operator's grit for
     * a snare, the tank for a low tom, all in a big hard room */
    {"FORGE", 19, 40, 60, 6, ELEVEN(E(EFM_BOOM), E(EFM_GRIT), E(EFM_COW), E(EFM_SLAP), E(EFM_TICK), E(EFM_FIZZ), E(EFM_TANK), E(EFM_PIPE), T(EFM_PIPE, 84, 64), E(EFM_ANVIL), E(EFM_STEEL)), MORE(M_FORGE)},
    /* ---- Build 68: the FM history kits (Joe, 27 November: kits from historical FM percussion, named after the people,
     * papers and machines, as true to their work as the sources allow; docs/research/FM-HISTORY-KITS-20261127.md) ---- */
    /* John Chowning's 1973 paper: his drum, wood drum and bell, with his numbers where he gave them, in a big hall */
    {"STANFORD", 19, 10, 40, 0, ELEVEN(E(EH_KICK_73), E(EH_SNARE_73), E(EFM_BLOCK), E(EH_WOOD_73), E(EH_HAT_73), E(EH_RIDE_73), T(EH_TOM_73, 48, 64), E(EH_TOM_73), T(EH_TOM_73, 80, 64), E(EH_GONG_73), E(EFM_BELL)), LIFT(M_STANFORD, 7)},
    /* Pearl Syncussion SY-1 (1979; the kit SYNCSSN, Joe, 27 November): its oscillator modes, the sweep, and S/H (RANDOM) on the toms */
    {"SYNCSSN", 19, 20, 50, 0, ELEVEN(E(EH_SY_KICK), E(EH_SY_SNARE), E(EH_SY_METAL), E(EH_SY_THIN), E(EH_SY_HAT), T(EH_SY_HAT, 64, 100), T(EH_SY_TOM, 56, 64), E(EH_SYNARE), T(EH_SY_UP, 76, 64), E(EH_SY_CLANG), E(EH_SY_VIBE)), LIFT(M_SY1, 5)},
    /* the DX7 and TX81Z: tuned percussion, a fixed-frequency strike, the STK tubular bell */
    {"DX7", 19, 10, 40, 0, ELEVEN(E(EH_DX_KICK), E(EH_DX_SNR), E(EH_MARIMBA), E(EFM_CLAP), E(EFM_HAT), T(EFM_HAT, 64, 100), E(EH_TIMPANI), E(EH_STEELPAN), E(EH_XYLO), E(EH_TUBEBELL), E(EFM_COW)), LIFT(M_DX7, 5)},
    /* the YM3812's rhythm mode: two operators at most, no pitch envelope, 1-bit noise, almost dry */
    {"OPL2", 19, 20, 50, 0, ELEVEN(E(EH_OPL_KICK), E(EH_OPL_SNR), T(EH_OPL_TOM, 100, 30), E(EH_OPL_CLAP), E(EH_OPL_HAT), T(EH_OPL_HAT, 64, 96), T(EH_OPL_TOM, 44, 64), E(EH_OPL_TOM), T(EH_OPL_TOM, 84, 64), E(EH_OPL_CYM), E(EH_OPL_BELL)), LIFT(M_OPL2, 6)},
    /* Yuzo Koshiro's FM club percussion (Streets of Rage 2, 1992), on the YM2612's four operators: not his patches */
    {"KOSHIRO", 19, 30, 60, 0, ELEVEN(E(EH_YM_KICK), E(EH_YM_SNR), E(EH_YM_RIM), E(EH_YM_CLAP), E(EH_YM_HAT), T(EH_YM_HAT, 64, 100), T(EFM_TOM, 48, 64), E(EFM_TOM), T(EFM_TOM, 80, 64), E(EFM_CYM), E(EH_YM_BELL)), LIFT(M_KOSHIRO, 3)},
    /* the drum-machine branch: Machinedrum's EFM, Waldorf Attack, Microtonic */
    {"EFM", 19, 30, 60, 0, ELEVEN(E(EH_EFM_BD), E(EH_EFM_SD), T(EH_CONGA, 92, 40), E(EFM_SLAP), E(EH_EFM_HH), T(EH_EFM_HH, 64, 108), E(EH_ATK_TOM), E(EH_CONGA), T(EH_CONGA, 80, 64), E(EFM_CYM), E(EH_RATTLE)), LIFT(M_EFM, 3)},
    /* amapiano's log drum: the DX10's shape (a carrier, two modulators), tuned on three toms for a bass line */
    {"LOGDRUM", 19, 20, 50, 0, ELEVEN(E(EFM_KICK), E(EFM_WIRE), E(EFM_BLOCK), E(EFM_CLAP), E(EH_SHAKER), E(EFM_HISS), T(EH_LOG_LOW, 56, 64), E(EH_LOG_LOW), T(EH_LOG_LOW, 72, 64), E(EFM_CYM), E(EH_LOG_HIGH)), LIFT(M_LOGDRUM, 3)},
    /* Jean-Claude Risset at Bell Labs: the 1969 catalogue's drum (#400, snares on and off at his 120 to 160 Hz,
     * #410 the metallic one) and bell (#430), and the recovered FM score of August 1968, in a large room */
    {"RISSET", 19, 10, 40, 0, ELEVEN(E(EH_KICK_69), E(EH_SNARE_69), T(EH_DRUM_69, 71, 40), E(EH_METAL_69), E(EH_HAT_69), T(EH_HAT_69, 64, 100), T(EH_DRUM_69, 51, 64), T(EH_DRUM_69, 65, 64), T(EH_DRUM_69, 77, 64), E(EH_FM_68), E(EH_BELL_69)), LIFT(M_RISSET, 6)},
    {"FM-1", 19, 10, 40, 0, ELEVEN(E(EF1_BD_WHO), E(EF1_BRUSHES), E(EF1_BLOCK), E(EF1_SAW_EM), E(EF1_TAMB), E(EF1_FINGER), E(EF1_LOG), E(EF1_CONGA), E(EF1_TIMBALI), E(EF1_CLANG), E(EF1_COWBELL)), LIFT(M_FM1, 4)},
    {"FM-1 BELL", 19, 10, 40, 0, ELEVEN(E(EF1_TIMPANI), E(EF1_TORIM), E(EF1_KALIMBA), E(EF1_MONO_M), E(EF1_STEEL), E(EF1_FROGBELL), E(EF1_TOMS), E(EF1_PERC), E(EF1_BOWOAN), E(EF1_GONGS), E(EF1_TUBES)), LIFT(M_FM1_BELL, 4)},
    /* ---- BODY (Build 113; drafts) ---- a frame drum for the kick and a hand drum for the backbeat in all three */
    /* things shaken: bamboo, tambourine, cabasa, sekere, three maracas, sleigh bells */
    {"SHAKEN", 20, 0, 40, 6, ELEVEN(T(EBO_FRAME, 0, 86), T(EBO_HAND, 72, 50), T(ESH_BAMBOO, 64, 56), T(ESH_TAMB, 56, 58), E(ESH_CABASA), T(ESH_SEKERE, 64, 100), T(ESH_MARACA, 24, 76), T(ESH_MARACA, 64, 68), T(ESH_MARACA, 104, 62), T(ESH_SLEIGH, 64, 110), T(ESH_TAMB, 88, 70)), MORE(M_SHAKEN)},
    /* skins struck by hand: frame, hand drum and tabla, a wood rim, a bowl for the ride */
    {"SKINS", 20, 0, 50, 4, ELEVEN(T(EBO_FRAME, 4, 84), T(EBO_HAND, 92, 46), T(EBO_WOOD, 76, 50), T(EBO_HAND, 112, 36), T(ESH_CABASA, 50, 66), T(EBO_FRAME, 96, 92), T(EBO_HAND, 40, 70), T(EBO_FRAME, 64, 70), T(EBO_TABLA, 72, 64), T(EBO_TABLA, 20, 110), T(EBO_BOWL, 64, 40)), MORE(M_SKINS)},
    /* small objects on a table, close and dry: wood, bars and bowls */
    {"TABLETOP", 20, 0, 40, 2, ELEVEN(T(EBO_HAND, 4, 72), T(EBO_FRAME, 88, 44), T(EBO_WOOD, 96, 44), T(EBO_TUNED, 80, 22), T(EBO_TUNED, 112, 10), T(EBO_TUNED, 104, 64), T(EBO_WOOD, 28, 70), T(EBO_WOOD, 60, 64), T(EBO_BOWL, 80, 28), T(EBO_BOWL, 56, 72), T(EBO_BOWL, 112, 50)), MORE(M_TABLETOP)},
    /* ---- LAB (Build 114; drafts) ---- filed here by F_LAB, whatever their kick and snare */
    /* FM drums with nothing on them: a DX kick and snare, a block, a tick and a hiss, three dropping toms, an anvil, steel */
    {"DRY FM", F_LAB, 0, 50, 0, ELEVEN(T(EH_DX_KICK, 64, 58), E(EH_DX_SNR), T(EFM_BLOCK, 76, 50), T(EH_SY_THIN, 64, 70), E(EFM_TICK), T(EFM_HISS, 64, 48), T(EFM_DROP, 40, 56), T(EFM_DROP, 60, 52), T(EFM_DROP, 80, 48), T(EFM_ANVIL, 64, 50), T(EFM_STEEL, 72, 64)), LIFT(M_DRYFM, 4)},
    /* the punch of the first digital drum machines, with nothing recorded: every layer is made here. Not an emulation of any */
    {"DIGITAL", F_LAB, 30, 84, 0, ELEVEN(T(E909_BD, 60, 44), T(EBB_SD, 58, 38), E(E909_RS), T(EKP_CP, 64, 50), T(EBB_CH, 56, 40), T(EBB_OH, 56, 40), T(EHX_TOM, 44, 44), T(EHX_TOM, 60, 42), T(EHX_TOM, 76, 40), T(EWR_SMASH, 56, 50), T(E606_CY, 76, 34)), MORE(M_DIGITAL)},
    /* a kit to play by hand over MIDI: each sound darkens as well as quietens when struck softly (measured, not heard) */
    {"STRIKE", F_LAB, 10, 50, 4, ELEVEN(E(ENO_THUD), E(E909_SD), E(E909_RS), E(EBB_CP), T(EBB_CH, 70, 56), T(EBB_OH, 70, 60), T(EBB_SKIN, 48, 64), E(EBB_SKIN), T(EBB_SKIN, 80, 60), E(EKR_CY), T(EGM_CHINA, 72, 50)), LIFT(M_STRIKE, 3)},
    {"DUST", F_LAB, 0, 30, 20, {{0, 0, 0}}, BASED(M_DUSTKIT, "SHAKEN", 3)},
    {"MUTED", F_LAB, 0, 50, 4, {{0, 0, 0}}, BASED(M_MUTED, "SKINS", 0)},
    {"CERAMIC", F_LAB, 0, 40, 2, {{0, 0, 0}}, BASED(M_CERAMIC, "TABLETOP", 0)},
    /* Build 115 */
    /* the noise of the first sound chips, from a shift register: no recording. The toms are the kick's falling sine, higher */
    {"CHIP", F_LAB, 10, 50, 0, ELEVEN(E(ECH_KICK), E(ECH_SNARE), T(ECH_TIN, 100, 20), T(ECH_SNARE, 90, 36), E(ECH_HAT), E(ECH_OPEN), T(ECH_KICK, 88, 50), T(ECH_KICK, 100, 46), T(ECH_KICK, 112, 42), E(ECH_CRASH), E(ECH_TIN)), LIFT(M_CHIP, 3)},
    /* plucked strings for every drum: four ring at once, and a fifth takes the one longest unstruck */
    {"WIRE", F_LAB, 0, 40, 0, ELEVEN(E(EWI_THRUM), E(EWI_SNARL), T(EWI_PLUCK, 100, 16), T(EWI_SNARL, 92, 40), T(EWI_HARP, 112, 6), T(EWI_HARP, 100, 44), T(EWI_TWANG, 52, 50), T(EWI_TWANG, 64, 46), T(EWI_TWANG, 76, 42), T(EWI_HARP, 64, 90), E(EWI_PLUCK)), LIFT(M_WIRE, 3)},
    /* the tuned bar across the eleven keys, a five-note scale over two octaves: played as a tune */
    {"MALLETS", F_LAB, 0, 30, 0, ELEVEN(T(EBO_TUNED, 0, 80), T(EBO_TUNED, 11, 80), T(EBO_TUNED, 21, 78), T(EBO_TUNED, 37, 76), T(EBO_TUNED, 48, 74), T(EBO_TUNED, 64, 72), T(EBO_TUNED, 75, 70), T(EBO_TUNED, 85, 68), T(EBO_TUNED, 101, 66), T(EBO_TUNED, 112, 64), T(EBO_TUNED, 127, 62)), MORE(M_MALLETS)},
    /* a pair of tablas and a hand drum, for the hands: low, open, closed, slapped */
    {"TABLAS", F_LAB, 0, 40, 2, ELEVEN(T(EBO_FRAME, 8, 92), E(EBO_TABLA), T(EBO_TABLA, 100, 28), T(EBO_HAND, 110, 30), T(EBO_HAND, 92, 22), T(EBO_TABLA, 76, 92), T(EBO_TABLA, 40, 70), T(EBO_TABLA, 52, 66), T(EBO_TABLA, 84, 60), T(EBO_TABLA, 16, 110), T(EBO_TABLA, 96, 70)), MORE(M_TABLAS)},
    /* the quietest things here: a soft kick, brushes, wax, a soft rim, hiss. For under a voice */
    {"PAPER", F_LAB, 0, 20, 6, ELEVEN(T(EBB_SOFT, 60, 50), E(EBB_BRUSH), E(E808_SOFT_RIM), T(ESM_BR, 56, 80), T(ENK_BRUSH, 64, 110), T(EFU_HISS, 64, 36), T(EBB_SKIN, 52, 46), T(EBB_SKIN, 64, 42), T(EBB_SKIN, 76, 38), T(EAB_WAX, 48, 110), E(ECR_MA)), LIFT(M_PAPER, 5)},
    /* one metal from rim to ride: steel short, shorter, open and long; anvils for the toms and the crash */
    {"METAL", F_LAB, 20, 50, 4, ELEVEN(E(EAB_GALLOWS), E(EAB_LIQUID), T(EFM_STEEL, 84, 30), T(EFM_COW, 80, 30), T(EFM_STEEL, 112, 14), T(EFM_STEEL, 104, 56), T(EWR_ANVIL, 40, 44), T(EWR_ANVIL, 56, 42), T(EWR_ANVIL, 72, 40), T(EFM_ANVIL, 64, 90), T(EFM_STEEL, 72, 84)), LIFT(M_METAL, 3)},
    {"DRIVEN", F_LAB, 96, 90, 0, {{0, 0, 0}}, BASED(M_DRIVEN, "DIGITAL", 0)},
    {"ROOM", F_LAB, 10, 50, 4, {{0, 0, 0}}, BASED(M_ROOM, "STRIKE", 3)},
    {"DENSE", F_LAB, 0, 40, 10, {{0, 0, 0}}, BASED(M_DENSE, "SHAKEN", 0)},
    /* Build 138: the joined bodies for every drum: the pot low, two skins, a slit drum, a plate short and long, the tank */
    {"TWIN", F_LAB, 0, 40, 0, ELEVEN(T(ETW_UDU, 44, 70), T(ETW_HEADS, 100, 40), T(ETW_SLIT, 92, 40), E(ETW_SLIT), T(ETW_PLATE, 112, 10), T(ETW_PLATE, 100, 50), T(ETW_HEADS, 40, 64), E(ETW_HEADS), T(ETW_HEADS, 84, 60), T(ETW_PLATE, 64, 100), E(ETW_TANK)), 0, 0, 0, 0},
};
#undef E
#undef T
enum { KITS = sizeof KIT / sizeof KIT[0] };

/* ---- Kits by machine (Build 27; Will and Joe, 24 November) ----
 * ALGO steps from machine to machine and PRESETS through that machine's kits. A kit belongs to the machine its
 * bass drum and snare both come from. Every other kit, made of several machines or of our own engines, is one of
 * ours and stands under BIG BEAT, which comes first; the machines follow in the order they were made.
 * So the kits have two numbers: the place in the table above, and the place in this order, which is the number
 * the instrument knows a kit by. KIT_AT[] gives the table place for each. */
static const char *const MACHINE[] = {"BIG BEAT STUDIO" /* ours: Joe, 24 November */, "1931", "SIDEMAN", "MINIPOPS", "ACE", "77", "66", "R.KING", "SYNARE", "CR", "KR", "SYN", "SPACE", "CLAPTRAP", "55", "VL-1",
                                      "808", "HEX", "606", "88", "SYNSONIC", "MR10", "110", "909", "KPR",
                                      "NIKOLA", "BELL" /* Build 44: two machines that never were, last so that no kept kit number moves */,
                                      "FM" /* Build 66: the FM kits, last for the same reason */,
                                      "FM-1" /* Build 76: the FM-1 factory kits, last for the same reason */,
                                      "BODY" /* Build 113: kits of the shaken and struck models, last for the same reason */,
                                      "LAB" /* Build 114: kits that mix machines, put here by name (family F_LAB) so that none goes to the first
                                               machine and moves every number after it. New kits of any kind can be added at the end of this. */};
enum { MACHINES = sizeof MACHINE / sizeof MACHINE[0] };
static uint8_t KIT_AT[KITS], KIT_MACHINE[KITS], kits_sorted;
static int same(const char *a, const char *b);
static const bb_kit *kit_named(const char *name);
static void kits_sort(void)
{
    uint8_t of[KITS];
    for (unsigned k = 0; k < KITS; k++) {
        const bb_kit *sounds = KIT[k].base ? kit_named(KIT[k].base) : &KIT[k];
        if (!sounds) sounds = &KIT[k];
        const char *kick = ENGINE[sounds->pad[K_KICK].engine].from, *snare = ENGINE[sounds->pad[K_SNARE].engine].from;
        of[k] = 0;
        if (same(kick, snare)) for (unsigned i = 1; i < MACHINES; i++) if (same(kick, MACHINE[i])) of[k] = (uint8_t)i;
        if (KIT[k].family == F_LAB) of[k] = MACHINES - 1;
    }
    unsigned n = 0;
    for (unsigned i = 0; i < MACHINES; i++) for (unsigned k = 0; k < KITS; k++) if (of[k] == i) { KIT_AT[n] = (uint8_t)k; KIT_MACHINE[n] = (uint8_t)i; n++; }
    kits_sorted = 1;
}
/* A set kept before Build 27 has its kit by its place in the table; kits are now counted machine by machine. */
static unsigned kit_now_of(unsigned was) { if (!kits_sorted) kits_sort(); for (unsigned k = 0; k < KITS; k++) if (KIT_AT[k] == was) return k; return was; }
static const char *kit_name_of(unsigned kit) { if (!kits_sorted) kits_sort(); return kit < KITS ? KIT[KIT_AT[kit]].name : ""; }
static const char *kit_family_of(unsigned kit) { if (!kits_sorted) kits_sort(); return kit < KITS ? MACHINE[KIT_MACHINE[kit]] : ""; }
static void kit_more(bb_inst *m, const bb_more *list, unsigned count)
{
    /* A kit that distorts its sounds without saying how hard is driven as hard as its most distorted sound's amount:
     * that is what the amount alone meant when these kits were made (Builds 12 to 14). */
    unsigned hardest = 0, said = 0;
    for (unsigned i = 0; i < count; i++) {
        const bb_more *x = &list[i];
        if (x->what == M_DIST && x->value > hardest) hardest = x->value;
        if (x->what == M_MORE + BB_FXM_DIST_CLIP) said = 1;
    }
    if (hardest && !said) m->fx_more[BB_FXM_DIST_CLIP] = (uint8_t)(hardest > 127 ? 127 : hardest);
    for (unsigned i = 0; i < count; i++) {
        const bb_more *x = &list[i];
        if (x->what >= M_TIME) {
            uint8_t v = x->value;
            switch (x->what) {
            case M_TIME: m->fx_set[BB_FXSET_TIME] = (uint8_t)bb_fx_time_of_division(v); break;   /* the kits name one of the eight old lengths */
            case M_REPEAT: m->fx_set[BB_FXSET_REPEAT] = v; break;
            case M_SIZE: m->fx_set[BB_FXSET_SIZE] = v; break;
            case M_RATE: m->fx_set[BB_FXSET_RATE] = v; break;
            case M_LFO_RATE: m->lfo_rate = v; break;
            case M_LFO_SHAPE: m->lfo_shape = v < BB_SHAPES ? v : 0; break;
            case M_ATTACK: m->env[BB_ENV_ATTACK] = v; break;
            case M_ENV_DECAY: m->env[BB_ENV_DECAY] = v; break;
            case M_RELEASE: m->env[BB_ENV_RELEASE] = bb_release_was(v); break;
            default: if (x->what >= M_MORE && x->what < M_MORE + BB_FXM) m->fx_more[x->what - M_MORE] = v > 127 ? 127 : v; break;
            }
            continue;
        }
        for (unsigned k = x->key == ALL ? 0u : x->key; k < BB_PADS && (x->key == ALL || k == x->key); k++) {
            bb_pad *p = &m->pad[k]; uint8_t v = x->value;
            switch (x->what) {
            case M_ENGINE: if (x->value < bb_engine_count()) { if (p->engine != x->value) bb_pad_more_reset(p); p->engine = x->value; } break;
            case M_PITCH: p->param[BB_PARAM_PITCH] = v; break;
            case M_DECAY: p->param[BB_PARAM_DECAY] = bb_decay_was(v); break;
            case M_EMPH: p->param[BB_PARAM_EMPHASIS] = v; break;
            case M_RAND: p->param[BB_PARAM_RANDOM] = v; break;
            case M_VOL: p->volume = v; break;
            case M_LFO: p->lfo_amount = v; break;
            case M_LFO_TO: p->lfo_to = v < BB_LFO_ALL ? v : 0; break;
            case M_DELAY: m->fx[k][BB_FX_DELAY] = v; break;
            case M_SPRING: m->fx[k][BB_FX_SPRING] = v; break;
            case M_DIST: m->fx[k][BB_FX_DIST] = v; break;
            case M_PHASE: m->fx[k][BB_FX_PHASE] = v; break;
            }
        }
    }
}
static const bb_kit *kit_named(const char *name);
/* A kit has eleven sounds, on the eleven black keys. The kits were laid out for 27 keys, and on the eleven places
 * that kept a key many have the same sound twice (a "ride" that is the crash again, a "clap" that is the snare)
 * while a sound the machine is known for sat on a key that is gone: the 808's cowbell, a rhythm box's maracas.
 * So, once a kit is on: each place that only repeats another gives way to the best sound left without a key.
 *   The ride, crash, clap and rim places can give way, in that order, when their engine is also on another of
 *   the eleven. The kick, snare, three toms and two hats never do: where those repeat it is on purpose, tuned apart.
 *   The best sound left: a cowbell or a cuica first, then a block or claves, then something shaken or scraped, then a hand
 *   drum, then anything else; never one whose engine one of the eleven already has. */
static int same(const char *a, const char *b);
static int has_word(const char *name, const char *word)
{
    for (; *name; name++) { const char *a = name, *b = word; while (*b && *a == *b) a++, b++; if (!*b) return 1; }
    return 0;
}
static unsigned keyless_rank(const char *name)
{
    static const char *const word[] = {"COWBELL", "CUICA", 0, "BLOCK", "TEMPLE", "WOOD", "CLAVES", "AGOGO", 0, "MARACAS", "TAMBO", "GUIRO", "CABASA", "QUIJADA", "SHAKER", 0, "CONGA", "BONGO", "TIMBALE", 0};
    unsigned rank = 0;
    for (unsigned i = 0; i < sizeof word / sizeof word[0]; i++) { if (!word[i]) { rank++; continue; } if (has_word(name, word[i])) return rank; }
    return rank;
}
static void kit_eleven(bb_inst *m)
{
    enum { RIM = 2, CLAP = 3, CRASH = 9, RIDE = 10 };
    static const uint8_t give[4] = {RIDE, CRASH, CLAP, RIM};
#define AT(sound) m->pad[bb_sound_pad(sound)].engine
    /* ELECTRO is nothing without the 808's cowbell, and has no place that repeats: it takes the ride's */
    if (same(bb_inst_kit_name(m), "ELECTRO")) for (unsigned k = 0; k < BB_PADS; k++) if (bb_pad_sound(k) < 0 && has_word(bb_engine_at(m->pad[k].engine)->name, "COWBELL")) { m->pad[bb_sound_pad(RIDE)] = m->pad[k]; break; }
    for (unsigned g = 0; g < 4; g++) {
        unsigned place = give[g], e = AT(place), repeats = 0;
        for (unsigned i = 0; i < BB_SOUNDS; i++) repeats |= i != place && AT(i) == e;
        if (!repeats) continue;
        unsigned best = BB_PADS, best_rank = 99;
        for (unsigned k = 0; k < BB_PADS; k++) {
            if (bb_pad_sound(k) >= 0) continue;
            if (!m->pad[k].param[BB_PARAM_PITCH] && !m->pad[k].engine) continue;   /* a kit of eleven has nothing there: engine 0, pitch 0 (its decay is not:
                                                               * bb_decay_was(0) is 38 since Build 48, so the 808 BASS drum of an empty
                                                               * place took the rim, clap, crash or ride of 37 kits until Build 74) */
            unsigned on = 0;
            for (unsigned i = 0; i < BB_SOUNDS; i++) on |= AT(i) == m->pad[k].engine;
            if (on) continue;
            unsigned rank = keyless_rank(bb_engine_at(m->pad[k].engine)->name);
            if (rank < best_rank) { best = k; best_rank = rank; }
        }
        if (best == BB_PADS) continue;
        m->pad[bb_sound_pad(place)] = m->pad[best];
        for (unsigned f = 0; f < BB_FX; f++) m->fx[bb_sound_pad(place)][f] = m->fx[best][f];
    }
#undef AT
}
static void kit_apply_one(bb_inst *m, unsigned kit);
static void kit_fx_one(bb_inst *m)
{
    /* The effects are the whole machine's (Will, 25 November). A kit was written with an amount for each sound; the one
     * amount it now starts with is the mean over its eleven played sounds, so the kit is about as wet as it was. Kits
     * that sent one sound alone to an effect (a dub snare) are changed by this and want setting again by ear. */
    for (unsigned f = 0; f < BB_FX; f++) {
        unsigned sum = 0;
        for (unsigned a = 0; a < BB_SOUNDS; a++) sum += m->fx[bb_sound_pad(a)][f];
        for (unsigned a = 0; a < BB_PADS; a++) m->fx[a][f] = (uint8_t)((sum + BB_SOUNDS / 2u) / BB_SOUNDS);
    }
}
#if BB1
/* Dillo's lane is on the eleventh key, where a kit puts its ride and makes its swaps: the bass is kept through all of it */
static void kit_apply_to(bb_inst *m, unsigned kit)
{
    if (!kits_sorted) kits_sort();
    if (kit >= KITS) return;
    bb_pad bass = m->pad[BB_LANES - 1]; uint8_t sends[BB_FX]; memcpy(sends, m->fx[BB_LANES - 1], sizeof sends);
    memset(m->fx[BB_LANES - 1], 0, sizeof sends);     /* build 27: the bass's key is one of the eleven a kit's Mix is the mean of, and
                                                       * the bass's own sends were in that mean: the same kit gave another Mix after
                                                       * a Mix had been turned. Counted as none, which is how every kit first loaded. */
    kit_apply_one(m, KIT_AT[kit]); m->kit = (uint8_t)kit; kit_eleven(m); kit_fx_one(m);
    m->pad[BB_LANES - 1] = bass; memcpy(m->fx[BB_LANES - 1], sends, sizeof sends);
}
#else
static void kit_apply_to(bb_inst *m, unsigned kit) { if (!kits_sorted) kits_sort(); if (kit >= KITS) return; kit_apply_one(m, KIT_AT[kit]); m->kit = (uint8_t)kit; kit_eleven(m); kit_fx_one(m); }
#endif
static void kit_apply_one(bb_inst *m, unsigned kit)
{
    if (kit >= KITS) return;
    const bb_kit *own = &KIT[kit], *from = own->base ? kit_named(own->base) : 0, *sounds = from ? from : own;
    for (unsigned k = 0; k < BB_PADS; k++) {
        bb_pad *p = &m->pad[k];
#if BB1
        if (k == BB_LANES - 1) continue;          /* Dillo's lane: a kit is the drums, the bass stays as it is */
#endif
        p->engine = sounds->pad[k].engine; p->volume = 100; p->lfo_amount = 0; p->lfo_to = 0; p->follow_amount = 0; p->follow_to = 0; bb_pad_more_reset(p);
        p->param[BB_PARAM_PITCH] = sounds->pad[k].pitch; p->param[BB_PARAM_DECAY] = bb_decay_was(sounds->pad[k].decay);    /* the kit table is in the numbers it was written in */ p->param[BB_PARAM_EMPHASIS] = 64; p->param[BB_PARAM_RANDOM] = 0;
        for (unsigned e = 0; e < BB_FX; e++) m->fx[k][e] = 0;
    }
    /* a kit is the whole instrument as it should sound: everything it does not name goes back to where it starts */
    m->env[BB_ENV_ATTACK] = 0; m->env[BB_ENV_DECAY] = 64; m->env[BB_ENV_RELEASE] = 64; m->lfo_rate = 40; m->lfo_shape = 0;
    bb_inst_fx_defaults(m);
    if (from) kit_more(m, from->more, from->mores);
    m->drive = own->drive; m->punch = own->punch; m->env[BB_ENV_RANDOM] = own->random;
    kit_more(m, own->more, own->mores);
    m->kit = (uint8_t)kit;
}
static int same(const char *a, const char *b) { while (*a && *a == *b) a++, b++; return *a == *b; }   /* the firmware has no C library */
static const bb_kit *kit_named(const char *name)
{
    for (unsigned k = 0; k < KITS; k++) if (!KIT[k].base && same(KIT[k].name, name)) return &KIT[k];
    return 0;
}
unsigned bb_kit_count(void) { return KITS; }
const char *bb_kit_name(unsigned kit) { return kit_name_of(kit); }
void bb_kit_load(bb_inst *m, unsigned kit) { kit_apply_to(m, kit); }

/* Build 107: a kit made of known good sounds (Joe's Elixir 1.7.1 audit, THE FAMILIAR: "recombination of working drum
 * voices rather than unrestricted parameter randomization"). For each of the eleven sounds not protected (bit n:
 * sound n), one of the factory kits' own sounds of the same kind (a kick for a kick, a closed hat for a closed hat: the
 * hats' choke comes with the kind) and the same backend (an FM voice for an FM voice, so the work on the two cores is
 * as it was), chosen by the seed: the same seed, the same kit. Its engine, pitch and decay as that kit has them; the
 * sound's level, EMPHASIS, LFO and effect sends stay. A different sound where there is one. Returns how many changed.
 * A revert is core/bb_kit_move.h's (begin before, revert after). */
static unsigned engine_kind_of(unsigned engine);
static int fam_backend(unsigned e) { return bb_engine_at(e)->fm_patch != 0; }
/* The pool: every factory kit's eleven played sounds as the kit plays them (its changes and its moves into the
 * eleven applied), each once: voice/generated/bb_familiar_pool.h, made by tools/gen_familiar_pool.c (make
 * familiar-pool) from bb_kit_load itself; tests/test_familiar.c fails if it no longer matches the kits. In flash. */
typedef struct { uint16_t engine; uint8_t pitch, decay; } bb_familiar_sound;
#ifdef BB_FAMILIAR_GEN
static const bb_familiar_sound FAMILIAR_POOL[1] = {{0, 0, 0}};
enum { FAMILIAR_SOUNDS = 0 };
#else
#include "generated/bb_familiar_pool.h"
enum { FAMILIAR_SOUNDS = sizeof FAMILIAR_POOL / sizeof FAMILIAR_POOL[0] };
#endif
int bb_kit_familiar_pool(unsigned i, unsigned *engine, unsigned *pitch, unsigned *decay)
{
    if (i >= FAMILIAR_SOUNDS) return 0;
    *engine = FAMILIAR_POOL[i].engine; *pitch = FAMILIAR_POOL[i].pitch; *decay = FAMILIAR_POOL[i].decay;
    return 1;
}
unsigned bb_kit_familiar(bb_inst *m, uint32_t seed, uint32_t protect)
{
    unsigned changed = 0;
    for (unsigned s = 0; s < BB_SOUNDS; s++) {
        if (protect >> s & 1u) continue;
        bb_pad *to = &m->pad[bb_sound_pad(s)];
        if (to->engine >= ENGINES) continue;
        unsigned kind = engine_kind_of(to->engine), fm = (unsigned)fam_backend(to->engine), count = 0, other = 0;
        if (kind == BB_ENGINE_RETIRED) continue;
        for (unsigned i = 0; i < FAMILIAR_SOUNDS; i++) {
            unsigned e = FAMILIAR_POOL[i].engine;
            if (e < ENGINES && engine_kind_of(e) == kind && (unsigned)fam_backend(e) == fm) { count++; other += e != to->engine; }
        }
        if (!count) continue;
        uint32_t r = seed * 2654435761u ^ (s + 1u) * 0x9E3779B9u; r ^= r >> 15; r *= 0x85EBCA6Bu; r ^= r >> 13;
        unsigned pick = r % (other ? other : count), at = 0;
        for (unsigned i = 0; i < FAMILIAR_SOUNDS; i++) {
            const bb_familiar_sound *f = &FAMILIAR_POOL[i];
            if (f->engine >= ENGINES || engine_kind_of(f->engine) != kind || (unsigned)fam_backend(f->engine) != fm) continue;
            if (other && f->engine == to->engine) continue;
            if (at++ != pick) continue;
            changed += f->engine != to->engine || to->param[BB_PARAM_PITCH] != f->pitch || to->param[BB_PARAM_DECAY] != f->decay;
            if (to->engine != f->engine) bb_pad_more_reset(to);
            to->engine = f->engine; to->param[BB_PARAM_PITCH] = f->pitch; to->param[BB_PARAM_DECAY] = f->decay;
            break;
        }
    }
    return changed;
}

/* Build 75 (Joe, 29 November, the listening tests): SOFT RIM, LO SKIN and MID SKIN turned down, and CB RING now the
 * 808 COWBELL's own voice; they keep their numbers for sets that hold them, and the lists no longer offer them */
static unsigned engine_kind_of(unsigned engine)
{
    if (engine >= E808_SOFT_RIM && engine <= E808_MID_SKIN) return BB_ENGINE_RETIRED;
    return bb_engine_at(engine)->kind;
}
static unsigned engine_mores_of(unsigned engine)       /* how many MORE an engine has: they are numbered from the first, with no gaps */
{
    unsigned n = 0;
    while (n < BB_MORE && bb_engine_more(engine, n, 0, 0, 0, 0)) n++;
    return n;
}
#if BB1
/* BB1 3.0: Dillo's bass into the drums' sum, after the voices and before the kit's lift (which is not the bass's) */
#include "bb_bass.h"
#include "bb_smp.h"
static bb_bass *pads_bass;
void bb_pads_set_bass(bb_bass *b) { pads_bass = b; }
/* BB1 3.0: the sampled machines (voice/bb_smp.h). They are kits after the synthesised ones: with one chosen, a
 * sound the machine has is played from the library and a sound it has not stays the synthesised drum beneath. */
static bb_smp *pads_smp;
/* Called once per stretch before the three render paths diverge. A sampled
 * main kit owns the sampler exclusively, to avoid cross-machine choking. */
unsigned bb_second_fire(const bb_inst *m)
{
    unsigned mask = m->second.fire, n = 0;
    if (!mask || !pads_smp || m->kit >= KITS) return 0;
    float gain = (float)m->second.level * (float)m->volume * 0.0001f;
    for (unsigned i = 0; i < BB_SOUNDS - 1u; i++) {
        if (!(mask & (1u << i))) continue;
        float force = (m->second.accent[m->second.step] & (1u << i)) ? 1.0f : 0.8f;
        n += bb_smp_play(pads_smp, m->second.kit, bb_sound_pad(i), gain * force, 1.0f);
    }
    return n;
}
#define SMP_KIT(m) (pads_smp && (m)->kit >= KITS ? (unsigned)(m)->kit - KITS : ~0u)
/* The save knows machines by the library's names. A second machine whose library is not here keeps its name
 * (and its rhythm, silent) for the next save. */
static char second_lost[12];
void bb_pads_bb1_names(const bb_inst *m, char main_name[12], char second_name[12])
{
    memset(main_name, 0, 12); memset(second_name, 0, 12);
    if (SMP_KIT(m) != ~0u) memcpy(main_name, pads_smp->lib->name[SMP_KIT(m)], 12);
    if (pads_smp && m->second.kit < pads_smp->lib->kits) memcpy(second_name, pads_smp->lib->name[m->second.kit], 12);
    else if (m->second.kit == 255u) memcpy(second_name, second_lost, 12);
}
void bb_pads_bb1_resolve(bb_inst *m, const char main_name[12], const char second_name[12])
{
    unsigned found = ~0u, second = ~0u;
    for (unsigned k = 0; pads_smp && k < pads_smp->lib->kits; k++) {
        if (main_name[0] && !memcmp(main_name, pads_smp->lib->name[k], 12)) found = k;
        if (second_name[0] && !memcmp(second_name, pads_smp->lib->name[k], 12)) second = k;
    }
    if (found != ~0u) m->kit = (uint8_t)(KITS + found);
    else if (m->kit >= KITS) m->kit = 0;                  /* the machine is not here: the synthesised drums beneath play, under the first kit's name */
    memset(second_lost, 0, sizeof second_lost);
    if (second != ~0u) m->second.kit = (uint8_t)second;
    else if (second_name[0]) { m->second.kit = 255; memcpy(second_lost, second_name, 11); }
    else m->second.kit = 0;
}
static void kit_apply_bb1(bb_inst *m, unsigned kit)
{
    if (kit < KITS) { kit_apply_to(m, kit); return; }
    if (!pads_smp || kit - KITS >= pads_smp->lib->kits) return;
    m->kit = (uint8_t)kit;
    /* a sound the machine has starts as recorded: PITCH in the middle, then tunes it; DECAY at the top, then shortens
     * it. A sound it has not keeps the synthesised drum's own settings. */
    for (unsigned l = 0; l + 1u < BB_LANES; l++) if (bb_smp_for(pads_smp->lib, kit - KITS, l)) { m->pad[l].param[BB_PARAM_PITCH] = 64; m->pad[l].param[BB_PARAM_DECAY] = 127; }
}
static const char *kit_name_bb1(unsigned kit) { return kit < KITS ? kit_name_of(kit) : pads_smp ? bb_smp_name(pads_smp->lib, kit - KITS) : ""; }
static const char *kit_family_bb1(unsigned kit) { return kit < KITS ? kit_family_of(kit) : "SAMPLED"; }
void bb_pads_set_smp(bb_smp *s)
{
    pads_smp = s && s->lib && s->lib->kits ? s : 0;
    bb_inst_set_kits(KITS + (pads_smp ? pads_smp->lib->kits : 0u), kit_apply_bb1, kit_name_bb1, kit_family_bb1);
}
#if defined(BB_BASS_CORE1) && defined(BB_CORE1)
static void bass_piece_mix(const bb_inst *, float *, float *, float *, float *, unsigned, float);
#define BASS_MIX bass_piece_mix
#else
#define BASS_MIX(m,l,r,ds,ss,n,gain) bb_bass_into_sends(pads_bass,m,l,r,ds,ss,n,gain)
#endif
#define BASS_PIECE(m, l, r, ds, ss, n, lift) do { if (pads_bass) BASS_MIX(m, l, r, ds, ss, n, 1.0f / (lift)); \
                                          if (pads_smp) smp_piece(l, r, n, 1.0f / (lift)); } while (0)
static void smp_piece(float *l, float *r, unsigned n, float gain);
#else
#define BASS_PIECE(m, l, r, ds, ss, n, lift) do { } while (0)
#endif

#include "bb_tuning.inc"
unsigned bb_pads_tuning(const uint8_t **table) { if (table) *table = ENGINE_TUNE; return (unsigned)sizeof ENGINE_TUNE; }
void bb_pads_init(bb_pads *p, float sample_rate)
{
    bb_inst_tuning(ENGINE_TUNE, (unsigned)sizeof ENGINE_TUNE);          /* Build 155: each engine's own pitch, for the scale */
    memset(p, 0, sizeof *p);
    p->rate = sample_rate; p->rng = 0x9E3779B9u;
    for (unsigned lane = 0; lane < BB_PADS; lane++) {
        p->fm6_rng[lane] = 0x9E3779B9u ^ (0x85EBCA6Bu * (lane + 1u));
        if (!p->fm6_rng[lane]) p->fm6_rng[lane] = lane + 1u;
    }
    bb_circuit_init(&p->circuit, 0, sample_rate);
    memset(p->engine, 0xFF, sizeof p->engine);
    memset(p->fm6_at, BB_FM6_BLOCK, sizeof p->fm6_at);
#if BB1
    bb_pads_set_smp(pads_smp);
#else
    bb_inst_set_kits(KITS, kit_apply_to, kit_name_of, kit_family_of);
#endif
    bb_inst_set_kit_was(kit_now_of); memset(p->own_fx, BB_LOCK_KEEP, sizeof p->own_fx);
    bb_inst_set_kinds(engine_kind_of);
    bb_inst_set_mores(engine_mores_of);
}

static float draw(bb_pads *p)                      /* -1 .. 1, a new one every call */
{
    p->rng ^= p->rng << 13; p->rng ^= p->rng >> 17; p->rng ^= p->rng << 5;
    return (float)(int32_t)p->rng * (1.0f / 2147483648.0f);
}
/* a 0..127 knob as a ratio: 64 is 1, the ends are `low` and `high` */
static float ratio(unsigned value, float low, float high)
{
    float t = ((float)(value > 127 ? 127 : value) - 64.0f) / 64.0f;
    return t < 0 ? fm_powf(low, -t) : fm_powf(high, t);
}
static float lfo_now(const bb_pads *p, unsigned shape)
{
    float x = (float)(p->lfo_phase >> 8) * (1.0f / 16777216.0f);          /* 0 .. 1 through the cycle */
    switch (shape) {
    case BB_SHAPE_SQUARE: return x < 0.5f ? 1.0f : -1.0f;
    case BB_SHAPE_RAMP: return 1.0f - 2.0f * x;
    case BB_SHAPE_RANDOM: return p->lfo_held;
    default: return x < 0.5f ? 4.0f * x - 1.0f : 3.0f - 4.0f * x;
    }
}

static int clampi(int v) { return v < 0 ? 0 : v > 127 ? 127 : v; }
/* Build 126: where the follower stands now: what the hardest recent hit lifted it to, halved every half beat. */
static float follow_now(const bb_pads *p, const bb_inst *m)
{
    if (p->follow <= 0 || !m->tempo) return 0.0f;
    float half = p->rate * 30.0f / (float)m->tempo, f = p->follow * fm_powf(0.5f, (float)(p->clock - p->follow_at) / half);
    return f < 0.001f ? 0.0f : f;
}
/* Build 124: how far a sliding step's pitch has gone, in octaves: from nothing as it is struck to the whole way as
 * the next step is, and there it stays while the sound still rings. */
static float glide_now(const bb_pads *p, unsigned pad)
{
    if (!p->glide_len[pad]) return 0.0f;
    uint32_t gone = p->clock - p->started[pad];
    return gone >= p->glide_len[pad] ? p->glide_oct[pad] : p->glide_oct[pad] * (float)gone / (float)p->glide_len[pad];
}
/* Build 131: PUMP. A bass drum's hit presses every other sound down and lets it back: held down as long as GOOD
 * says (0 .. 120 ms), then back over REAL (30 ms .. 0.6 s), easing in. PUMP is how far (full: to a tenth), a harder
 * bass drum pressing further; IT is this sound's share. Driven by the hits themselves, not by listening, so it is
 * exact and costs a few sums a piece. 1: not pressed. A bass drum never is. With PUMP at 0 nothing here is reached. */
static unsigned engine_kind_of(unsigned engine);
static float pump_now(const bb_pads *p, const bb_inst *m, unsigned pad, float *envelope)
{
    if (!m->pump[0] || p->pump <= 0.0f || !m->pump_it[pad]) return 1.0f;
    if (m->pad[pad].engine < ENGINES && engine_kind_of(m->pad[pad].engine) == BB_KIND_KICK) return 1.0f;
    /* Every sounding lane in one render sees the same clock and global PUMP settings.
     * Share only that envelope, lazily: kicks/IT0 still skip it, hits use a fresh
     * evaluation, and nothing is cached across renders or knob/trigger changes. */
    float e = envelope ? *envelope : -1.0f;
    if (e < 0.0f) {
        float since = (float)(p->clock - p->pump_at), held = (float)m->pump[2] * (0.120f / 127.0f) * p->rate;
#ifdef BB_FX_FRAME_CLOCK
        /* The kick takes effect at once. Sample the release on the
         * engine grid even if the host cuts a slice short. */
        unsigned offset = p->clock & 63u;
        since = p->clock - p->pump_at < offset ? 0.0f : (float)(p->clock - p->pump_at - offset);
#endif
        float back = 0.030f * fm_powf(20.0f, (float)m->pump[1] * (1.0f / 127.0f)) * p->rate;
        if (since < held) e = 1.0f;
        else if (since < held + back) { e = 1.0f - (since - held) / back; e *= e; }
        else e = 0.0f;
        if (envelope) *envelope = e;
    }
    if (e == 0.0f) return 1.0f;
    return 1.0f - 0.9f * (float)m->pump[0] * (1.0f / 127.0f) * (float)m->pump_it[pad] * (1.0f / 127.0f) * p->pump * e;
}
/* where the LFO has this sound now, if it is sent to PITCH or LEVEL; and where a slide has its pitch */
static void moved_with_pump(bb_pads *p, const bb_inst *m, unsigned pad, float *envelope)
{
    const bb_pad *s = &m->pad[pad];
    const float press = pump_now(p, m, pad, envelope);
    if (press != 1.0f || (p->pumped >> pad & 1u)) {            /* pressed, or just let go: this piece's level says so */
        p->pumped = press != 1.0f ? p->pumped | 1u << pad : p->pumped & ~(1u << pad);
        const float slid = glide_now(p, pad);
        float a = s->lfo_amount ? lfo_now(p, m->lfo_shape) * (float)s->lfo_amount * (1.0f / 127.0f) : 0.0f;
        float level = s->lfo_to == BB_LFO_LEVEL ? 1.0f + a * 0.8f : 1.0f;
        if (level < 0.0f) level = 0.0f;
        if (p->fm6_active[pad])
            bb_fm6_modulate(&p->fm6[pad], (s->lfo_to == BB_LFO_PITCH ? (int32_t)(a * 96.0f) : 0) + (p->glide_len[pad] ? (int32_t)(slid * 192.0f) : 0),
                            s->lfo_to == BB_LFO_EMPHASIS ? (int32_t)(a * 64.0f * (float)(1 << 18)) : 0, level * press);
        else bb_circuit_mod(&p->circuit, pad, fm_powf(2.0f, (s->lfo_to == BB_LFO_PITCH ? a * 0.5f : 0.0f) + slid), level * press);
        return;
    }
    if (p->fm6_active[pad]) {
        float amount = (float)s->lfo_amount * (1.0f / 127.0f);
        float a = lfo_now(p, m->lfo_shape) * amount;
        int32_t pitch16 = (s->lfo_to == BB_LFO_PITCH ? (int32_t)(a * 96.0f) : 0) + (p->glide_len[pad] ? (int32_t)(glide_now(p, pad) * 192.0f) : 0);
        int32_t emphasis = s->lfo_to == BB_LFO_EMPHASIS ? (int32_t)(a * 64.0f * (float)(1 << 18)) : 0;
        float level = s->lfo_to == BB_LFO_LEVEL ? 1.0f + a * 0.8f : 1.0f;
        if (s->lfo_to == BB_LFO_DECAY && !p->glide_len[pad]) return; /* decay is sampled when the hit starts, as on the circuit engine */
        bb_fm6_modulate(&p->fm6[pad], pitch16, emphasis, level);
        return;
    }
    const float slid = glide_now(p, pad);
    if (!s->lfo_amount || (s->lfo_to != BB_LFO_PITCH && s->lfo_to != BB_LFO_LEVEL)) {
        if (p->glide_len[pad]) bb_circuit_mod(&p->circuit, pad, fm_powf(2.0f, slid), 1.0f);
        return;
    }
    float a = lfo_now(p, m->lfo_shape) * (float)s->lfo_amount * (1.0f / 127.0f);
    if (s->lfo_to == BB_LFO_PITCH) bb_circuit_mod(&p->circuit, pad, fm_powf(2.0f, a * 0.5f + slid), 1.0f);
    else bb_circuit_mod(&p->circuit, pad, p->glide_len[pad] ? fm_powf(2.0f, slid) : 1.0f, 1.0f + a * 0.8f < 0 ? 0.0f : 1.0f + a * 0.8f);
}

/* A hit may itself have changed the kick's trigger: never reuse a render's envelope here. */
static void moved(bb_pads *p, const bb_inst *m, unsigned pad) { moved_with_pump(p, m, pad, 0); }

/* How much of a sounding voice goes to each effect: the hit's own share where its step has one, else its sound's. */
static void sends(bb_pads *p, const bb_inst *m, unsigned pad)
{
    float a[BB_FX];
    if (!p->fx) return;
    for (unsigned f = 0; f < BB_FX; f++) a[f] = (float)(p->own_fx[pad][f] != BB_LOCK_KEEP ? p->own_fx[pad][f] : m->fx[pad][f]) * (1.0f / 127.0f);
    bb_circuit_fx(&p->circuit, pad, a[BB_FX_DELAY], a[BB_FX_SPRING], a[BB_FX_DIST], a[BB_FX_PHASE]);
}

static int pad_sounding(const bb_pads *p, unsigned pad)
{
    return p->fm6_active[pad] ? (!bb_fm6_done(&p->fm6[pad]) || p->fm6_at[pad] < BB_FM6_BLOCK)
                              : bb_circuit_sounding(&p->circuit, pad);
}

static void pad_cut(bb_pads *p, unsigned pad, float release_ms)
{
    if (p->fm6_active[pad]) bb_fm6_note_off(&p->fm6[pad]);
    else bb_circuit_cut(&p->circuit, pad, release_ms);
}
/* Build 94: when the processor is short of time (busy), an FM voice given up does not ring on through its release (it
 * would go on costing what it cost): it fades over 64 samples, so as not to click, and stops. */
enum { FM6_FADE = 64, FM6_BUSY_WEIGHT = 3 };
static void pad_cut_now(bb_pads *p, unsigned pad, float release_ms)
{
    if (p->fm6_active[pad]) { if (!p->fm6_fade[pad]) p->fm6_fade[pad] = FM6_FADE; }
    else bb_circuit_cut(&p->circuit, pad, release_ms);
}
/* what a sound counts for against the guard's limit: an FM voice costs several circuit voices (Codex, 1 December: three
 * DX7 voices took a block past its period on one core); one fading out counts for nothing */
static unsigned pad_weight(const bb_pads *p, unsigned pad, int busy)
{
    /* Build 118: a circuit voice already let go (4 ms of fade) counts for nothing either. Counted, every further hit
     * on the same step saw one sound too many again and gave up another: eleven hits on a step with six allowed left
     * one sounding. */
    if (!p->fm6_active[pad]) return p->circuit.voice[pad].gate < 1.0f ? 0u : 1u;
    if (p->fm6_fade[pad]) return 0u;
    return busy ? FM6_BUSY_WEIGHT : 1u;
}

void bb_pads_hit(bb_pads *p, const bb_inst *m, const bb_hit *h)
{
    unsigned pad = h->lane;
    if (pad >= BB_PADS) return;
    const bb_pad *s = &m->pad[pad];
#if BB1
    if (SMP_KIT(m) != ~0u && pad != BB_LANES - 1) {
        unsigned hit = bb_inst_hit_velocity(m, h);
        float force = h->accent ? 1.0f : hit ? (float)hit * (1.0f / 127.0f) : h->strike == BB_STRIKE_GHOST ? 0.3f : h->strike == BB_STRIKE_SOFT ? 0.55f : 0.8f;
        float level = (float)s->volume * (1.0f / 100.0f) * (float)m->volume * (1.0f / 100.0f) * force;
        if (bb_smp_play(pads_smp, SMP_KIT(m), pad, level, ratio(bb_inst_hit_pitch(m, h), 0.5f, 2.0f))) {
            unsigned decay = bb_inst_hit_param(m, h, BB_PARAM_DECAY);       /* 127: its own length; below, 3 s down to 30 ms */
            if (decay < 127u) bb_smp_shorten(pads_smp, 0.03f * fm_powf(100.0f, (float)decay * (1.0f / 126.0f)));
            p->started[pad] = p->clock; return;
        }
    }
#endif
    const bb_engine *e = bb_engine_at(s->engine);
    if (p->engine[pad] != s->engine) {
        bb_circuit_assign(&p->circuit, pad, e->patch, e->metal_hz);
        p->fm6_at[pad] = BB_FM6_BLOCK;
        p->fm6_active[pad] = (uint8_t)(e->fm_patch != 0);
        p->engine[pad] = s->engine;
    }

    /* polyphony: if this hit would make one sound too many, the one that has rung longest is let go.
     * Build 119 (Joe, 10 December): among sounds struck at the same instant the one furthest along the black keys
     * goes first (ride, cymbal, toms) and the kick last; if that is this hit, it is the one not played. */
#define PAD_RANK(v) (bb_pad_sound(v) < 0 ? (unsigned)BB_SOUNDS : (unsigned)bb_pad_sound(v))
#define PAD_SOONER(v) (oldest == BB_PADS || p->clock - p->started[v] > age || \
                       (p->clock - p->started[v] == age && PAD_RANK(v) > PAD_RANK(oldest)))
    unsigned ringing = 0, oldest = BB_PADS; uint32_t age = 0;
    uint32_t cut_this_hit = 0;
    const int busy = p->busy != 0;
    for (unsigned v = 0; v < BB_PADS; v++) {
        if (v == pad || !pad_sounding(p, v)) continue;
        ringing += pad_weight(p, v, busy);
        if (!pad_weight(p, v, busy)) continue;                    /* already fading: not a choice to give up */
        if (PAD_SOONER(v)) { oldest = v; age = p->clock - p->started[v]; }
    }
    unsigned limit = m->polyphony < 1 ? 1u : m->polyphony;
    if (p->busy && p->busy < limit) limit = p->busy;        /* the processor is short of time: fewer sounds at once for now (Build 56) */
    float release_ms = 4.0f;                      /* a sound given up for another goes quickly and without a click */
    const unsigned mine = busy && e->fm_patch ? FM6_BUSY_WEIGHT : 1u;  /* what this hit will count for */
    if (ringing + mine > limit && oldest < BB_PADS && age == 0 && PAD_RANK(pad) > PAD_RANK(oldest)) return;
    while (ringing + mine > limit && oldest < BB_PADS) {
        cut_this_hit |= 1u << oldest;              /* FM6 voices remain sounding during their release tail, but not when busy */
        ringing -= pad_weight(p, oldest, busy);
        if (busy) pad_cut_now(p, oldest, release_ms); else pad_cut(p, oldest, release_ms);
        oldest = BB_PADS; age = 0;
        for (unsigned v = 0; v < BB_PADS && ringing + mine > limit; v++) {
            if (v == pad || (cut_this_hit & (1u << v)) || !pad_sounding(p, v) ||
                (!p->fm6_active[v] && p->circuit.voice[v].gate < 1.0f) || (p->fm6_active[v] && p->fm6_fade[v])) continue;
            if (PAD_SOONER(v)) { oldest = v; age = p->clock - p->started[v]; }
        }
    }
#undef PAD_SOONER
#undef PAD_RANK

    /* Option A for Joe and Will (1 December): at most BB_FM_MAX FM voices sound at once on one core; a new FM voice past
     * it fades the oldest (64 samples) and stops it. 0: no cap (the default until they choose). */
#ifndef BB_FM_MAX
#define BB_FM_MAX 0
#endif
#if BB_FM_MAX > 0
    if (e->fm_patch) {
        for (;;) {
            unsigned fms = 0, old_fm = BB_PADS; uint32_t old_age = 0;
            for (unsigned v = 0; v < BB_PADS; v++) {
                if (v == pad || !p->fm6_active[v] || p->fm6_fade[v] || !pad_sounding(p, v)) continue;
                fms++;
                if (old_fm == BB_PADS || p->clock - p->started[v] > old_age) { old_fm = v; old_age = p->clock - p->started[v]; }
            }
            if (fms < (unsigned)BB_FM_MAX || old_fm == BB_PADS) break;
            p->fm6_fade[old_fm] = FM6_FADE;
        }
    }
#endif

    /* every hit is a little different: the sound's own RANDOM plus the envelope's, drawn afresh each time */
    float wild = ((float)bb_inst_hit_param(m, h, BB_PARAM_RANDOM) + (float)m->env[BB_ENV_RANDOM]) * (1.0f / 127.0f);
    if (wild > 1.5f) wild = 1.5f;
    float k[BB_K_COUNT];
    for (unsigned i = 0; i < BB_K_COUNT; i++) k[i] = 1.0f;
    float pitch = ratio(bb_inst_hit_pitch(m, h), 0.5f, 2.0f) * (1.0f + draw(p) * wild * 0.12f);
    if (m->tuned) { int cents = bb_inst_hit_cents(m, h); if (cents) pitch *= fm_powf(2.0f, (float)cents * (1.0f / 1200.0f)); }   /* Build 155 */
    float decay = ratio(bb_inst_hit_param(m, h, BB_PARAM_DECAY), 0.05f, 3.0f) * ratio(m->env[BB_ENV_DECAY], 0.3f, 3.0f) * (1.0f + draw(p) * wild * 0.3f);
    if (m->env[BB_ENV_RELEASE] > 64) decay *= ratio(m->env[BB_ENV_RELEASE], 1.0f, 3.0f);       /* RELEASE above its middle: it rings on longer */
    float fm6_lfo_decay = 1.0f;
    /* RANDOM moves everything a player can set on a sound (Will, 25 November): pitch, decay, and the fourth knob too,
     * by up to a third of that knob's travel either way at full, and never past its ends */
    float emph = ratio(bb_inst_hit_param(m, h, BB_PARAM_EMPHASIS), e->low, e->high);
    if (wild > 0) { float d = draw(p) * wild * 0.33f; emph *= fm_powf(d < 0 ? 1.0f / e->low : e->high, d < 0 ? -d : d); if (emph < e->low) emph = e->low; else if (emph > e->high) emph = e->high; }
    float level = (float)s->volume * (1.0f / 100.0f) * (float)m->volume * (1.0f / 100.0f) * (1.0f + draw(p) * wild * 0.25f);
    unsigned struck = bb_inst_hit_velocity(m, h);                 /* a MIDI note plays as hard as it was struck; every other hit as before */
    if (struck) level *= (float)struck * (1.0f / 127.0f);
    /* Build 124: a step that slides: over the steps to the lane's next hit, the pitch goes from this step's to that one's */
    p->glide_len[pad] = 0; p->glide_oct[pad] = 0.0f;
    if (h->slide && m->tempo) {
        unsigned from = bb_inst_hit_pitch(m, h), to = bb_inst_slide_pitch(m, h);
        if (from > 127) from = 127;
        if (to > 127) to = 127;
        if (to != from) {
            unsigned ticks = (unsigned)h->slide * (pad < BB_LANES && m->pattern.lane[pad].rate ? m->pattern.lane[pad].rate : (unsigned)BB_STEP_TICKS);
            p->glide_len[pad] = (uint32_t)((float)ticks * p->rate * 60.0f / ((float)m->tempo * 96.0f));
            if (p->glide_len[pad]) p->glide_oct[pad] = ((float)to - (float)from) * (1.0f / 64.0f);
        }
    }
    uint8_t more_at[BB_MORE]; memcpy(more_at, s->more, sizeof more_at);   /* where each MORE stands for this hit */
    /* The one LFO, in this sound's amount, to this sound's choice. PITCH and LEVEL keep moving while the sound
     * rings (bb_pads_render); DECAY and the emphasis are how it is struck, so they take the LFO as the hit starts. */
    if (s->lfo_amount) {
        float a = lfo_now(p, m->lfo_shape) * (float)s->lfo_amount * (1.0f / 127.0f);
        if (s->lfo_to == BB_LFO_DECAY) {
            float scale = fm_powf(2.0f, a);
            decay *= scale;
            fm6_lfo_decay = scale;
        }
        else if (s->lfo_to == BB_LFO_EMPHASIS) emph *= fm_powf(a < 0 ? 1.0f / e->low : e->high, a < 0 ? -a : a);
        else if (s->lfo_to >= BB_LFO_MORE && s->lfo_to < BB_LFO_ALL) {
            /* Build 120: to one of the sound's MORE. The control stands where the LFO is as the hit starts, up to its
             * whole travel either way at full amount from the middle, and never past its ends. */
            int at = (int)s->more[s->lfo_to - BB_LFO_MORE] + (int)(a * 64.0f);
            more_at[s->lfo_to - BB_LFO_MORE] = (uint8_t)(at < 0 ? 0 : at > 127 ? 127 : at);
        }
    }
    /* Build 126: FOLLOW. Where the follower stands as this hit starts (before this hit lifts it), in this sound's
     * amount, to this sound's choice. Every destination is how the hit is struck. */
    int follow_pitch = 0, follow_emph = 0; float follow_level = 1.0f;
    {
        float f = follow_now(p, m);
        if (s->follow_amount && f > 0) {
            float a = f * (float)s->follow_amount * (1.0f / 63.0f);
            if (s->follow_to == BB_LFO_PITCH) { pitch *= fm_powf(2.0f, a * 0.5f); follow_pitch = (int)(a * 32.0f); }
            else if (s->follow_to == BB_LFO_DECAY) { float scale = fm_powf(2.0f, a); decay *= scale; fm6_lfo_decay *= scale; }
            else if (s->follow_to == BB_LFO_EMPHASIS) { emph *= fm_powf(a < 0 ? 1.0f / e->low : e->high, a < 0 ? -a : a); follow_emph = (int)(a * 64.0f); }
            else if (s->follow_to == BB_LFO_LEVEL) { follow_level = 1.0f + a * 0.8f; level *= follow_level; }
            else if (s->follow_to < BB_LFO_ALL) {
                int at = (int)more_at[s->follow_to - BB_LFO_MORE] + (int)(a * 64.0f);
                more_at[s->follow_to - BB_LFO_MORE] = (uint8_t)(at < 0 ? 0 : at > 127 ? 127 : at);
            }
        }
        float hard = h->accent ? 1.0f : struck ? (float)struck * (0.8f / 127.0f) : h->strike == BB_STRIKE_GHOST ? 0.15f : h->strike == BB_STRIKE_SOFT ? 0.3f : 0.5f;
        if (hard > f) { p->follow = hard; p->follow_at = p->clock; }
        /* Build 131: a bass drum that sounds presses the rest (PUMP): as hard as it was struck */
        if (m->pump[0] && s->engine < ENGINES && engine_kind_of(s->engine) == BB_KIND_KICK) { p->pump = 0.5f + hard * 0.5f; p->pump_at = p->clock; }
    }
    if (level < 0) level = 0;
    k[BB_K_TUNE] = pitch; k[BB_K_DECAY] = decay; k[e->emphasis] *= emph; k[BB_K_LEVEL] = level;
    for (unsigned i = 0; i < BB_MORE; i++) {                      /* MORE (Build 111): the model's further controls, as the editor set them */
        unsigned mv; float lo, hi;
        if (more_at[i] != 64 && !e->fm_patch && bb_engine_more(s->engine, i, &mv, &lo, &hi, 0)) k[mv] *= ratio(more_at[i], lo, hi);
    }
    /* How hard it is struck changes the sound, not only its level. A played or sequenced hit is the patch as
     * written; an accent strikes harder: a sharper front, a deeper drop, a brighter tone; a MIDI note below
     * full velocity is rounder, darker and lands more slowly, the softer the more so. RANDOM moves the force a little hit by hit. */
    float force = h->accent ? 1.33f : struck ? (float)struck * (1.0f / 127.0f) : 1.0f;
    force *= 1.0f + draw(p) * wild * 0.2f;
    if (force < 0.2f) force = 0.2f; else if (force > 1.4f) force = 1.4f;
    if (force != 1.0f) {
        float half = fm_powf(force, 0.5f);
        k[BB_K_ATTACK] *= force * half; k[BB_K_SWEEP] *= half; k[BB_K_TONE] *= half; k[BB_K_FM] *= force; k[BB_K_SOFT] /= force * force; k[BB_K_DRIVE] *= force * force; k[BB_K_FORCE] = force;
    }
    if (h->accent) k[BB_K_DECAY] *= 1.1f;
    /* ENV ATTACK softens the strike itself as well as fading the sound in: less click, a slower landing */
    if (m->env[BB_ENV_ATTACK]) { float a = 1.0f + (float)m->env[BB_ENV_ATTACK] * (3.0f / 127.0f); k[BB_K_ATTACK] /= a; k[BB_K_SOFT] *= a; }
    bb_circuit_pan(&p->circuit, pad, e->pan);
    for (unsigned f = 0; f < BB_FX; f++) p->own_fx[pad][f] = (uint8_t)bb_lock_fx(h->lock, f);        /* a step's own share of each effect lasts as long as its hit sounds */
    sends(p, m, pad);
    if (e->fm_patch) {
        uint8_t patch[BB_FM6_PATCH_BYTES], params[4];
        bb_fm6_patch_unpack(e->fm_patch, patch);
        for (unsigned i = 0; i < BB_MORE; i++) {                  /* MORE for an FM sound (Build 117); all at 64, the patch as written */
            unsigned mv;
            if (more_at[i] != 64 && bb_engine_more(s->engine, i, &mv, 0, 0, 0)) bb_fm6_patch_more(patch, mv - BB_K_COUNT, more_at[i]);
        }
        params[0] = (uint8_t)clampi((int)bb_inst_hit_pitch(m, h) + follow_pitch);
        params[1] = (uint8_t)bb_inst_hit_param(m, h, BB_PARAM_DECAY);
        params[2] = (uint8_t)clampi((int)bb_inst_hit_param(m, h, BB_PARAM_EMPHASIS) + follow_emph);
        unsigned random = bb_inst_hit_param(m, h, BB_PARAM_RANDOM) + m->env[BB_ENV_RANDOM];
        params[3] = (uint8_t)(random > 127u ? 127u : random);
        float decay_scale = ratio(m->env[BB_ENV_DECAY], 0.3f, 3.0f);
        if (m->env[BB_ENV_RELEASE] > 64) decay_scale *= ratio(m->env[BB_ENV_RELEASE], 1.0f, 3.0f);
        decay_scale *= fm6_lfo_decay;
        unsigned velocity = h->accent ? 127u : struck ? struck : 100u;
        int bank = fm6_bank_index(e->fm_patch);          /* a bank voice is struck at the note it was written at */
        p->fm6_fade[pad] = 0;                     /* a new hit: no fade left over from the guard */
        bb_fm6_drum_hit_scaled(&p->fm6[pad], patch, bank < 0 ? 36u : BB_FM6_DRUM_ROOT[bank], velocity, params, &p->fm6_rng[pad], decay_scale);
        if (bank >= 0) bb_fm6_set_emphasis_map(&p->fm6[pad], BB_FM6_DRUM_EMPH[bank]);   /* and says what EMPHASIS moves in it */
        p->fm6_at[pad] = BB_FM6_BLOCK;
        p->fm6_level[pad] = (float)s->volume * (1.0f / 100.0f) * (float)m->volume * (1.0f / 100.0f)
                            * (1.0f + draw(p) * wild * 0.25f) * follow_level;
        p->fm6_age[pad] = 0;
        p->fm6_attack_frames[pad] = (uint32_t)((float)m->env[BB_ENV_ATTACK] * 0.0004f * p->rate);
        p->fm6_dist_z[pad] = p->fm6_dist_z2[pad] = p->fm6_dist_env[pad] = 0.0f;
        p->hold[pad] = m->env[BB_ENV_RELEASE] >= 64 ? 0u : (uint32_t)(0.030f * p->rate);
        /* the bank's voices are written to be held and fall silent by themselves; one (the clap) asks for a short key */
        bb_fm6_set_gate_samples(&p->fm6[pad], p->hold[pad] ? p->hold[pad] : bank >= 0 && BB_FM6_DRUM_GATE[bank] ? BB_FM6_DRUM_GATE[bank] : BB_FM6_GATE_FOREVER);
        p->started[pad] = p->clock;
        moved(p, m, pad);
        return;
    }
    bb_circuit_hit_with(&p->circuit, pad, h->accent ? 1.0f : 0.8f, k, (float)m->env[BB_ENV_ATTACK] * 0.4f);   /* attack 0 .. 51 ms */
    p->started[pad] = p->clock;
    /* RELEASE, on every sound: full up it rings as struck; below that it is held 30 ms and then let go over 5 ms .. 2 s */
    p->hold[pad] = m->env[BB_ENV_RELEASE] >= 64 ? 0u : (uint32_t)(0.030f * p->rate);       /* at its middle and above nothing is cut short */
    moved(p, m, pad);
}

/* The output stage: what makes it the Big Beat rather than a clean sum of circuits. Three things in a row, the
 * way a break was treated on the way to tape:
 *   PUNCH, part one: the front of every hit is pushed forward (a fast follower against a slow one);
 *   PUNCH, part two: the whole kit is squeezed together, slowly enough that the fronts get through, and brought back up;
 *   DRIVE: into a soft, slightly lopsided clip, so loud hits thicken and grow harmonics instead of just getting louder.
 * It cannot leave +-1, so nothing downstream clips hard. With both at 0 it does nothing. */
enum { BB_PADS_BLOCK = 64 };
/* A float's bits, for the last-defence check on what leaves the instrument. A union and not memcpy: the board is
 * built with -fno-builtin, where memcpy of four bytes is a real call into a byte loop, twice a frame (the firmware
 * audit, 7 December 2026). The same bits either way. */
static inline uint32_t bits_of(float f) { union { float f; uint32_t u; } v; v.f = f; return v.u; }
static float soft(float x)                         /* an odd curve that is straight near 0 and flat by +-3 */
{
    if (x > 3.0f) return 1.0f;
    if (x < -3.0f) return -1.0f;
    return bb_soft(x);
}
static void out_rates(bb_pads *p)
{
    p->out_k[0] = 1.0f - 1.0f / (0.004f * p->rate); p->out_k[1] = 1.0f / (0.030f * p->rate); p->out_k[2] = 1.0f - 1.0f / (0.120f * p->rate);
    p->out_k[3] = 1.0f / (0.012f * p->rate); p->out_k[4] = 1.0f - 1.0f / (0.180f * p->rate);
}
#if BB1
/* One gain for the stereo pair. The wet knee starts at 0.5 and approaches
 * 0.75. Ordinary dry material at unity bypasses all gain arithmetic.
 * Instant attack, roughly 45 ms release at 44.1 kHz, no lookahead. */
static inline void studio_sum(bb_pads *p, float *l, float *r, float wl, float wr)
{
    float a = wl < 0 ? -wl : wl, b = wr < 0 ? -wr : wr;
    float wet = a > b ? a : b;
    if (wet > 0.5f) {
        float over = wet - 0.5f;
        float scale = (0.5f + over / (1.0f + 4.0f * over)) / wet;
        wl *= scale; wr *= scale;
    }
    float x = *l + wl, y = *r + wr;
    a = x < 0 ? -x : x; b = y < 0 ? -y : y;
    float peak = a > b ? a : b;
    float cut = p->bus_reduction * 0.9995f;
    if (cut < 0.00001f) cut = 0;
    if (peak >= 1.0f) {
        float need = 1.0f - 0.995f / peak;
        if (need > cut) cut = need;
    }
    p->bus_reduction = cut;
    if (cut) { x *= 1.0f - cut; y *= 1.0f - cut; }
    *l = x; *r = y;
}
#endif
static void output_run(bb_pads *p, float punch, float drive, float *l, float *r, unsigned n)
{
    /* the followers' rates depend on the sample rate alone: worked out once (out_rates), not at every call, which a
     * knob being turned makes 32 times a block (Codex, 2 December). The same expressions, so the same samples. */
    const float fast_fall = p->out_k[0], slow_rise = p->out_k[1], slow_fall = p->out_k[2], comp_rise = p->out_k[3], comp_fall = p->out_k[4];
    const float knee = 0.18f, ratio = 1.0f + 5.0f * punch;                /* up to 6:1 above the knee */
    float makeup = 1.0f + 1.6f * punch, pre = 1.0f + 5.0f * drive * drive, post = 1.0f / soft(pre * 0.9f) * 0.9f;
    if (post > 1.0f) post = 1.0f;
    /* Build 95: the followers and the offsets in locals through the block (the writes to l and r could not be told
     * apart from them, so they went through memory every sample); the same arithmetic, the same order */
    float out_fast = p->out_fast, out_slow = p->out_slow, out_comp = p->out_comp, out_dc_l = p->out_dc_l, out_dc_r = p->out_dc_r;
    for (unsigned i = 0; i < n; i++) {
        float a = l[i] < 0 ? -l[i] : l[i], b = r[i] < 0 ? -r[i] : r[i], level = a > b ? a : b;
        out_fast = level > out_fast ? level : out_fast * fast_fall;
        out_slow = level > out_slow ? out_slow + (level - out_slow) * slow_rise : out_slow * slow_fall;
        float front = (out_fast - out_slow) / (out_slow + 0.08f);       /* large only as a hit starts */
        float g = 1.0f + punch * 1.5f * (front > 2.0f ? 2.0f : front < 0 ? 0.0f : front);
        out_comp = level > out_comp ? out_comp + (level - out_comp) * comp_rise : out_comp * comp_fall;
        if (out_comp > knee) g *= (knee + (out_comp - knee) / ratio) / out_comp;
        g *= makeup * pre;
        float x = l[i] * g, y = r[i] * g;
        x = soft(x + 0.12f * drive * x * x); y = soft(y + 0.12f * drive * y * y);  /* the lopsided part adds the octave */
        out_dc_l += (x - out_dc_l) * 0.0005f; out_dc_r += (y - out_dc_r) * 0.0005f;   /* and its offset is taken off */
        x = (x - out_dc_l) * post; y = (y - out_dc_r) * post;
#if BB1 || defined(BB_LINKED_OUT)
        l[i] = x; r[i] = y; /* preserve overs until both channels and returns are together */
#else
        l[i] = x > 1.0f ? 1.0f : x < -1.0f ? -1.0f : x; r[i] = y > 1.0f ? 1.0f : y < -1.0f ? -1.0f : y;
#endif
    }
    /* Left with nothing coming in, the followers and the offsets fall through the smallest floats ("denormals"),
     * which some processors take many times longer over: on a computer the stopped instrument cost two and a half
     * times what it should from four seconds after the last sound (26 December 2026). As voice/bb_fx.c does: set
     * to nothing at the end of a block once under 1e-20, 400 dB down. */
    if (out_fast < 1e-20f) out_fast = 0.0f;
    if (out_slow < 1e-20f) out_slow = 0.0f;
    if (out_comp < 1e-20f) out_comp = 0.0f;
    if (out_dc_l < 1e-20f && out_dc_l > -1e-20f) out_dc_l = 0.0f;
    if (out_dc_r < 1e-20f && out_dc_r > -1e-20f) out_dc_r = 0.0f;
    p->out_fast = out_fast; p->out_slow = out_slow; p->out_comp = out_comp; p->out_dc_l = out_dc_l; p->out_dc_r = out_dc_r;
}

/* DRIVE and PUNCH. A knob left alone gives the samples it always gave. A knob being turned is followed over about
 * 8 ms in pieces of eight samples, where it used to jump at a block's edge (a click on a sustained sound: X0X 1.3,
 * shared foundation F06). With both at nothing the stage is not run at all, and its curve is not straight even at
 * the least DRIVE, so on the way in and out (below one step of the knob, which only happens in motion) the stage
 * is faded against the untouched sound. */
static void output_stage(bb_pads *p, const bb_inst *m, float *l, float *r, unsigned n)
{
    const float to_drive = (float)m->drive * (1.0f / 127.0f), to_punch = (float)m->punch * (1.0f / 127.0f);
    if (!p->out_set) { p->out_drive = to_drive; p->out_punch = to_punch; p->out_set = 1; out_rates(p); }
    if (p->out_drive == to_drive && p->out_punch == to_punch) {
        if (m->drive || m->punch) output_run(p, to_punch, to_drive, l, r, n);
        return;
    }
    const float follow = 8.0f / (0.008f * p->rate), near = 1.0f / (127.0f * 64.0f);
#ifdef BB_FX_FRAME_CLOCK
    /* Preserve the eight-sample smoothing interval over partial calls. */
    unsigned k;
    for (unsigned at = 0; at < n; at += k) {
        unsigned offset = (p->clock + at) & 7u;
        k = n - at > 8u - offset ? 8u - offset : n - at;
        if (!offset) {
            float d = to_drive - p->out_drive, q = to_punch - p->out_punch;
            p->out_drive = d < near && d > -near ? to_drive : p->out_drive + d * follow;
            p->out_punch = q < near && q > -near ? to_punch : p->out_punch + q * follow;
        }
#else
    for (unsigned at = 0; at < n; at += 8u) {
        unsigned k = n - at > 8u ? 8u : n - at;
        float d = to_drive - p->out_drive, q = to_punch - p->out_punch;
        p->out_drive = d < near && d > -near ? to_drive : p->out_drive + d * follow;
        p->out_punch = q < near && q > -near ? to_punch : p->out_punch + q * follow;
#endif
        float in = (p->out_drive + p->out_punch) * 127.0f;              /* 1 from one step of either knob */
        if (in >= 1.0f) { output_run(p, p->out_punch, p->out_drive, l + at, r + at, k); continue; }
        float dl[8], dr[8];
        for (unsigned i = 0; i < k; i++) { dl[i] = l[at + i]; dr[i] = r[at + i]; }
        if (in > 0.0f) output_run(p, p->out_punch, p->out_drive, l + at, r + at, k);
        for (unsigned i = 0; i < k; i++) { l[at + i] = dl[i] + (l[at + i] - dl[i]) * in; r[at + i] = dr[i] + (r[at + i] - dr[i]) * in; }
    }
}

void bb_pads_set_fx(bb_pads *p, bb_fx *fx) { p->fx = fx; if (fx) bb_fx_init(fx, p->rate); }

static void fm6_render_mix(bb_pads *p, unsigned pad, float *left, float *right,
                           float *phase_l, float *phase_r, float *delay, float *spring, unsigned frames, float *stem, int slot)
{
    if (!p->fm6_active[pad]) return;
    /* Build 93: what each sample reads is taken into locals once and written back at the end. The writes to the output
     * could not be told apart from the voice's own fields, so they were fetched again every sample. The arithmetic is
     * the same, in the same order: the output is the same to the bit. */
    const bb_circuit_voice *cv = &p->circuit.voice[pad];
    const bb_circuit *c = &p->circuit;
    const float level = p->fm6_level[pad], dist_mix = cv->dist_mix, fx_phase = cv->fx_phase, fx_delay = cv->fx_delay,
                fx_spring = cv->fx_spring, pan_l = cv->pan_l, pan_r = cv->pan_r;
    const uint32_t attack = p->fm6_attack_frames[pad];
    uint32_t age = p->fm6_age[pad];
    unsigned at = p->fm6_at[pad];
    float dist_z = p->fm6_dist_z[pad], dist_env = p->fm6_dist_env[pad], dist_z2 = p->fm6_dist_z2[pad];
    int32_t *block = p->fm6_block[pad];
    for (unsigned i = 0; i < frames; i++) {
        if (at >= BB_FM6_BLOCK) {
            if (bb_fm6_done(&p->fm6[pad])) break;
            (void)bb_fm6_render(&p->fm6[pad], block);
            at = 0;
        }
        float x = (float)block[at++] * (1.0f / 32768.0f) * level;
        if (attack && age < attack)
            x *= (float)age / (float)attack;
        age++;
        if (p->fm6_fade[pad]) {                   /* Build 94: the guard's quick fade, then silence */
            x *= (float)p->fm6_fade[pad] * (1.0f / (float)FM6_FADE);
            if (!--p->fm6_fade[pad]) { bb_fm6_stop(&p->fm6[pad]); at = BB_FM6_BLOCK; }
        }

#ifdef BB_STEMS
        if (stem) stem[i] += (x * pan_l + x * pan_r) * 0.70710678f;
#else
        (void)stem; (void)slot;
#endif
        if (dist_mix > 0.0f) {
            float d = x * c->dist_gain;
            d += c->dist_lop * d * d;
            if (d > 3.0f) d = 3.0f; else if (d < -3.0f) d = -3.0f;
            d = bb_soft(d) * c->dist_back;
            dist_z += c->dist_k * (d - dist_z);
            if (c->dist_squash > 0.01f) {
                float size = dist_z < 0.0f ? -dist_z : dist_z;
                if (size > dist_env) dist_env = size;
                else dist_env += c->dist_let_go * (size - dist_env);
                dist_z2 = dist_z * (1.0f + 2.5f * c->dist_squash)
                    / (1.0f + 6.0f * c->dist_squash * dist_env);
            } else dist_z2 = dist_z;
            x += (dist_z2 - x) * dist_mix;
        }

        if (phase_l && fx_phase > 0.0f) {
            float ph = x * fx_phase;
            phase_l[i] += ph * pan_l; phase_r[i] += ph * pan_r;
            x -= ph;
        }
#ifdef BB_STEMS
        /* A private FM slot keeps one unscaled send and the pre-effects tap.
         * Core 0 applies both send gains after the worker has finished. */
        if (slot) delay[i] = x;
        else
#endif
        {
            if (delay) delay[i] += x * fx_delay;
            if (spring) spring[i] += x * fx_spring;
        }
        left[i] += x * pan_l; right[i] += x * pan_r;
    }
    p->fm6_at[pad] = (uint8_t)at; p->fm6_age[pad] = age;
    p->fm6_dist_z[pad] = dist_z; p->fm6_dist_env[pad] = dist_env; p->fm6_dist_z2[pad] = dist_z2;
}

#ifdef BB_STEMS
float bb_stems[BB_STEM_GROUPS][BB_STEMS_FRAMES];
unsigned bb_stems_pos;
unsigned char bb_stems_on;
static float *stem_at[BB_PADS];
/* before a piece of n frames: where each sound's own channel is for this piece (nowhere past the block's end) */
static void stems_piece(const bb_inst *m, unsigned n)
{
    int room = bb_stems_on && bb_stems_pos + n <= BB_STEMS_FRAMES;
    for (unsigned v = 0; v < BB_CIRCUIT_VOICES; v++) {
        unsigned g = 3;
#ifdef BB_STEMS_EACH
        _Static_assert(BB_STEM_GROUPS == BB_CIRCUIT_VOICES, "a channel a sound");
        g = v; (void)m;
        if (0) {
#else
        if (v < BB_PADS && m->pad[v].engine < ENGINES) {
#endif
            unsigned kind = engine_kind_of(m->pad[v].engine);
            g = kind == BB_KIND_KICK ? 0u : kind == BB_KIND_SNARE || kind == BB_KIND_CLAP || kind == BB_KIND_RIM ? 1u
              : kind == BB_KIND_OPEN_HAT || kind == BB_KIND_CLOSED_HAT || kind == BB_KIND_CYMBAL ? 2u : 3u;
        }
        bb_circuit_stem[v] = room ? bb_stems[g] + bb_stems_pos : 0;
        if (v < BB_PADS) stem_at[v] = bb_circuit_stem[v];
    }
}
#define STEMS_PIECE(m, n) stems_piece(m, n)
#define STEMS_NEXT(n) (bb_stems_pos += (n))
#define STEM_AT(pad) stem_at[pad]
#else
#define STEMS_PIECE(m, n) ((void)0)
#define STEMS_NEXT(n) ((void)0)
#define STEM_AT(pad) 0
#endif
#if BB1
/* BB1's sampled drums, of either machine: into the sum, and each on the recording's channel for what it is, at
 * the level the synthesised drums are kept at (before the kit's lift) */
static void smp_piece(float *l, float *r, unsigned n, float gain)
{
#if defined(BB_STEMS) && !defined(BB_STEMS_EACH)
    if (bb_stems_on && bb_stems_pos + n <= BB_STEMS_FRAMES) {
        float *const own[4] = { bb_stems[0] + bb_stems_pos, bb_stems[1] + bb_stems_pos, bb_stems[2] + bb_stems_pos, bb_stems[3] + bb_stems_pos };
        bb_smp_into_groups(pads_smp, l, r, n, gain, own); return;
    }
#endif
    bb_smp_into(pads_smp, l, r, n, gain);
}
#endif
#define FM6_MIX(p, v, l, r, pl, pr, d, s, n) fm6_render_mix(p, v, l, r, pl, pr, d, s, n, STEM_AT(v), 0)

void bb_pads_render(bb_pads *p, const bb_inst *m, float *left, float *right, unsigned frames)
{
    float pump_envelope = -1.0f;
    for (unsigned v = 0; v < BB_PADS; v++) {
        if (p->fm6_active[v]) {
            if (!pad_sounding(p, v)) continue;
            moved_with_pump(p, m, v, &pump_envelope);
            if (p->hold[v] && (p->hold[v] = p->hold[v] > frames ? p->hold[v] - frames : 0u) == 0u)
                bb_fm6_note_off(&p->fm6[v]);
            continue;
        }
        if (!bb_circuit_sounding(&p->circuit, v)) continue;
        moved_with_pump(p, m, v, &pump_envelope);
        sends(p, m, v);
        if (p->hold[v] && (p->hold[v] = p->hold[v] > frames ? p->hold[v] - frames : 0u) == 0u)
            bb_circuit_cut(&p->circuit, v, 5.0f * fm_powf(400.0f, (float)m->env[BB_ENV_RELEASE] * (1.0f / 63.0f)));
    }
    /* The sounds are summed into their own block so the output stage works on this block alone. */
    float dl[BB_PADS_BLOCK], dr[BB_PADS_BLOCK];
    /* A kit of quiet sounds is lifted before the output stage. The echoes and the spring are taken before that stage
     * and come back after it, so they are brought up by most of what it adds to a hit of ordinary size: they sit
     * the same distance behind the kit whatever DRIVE and PUNCH are. */
    float lift = m->kit < KITS && KIT[m->kit].lift ? fm_powf(10.0f, (float)KIT[m->kit].lift * 0.05f) : 1.0f;
    float back;
    { float punch = (float)m->punch * (1.0f / 127.0f), drive = (float)m->drive * (1.0f / 127.0f);
      back = 0.7f * lift * fm_powf((1.0f + 1.6f * punch) * (1.0f + 5.0f * drive * drive), 0.75f); }
    for (unsigned at = 0; at < frames; at += BB_PADS_BLOCK) {
        unsigned n = frames - at > BB_PADS_BLOCK ? BB_PADS_BLOCK : frames - at;
        for (unsigned i = 0; i < n; i++) dl[i] = dr[i] = 0.0f;
        STEMS_PIECE(m, n);
        if (!p->fx) {
            bb_circuit_render_stereo(&p->circuit, dl, dr, n);
            for (unsigned v = 0; v < BB_PADS; v++) FM6_MIX(p, v, dl, dr, 0, 0, 0, 0, n);
            BASS_PIECE(m, dl, dr, 0, 0, n, lift);
            if (lift != 1.0f) for (unsigned i = 0; i < n; i++) { dl[i] *= lift; dr[i] *= lift; }
            output_stage(p, m, dl, dr, n);
#if BB1
            for (unsigned i = 0; i < n; i++) studio_sum(p, dl + i, dr + i, 0, 0);
#endif
        } else {
            /* With effects: the phased share rejoins the dry sound before the output stage (it is still the drum);
             * the echoes and the spring come back after it, so PUNCH does not pump them and they stay behind the kit. */
            float pl[BB_PADS_BLOCK], pr[BB_PADS_BLOCK], ds[BB_PADS_BLOCK], ss[BB_PADS_BLOCK], wl[BB_PADS_BLOCK], wr[BB_PADS_BLOCK];
            for (unsigned i = 0; i < n; i++) pl[i] = pr[i] = ds[i] = ss[i] = 0.0f;
            bb_circuit_bus bus = {pl, pr, ds, ss};
            bb_circuit_render_buses(&p->circuit, dl, dr, &bus, n);
            for (unsigned v = 0; v < BB_PADS; v++) FM6_MIX(p, v, dl, dr, pl, pr, ds, ss, n);
#if BB_AUDIO_IN
            if (p->ext_dry) for (unsigned i = 0; i < n; i++) {
                float x = p->ext_dry[at + i], y = p->ext_phase[at + i];
                dl[i] += x; dr[i] += x; pl[i] += y; pr[i] += y; ds[i] += p->ext_delay[at + i]; ss[i] += p->ext_spring[at + i];
            }
#endif
            bb_fx_phaser(p->fx, pl, pr, dl, dr, n);
            BASS_PIECE(m, dl, dr, ds, ss, n, lift);
            if (lift != 1.0f) for (unsigned i = 0; i < n; i++) { dl[i] *= lift; dr[i] *= lift; }
            output_stage(p, m, dl, dr, n);
            bb_fx_returns(p->fx, ds, ss, wl, wr, n);
            for (unsigned i = 0; i < n; i++) {
#if BB1
                studio_sum(p, dl + i, dr + i, wl[i] * back, wr[i] * back);
#elif defined(BB_LINKED_OUT)
                /* The host shapes stereo peaks once, after its performance effects. */
                dl[i] += wl[i] * back; dr[i] += wr[i] * back;
#else
                float x = dl[i] + wl[i] * back, y = dr[i] + wr[i] * back;
                dl[i] = x > 1.0f ? 1.0f : x < -1.0f ? -1.0f : x; dr[i] = y > 1.0f ? 1.0f : y < -1.0f ? -1.0f : y;
#endif
            }
        }
        for (unsigned i = 0; i < n; i++) { left[at + i] += dl[i]; right[at + i] += dr[i]; }
        STEMS_NEXT(n);
    }
    p->clock += frames;
    if (p->fx) {
        /* TIME is counted in the tempo (24 parts to the beat); the phaser turns once in 20 s at its slowest, 6 times a second at its fastest */
        const float u = 1.0f / 127.0f;
        bb_fx_settings x = {0.045f * fm_powf(16.0f, (float)m->fx_set[BB_FXSET_TIME] * u),          /* 45 to 720 ms, a tape echo's range: not counted in the tempo */
                            (float)m->fx_set[BB_FXSET_REPEAT] * u, (float)m->fx_more[BB_FXM_DELAY_AGE] * u,
                            (float)m->fx_set[BB_FXSET_SIZE] * u, (float)m->fx_more[BB_FXM_SPRING_DEPTH] * u, (float)m->fx_more[BB_FXM_SPRING_SPACE] * u,
                            0.05f * fm_powf(120.0f, (float)m->fx_set[BB_FXSET_RATE] * u), (float)m->fx_more[BB_FXM_PHASE_DEPTH] * u, (float)m->fx_more[BB_FXM_PHASE_FBK] * u};
        bb_fx_set(p->fx, &x);
        bb_circuit_dist(&p->circuit, (float)m->fx_more[BB_FXM_DIST_CLIP] * u, (float)m->fx_more[BB_FXM_DIST_SAT] * u, (float)m->fx_more[BB_FXM_DIST_AGE] * u);
    }
    /* the LFO runs from 0.1 Hz to about 25 Hz; RANDOM takes a new value each time round */
    float hz = 0.1f * fm_powf(250.0f, (float)m->lfo_rate * (1.0f / 127.0f));
    uint32_t before = p->lfo_phase;
    /* Build 122 (the InfeKt 1.26 audit, I26-01: a float outside an integer's range converted to one). A block longer
     * than one turn of the LFO (a whole second rendered at once: a test, a bounce, a browser's largest buffer) made a
     * number past 2^32 here. The whole turns are taken off first; a block of the unit's size is exactly as before. */
    float turns = hz * (float)frames / p->rate;
    unsigned whole = turns >= 1.0f ? (turns < 65536.0f ? (unsigned)turns : 65536u) : 0u;
    float part = (whole ? turns - (float)whole : turns) * 4294967296.0f;
    p->lfo_phase += part < 4294967040.0f ? (uint32_t)part : 4294967040u;
    if (whole || p->lfo_phase < before) p->lfo_held = draw(p);
    /* The last line of defence. If anything in the chain has stopped being a number (or is far past anything a
     * drum could be), this block is silence and the sound side starts again clean, so one runaway can never be
     * what the output stays stuck on. Bits are looked at, not floats: a compiler may assume floats are finite. */
    unsigned wrong = 0;
    for (unsigned i = 0; i < frames; i++) {
        uint32_t a = bits_of(left[i]), b = bits_of(right[i]);
        if ((a & 0x7F800000u) >= 0x4B000000u || (b & 0x7F800000u) >= 0x4B000000u) wrong = 1;      /* 2^23 and up, infinity, not-a-number */
    }
    if (wrong) {
        /* start the voices and the effects again; the effects are kept (Build 60: before, they were dropped here and
         * stayed silent until the machine was restarted) */
        float rate = p->rate; bb_fx *fx = p->fx;
        memset(left, 0, frames * sizeof left[0]); memset(right, 0, frames * sizeof right[0]);
        bb_pads_init(p, rate); bb_pads_set_fx(p, fx);
    }
}

/* The same block as work two cores can share (voice/bb_split.h). Not compiled unless BB_CORE1 is defined. */
#ifdef BB_CORE1
#include "bb_split.inc"
#endif
