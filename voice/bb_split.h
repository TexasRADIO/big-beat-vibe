/* SPDX-License-Identifier: GPL-3.0-only */
/* Big Beat: one audio block rendered as work that two processor cores can share. Compiled only with BB_CORE1
 * defined; without it nothing here exists and voice/bb_pads.c is what it was (docs/research/CORE1-FM6-PLAN-20261125.md).
 *
 * bb_pads_render does five things to every stretch of a block, one after another: the voices into six buses, the
 * phaser and the output stage on the dry pair, the delay and the room on the two sends, the sum. The dry stage and
 * the returns read the same buses and touch no state in common, so they are two jobs that can run at the same time:
 *
 *   bb_split_begin    once a block
 *   bb_split_voices   once a stretch, where bb_pads_render was called: the voices, the LFO, the sends, into the buses
 *   bb_split_finish   once a block: the returns handed to the other core if there is one, the dry stage here,
 *                     the two waited for and summed into the output
 *
 * With no other core the same two jobs run here one after the other. Either way the output is, sample for sample,
 * what bb_pads_render gives (tests/test_split.c), with one exception: a block in which the last-defence check finds a
 * value that is not a number is silenced whole, where bb_pads_render silences from the stretch it was found in.
 *
 * The other core is two functions, the shape of board/vendor/firmware/hal/fm1_cpu1.h's fm1_cpu1_run and
 * fm1_cpu1_wait: run() hands a job over (1 = taken, 0 = not: do it here); wait() is 0 when it has finished, anything
 * else when it will not (a stall or a fault: the job's state is then not to be trusted and it is never run again on
 * it; that block has no returns, the effects start clean, and the caller should stop offering the other core). */
#ifndef BB_SPLIT_H
#define BB_SPLIT_H
#include "bb_pads.h"

enum { BB_SPLIT_FRAMES = 256, BB_SPLIT_STRETCHES = 32 };

typedef struct {
    int (*run)(void (*job)(uint32_t), uint32_t arg);
    int (*wait)(void);
} bb_split_core;

typedef struct {
    float dry_l[BB_SPLIT_FRAMES], dry_r[BB_SPLIT_FRAMES], phase_l[BB_SPLIT_FRAMES], phase_r[BB_SPLIT_FRAMES];
    float delay[BB_SPLIT_FRAMES], spring[BB_SPLIT_FRAMES], wet_l[BB_SPLIT_FRAMES], wet_r[BB_SPLIT_FRAMES];
    uint16_t stretch[BB_SPLIT_STRETCHES];         /* how the block was cut: the effects work in the same pieces as before */
    unsigned stretches, frames;                   /* in the buses now */
    const bb_inst *m;
    float lift, back; bb_fx_settings set;         /* for this block: the kit's lift, the returns' level, the effects' settings */
    float *left, *right;                          /* where the next finished frames go */
    const bb_split_core *core;
    bb_fx *fx;                                    /* the returns job's own: set as it is handed over */
    uint32_t handed, failed;                      /* jobs the other core took; of those, the ones it did not finish */
    int result;                                   /* this block: the first failure's wait() result, 0 while there is none */
    uint8_t fm_too;                               /* stage 5: the FM voices of each piece go to the other core as well (set after begin) */
} bb_split;

/* The instrument's sound settings (its kit, DRIVE, PUNCH, the effects' settings) must not change between begin and
 * finish. On the board they cannot: the main loop changes them only with interrupts off, and bb_inst_run, the one
 * thing the audio interrupt calls on the instrument between stretches, writes none of them (core/bb_inst.c). */
void bb_split_begin(bb_split *s, const bb_split_core *core, const bb_inst *m, float *left, float *right);
/* Adds nothing to the output yet, unless the buses cannot take this stretch: then what they hold is finished first.
 * A stretch longer than BB_SPLIT_FRAMES goes through bb_pads_render as it always did. */
void bb_split_voices(bb_split *s, bb_pads *p, unsigned frames);
/* Adds what the buses hold to the output. 0, or the other core's wait() result if it has failed at any point since
 * bb_split_begin: the buses can fill and be finished from inside bb_split_voices (more than BB_SPLIT_STRETCHES
 * stretches in a block), and a failure there is kept and reported here, by the block's last bb_split_finish. After a
 * failure the other core is not offered work again in that block; the caller must not offer it in a later one. */
int bb_split_finish(bb_split *s, bb_pads *p);
/* How the sounding FM voices are dealt in each turn: bb_split_c1_share to the other core, then bb_split_c0_share kept
 * here, each 1..4 (out of range: 1). Set between blocks only. Never changes the sound, only which core does the work. */
extern unsigned bb_split_c1_share, bb_split_c0_share;
/* For steering it: with a clock given (the board's timer; both cores read the same one), after each FM job core 1
 * finished, the hook hears, in clock ticks from the hand-over: when this core finished its other work (the circuit
 * voices), when it came to wait, and when core 1 was done (core 1 stamps it); then how many voices each core had and
 * how many FM voices were sounding (those past both cores' slots are rendered here after the wait). Both 0 (as on
 * the computer): none. bb_split_fm1_slots and bb_split_fm0_slots are each core's slots. */
extern uint32_t (*bb_split_clock)(void);
extern void (*const bb_split_fm_job)(uint32_t);   /* the FM job core 1 is handed (the bench tells its hand-overs from the returns') */
extern void (*bb_split_fm_measured)(uint32_t others, uint32_t t0, uint32_t t1, unsigned own, unsigned slots, unsigned sounding);
extern const unsigned bb_split_fm1_slots, bb_split_fm0_slots;
/* Stage 4: bb_pads_render with the FM voices of each piece rendered by the other core while this one renders the
 * circuit voices (voice/bb_split.inc). core may be 0 (the same mix, all here). *failed: 0 to start a block; once a
 * job has failed it holds that wait() result and the other core is not offered work again; also returned. */
int bb_pads_render_fm1(bb_pads *p, const bb_inst *m, float *left, float *right, unsigned frames, const bb_split_core *core, int *failed);
#endif
