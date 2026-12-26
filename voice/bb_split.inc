/* SPDX-License-Identifier: GPL-3.0-only */
/* Big Beat: bb_pads_render as two jobs (voice/bb_split.h). Included at the end of voice/bb_pads.c, and only with
 * BB_CORE1 defined, because it uses that file's own functions (moved, sends, output_stage) and its kit table. Every
 * line that makes sound is bb_pads_render's, in bb_pads_render's order within each of the two jobs. */
#include "bb_split.h"

#if BB1 && defined(BB_BASS_CORE1)
#define BASS_JOB_ARG(x) , x
#else
#define BASS_JOB_ARG(x)
#endif

static void fm_piece(bb_pads *p BASS_JOB_ARG(const bb_inst *m), unsigned n, int fx BASS_JOB_ARG(float lift), const bb_split_core *core, int *failed,
                     void (*others)(bb_pads *, float *, float *, bb_circuit_bus *, unsigned), float *dl, float *dr, bb_circuit_bus *bus);
static void circuit_buses(bb_pads *p, float *dl, float *dr, bb_circuit_bus *bus, unsigned n);

/* bb_fx_set, in the two halves the two jobs own. The same arithmetic as voice/bb_fx.c bb_fx_set, which stays as it
 * is; tests/test_split.c fails if they part. */
static float split_unit(float x) { return x < 0 ? 0.0f : x > 1 ? 1.0f : x; }
static void split_set_dry(bb_fx *f, const bb_fx_settings *x)
{
    f->sweep_hz = x->sweep_hz; f->sweep_depth = split_unit(x->sweep_depth); f->feedback = split_unit(x->feedback) * 0.93f;
}
static void split_set_wet(bb_fx *f, const bb_fx_settings *x)
{
    float frames = x->delay_seconds * f->rate, most = (float)(BB_FX_RING - 2 * BB_FX_BLOCK - 600);
    if (frames > most) frames = most;
    if (frames < 32.0f) frames = 32.0f;
    f->time_to = frames;
    f->age = split_unit(x->age);
    {                                             /* Build 61's feedback curve, as bb_fx_set */
        float u = split_unit(x->repeat), g = 1.9f * fm_powf(u, 1.6f), near = (g - 0.8f) * 2.5f;
        near = near < 0.0f ? 0.0f : near > 1.0f ? 1.0f : near;
        f->repeat = g * (1.0f + 0.38f * f->age * near);
    }
    bb_room_set(&f->room, split_unit(x->size), 0.4f * fm_powf(25.0f, split_unit(x->depth)));
    f->space = split_unit(x->space);
}

/* The returns: the delay and the room, from the two sends into the wet pair. Of the effects it touches only what
 * the dry stage does not (bb_fx: room, ring, the delay's and the room's own fields); of the block, it reads delay[]
 * and spring[] and writes wet_l[] and wet_r[]. This is the job the other core takes. */
static bb_split *split_job;
static void split_wet(uint32_t unused)
{
    bb_split *s = split_job;
    unsigned at = 0;
    (void)unused;
    for (unsigned k = 0; k < s->stretches; k++) {
        unsigned frames = s->stretch[k];
        for (unsigned c = 0; c < frames; c += BB_PADS_BLOCK) {
            unsigned n = frames - c > BB_PADS_BLOCK ? BB_PADS_BLOCK : frames - c;
            bb_fx_returns(s->fx, s->delay + at + c, s->spring + at + c, s->wet_l + at + c, s->wet_r + at + c, n);
        }
        split_set_wet(s->fx, &s->set);            /* as bb_pads_render: the settings are taken after each stretch */
        at += frames;
    }
}

/* The dry stage: the phased share back into the dry pair, the kit's lift, the output stage. Of the effects it
 * touches the phaser's fields only; of the sounds, the output stage's followers. */
static void split_dry(bb_split *s, bb_pads *p)
{
    unsigned at = 0;
    for (unsigned k = 0; k < s->stretches; k++) {
        unsigned frames = s->stretch[k];
        for (unsigned c = 0; c < frames; c += BB_PADS_BLOCK) {
            unsigned n = frames - c > BB_PADS_BLOCK ? BB_PADS_BLOCK : frames - c;
            float *dl = s->dry_l + at + c, *dr = s->dry_r + at + c;
            bb_fx_phaser(p->fx, s->phase_l + at + c, s->phase_r + at + c, dl, dr, n);
            if (s->lift != 1.0f) for (unsigned i = 0; i < n; i++) { dl[i] *= s->lift; dr[i] *= s->lift; }
            output_stage(p, s->m, dl, dr, n);
        }
        split_set_dry(p->fx, &s->set);
        at += frames;
    }
}

void bb_split_begin(bb_split *s, const bb_split_core *core, const bb_inst *m, float *left, float *right)
{
    s->stretches = s->frames = 0;
    s->left = left; s->right = right; s->core = core; s->m = m;
    s->result = 0;
}

int bb_split_finish(bb_split *s, bb_pads *p)
{
    int failed = 0;
    unsigned frames = s->frames;
    if (!frames) return s->result;                /* nothing in the buses; a failure earlier in this block still counts */
    split_job = s; s->fx = p->fx;
    if (s->core && s->core->run(split_wet, 0)) {
        s->handed++;
        split_dry(s, p);
        failed = s->core->wait();
        if (failed) {
            /* The other core did not finish. What it was working on (the delay's tape, the room) may be half
             * written and is never run again as it is: this block has no returns, the returns start clean, and the
             * other core is not offered work again by this block. The phaser's side is this core's and is kept. */
            s->failed++; s->core = 0; s->result = failed;
            memset(s->wet_l, 0, frames * sizeof s->wet_l[0]); memset(s->wet_r, 0, frames * sizeof s->wet_r[0]);
            memset(p->fx->ring, 0, sizeof p->fx->ring);
            p->fx->tape_low = p->fx->tape_high = 0; p->fx->delay_left = p->fx->flush_left = p->fx->spring_left = 0; p->fx->write = 0;
            bb_room_init(&p->fx->room, p->rate);
            split_set_wet(p->fx, &s->set); p->fx->time = p->fx->time_to;
        }
    } else {
        split_dry(s, p);
        split_wet(0);
    }
    unsigned wrong = 0;
    for (unsigned i = 0; i < frames; i++) {
#if BB1
        float x = s->dry_l[i], y = s->dry_r[i];
        studio_sum(p, &x, &y, s->wet_l[i] * s->back, s->wet_r[i] * s->back);
#else
        float x = s->dry_l[i] + s->wet_l[i] * s->back, y = s->dry_r[i] + s->wet_r[i] * s->back;
        x = x > 1.0f ? 1.0f : x < -1.0f ? -1.0f : x; y = y > 1.0f ? 1.0f : y < -1.0f ? -1.0f : y;
#endif
        s->left[i] += x; s->right[i] += y;
    }
    /* the last line of defence, as bb_pads_render's, over the whole of what was finished */
    for (unsigned i = 0; i < frames; i++) {
        uint32_t a = bits_of(s->left[i]), b = bits_of(s->right[i]);
        if ((a & 0x7F800000u) >= 0x4B000000u || (b & 0x7F800000u) >= 0x4B000000u) wrong = 1;
    }
    if (wrong) {                                  /* the effects are kept, as in bb_pads_render since Build 60 */
        float rate = p->rate; bb_fx *fx = p->fx;
        memset(s->left, 0, frames * sizeof s->left[0]); memset(s->right, 0, frames * sizeof s->right[0]);
        bb_pads_init(p, rate); bb_pads_set_fx(p, fx);
    }
    s->left += frames; s->right += frames;
    s->stretches = s->frames = 0;
    return s->result;
}

/* One stretch of voices into the buses: bb_pads_render's first half and its last (the clock, the distortion's
 * settings, the LFO), with the effects' settings kept for the two jobs in place of bb_fx_set. */
void bb_split_voices(bb_split *s, bb_pads *p, unsigned frames)
{
    const bb_inst *m = s->m;
    float pump_envelope = -1.0f;
    if (!frames) return;
#if BB1 && defined(BB_BASS_CORE1)
    if(!s->core && pads_bass)bass303_set_lite(&pads_bass->synth,1);
#endif
    if (!p->fx || frames > BB_SPLIT_FRAMES) {     /* nothing to share, or more than the buses hold: the one-core path as it is */
        bb_split_finish(s, p);
        bb_pads_render(p, m, s->left, s->right, frames);
        s->left += frames; s->right += frames;
        return;
    }
    if (s->stretches == BB_SPLIT_STRETCHES || s->frames + frames > BB_SPLIT_FRAMES) bb_split_finish(s, p);
    for (unsigned v = 0; v < BB_PADS; v++) {
        if (p->fm6_active[v]) {                   /* an FM sound: as in bb_pads_render */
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
    s->lift = m->kit < KITS && KIT[m->kit].lift ? fm_powf(10.0f, (float)KIT[m->kit].lift * 0.05f) : 1.0f;
    { float punch = (float)m->punch * (1.0f / 127.0f), drive = (float)m->drive * (1.0f / 127.0f);
      s->back = 0.7f * s->lift * fm_powf((1.0f + 1.6f * punch) * (1.0f + 5.0f * drive * drive), 0.75f); }
    unsigned base = s->frames;
    for (unsigned at = 0; at < frames; at += BB_PADS_BLOCK) {
        unsigned n = frames - at > BB_PADS_BLOCK ? BB_PADS_BLOCK : frames - at, o = base + at;
        for (unsigned i = 0; i < n; i++) s->dry_l[o + i] = s->dry_r[o + i] = s->phase_l[o + i] = s->phase_r[o + i] = s->delay[o + i] = s->spring[o + i] = 0.0f;
        bb_circuit_bus bus = {s->phase_l + o, s->phase_r + o, s->delay + o, s->spring + o};
        STEMS_PIECE(m, n);
        if (s->fm_too) {                          /* stage 5: the FM voices on the other core while this one does the circuit */
            int failed = 0;
            fm_piece(p BASS_JOB_ARG(m), n, 1 BASS_JOB_ARG(s->lift), s->core, &failed, circuit_buses, s->dry_l + o, s->dry_r + o, &bus);
            if (failed) { s->failed++; s->result = failed; s->core = 0; }   /* as a failure of the returns: offered nothing more */
        } else {
            bb_circuit_render_buses(&p->circuit, s->dry_l + o, s->dry_r + o, &bus, n);
            for (unsigned v = 0; v < BB_PADS; v++) FM6_MIX(p, v, s->dry_l + o, s->dry_r + o, s->phase_l + o, s->phase_r + o, s->delay + o, s->spring + o, n);
        }
        BASS_PIECE(m, s->dry_l + o, s->dry_r + o, s->delay + o, s->spring + o, n, s->lift);
        STEMS_NEXT(n);
    }
    s->stretch[s->stretches++] = (uint16_t)frames; s->frames += frames;
    p->clock += frames;
    {
        const float u = 1.0f / 127.0f;
        bb_fx_settings x = {0.045f * fm_powf(16.0f, (float)m->fx_set[BB_FXSET_TIME] * u),
                            (float)m->fx_set[BB_FXSET_REPEAT] * u, (float)m->fx_more[BB_FXM_DELAY_AGE] * u,
                            (float)m->fx_set[BB_FXSET_SIZE] * u, (float)m->fx_more[BB_FXM_SPRING_DEPTH] * u, (float)m->fx_more[BB_FXM_SPRING_SPACE] * u,
                            0.05f * fm_powf(120.0f, (float)m->fx_set[BB_FXSET_RATE] * u), (float)m->fx_more[BB_FXM_PHASE_DEPTH] * u, (float)m->fx_more[BB_FXM_PHASE_FBK] * u};
        s->set = x;
        bb_circuit_dist(&p->circuit, (float)m->fx_more[BB_FXM_DIST_CLIP] * u, (float)m->fx_more[BB_FXM_DIST_SAT] * u, (float)m->fx_more[BB_FXM_DIST_AGE] * u);
    }
    float hz = 0.1f * fm_powf(250.0f, (float)m->lfo_rate * (1.0f / 127.0f));
    uint32_t before = p->lfo_phase;
    p->lfo_phase += (uint32_t)(hz * (float)frames / p->rate * 4294967296.0f);
    if (p->lfo_phase < before) p->lfo_held = draw(p);
}

/* ---- Stage 4 (--core1-job 3, 27 November): the FM voices on core 1 ----
 * bb_pads_render with one change: in each piece of a stretch, core 1 renders up to FM1_SLOTS sounding FM voices,
 * each into buffers of its own, while core 0 renders the circuit voices; then core 0 adds every FM voice into the sum
 * in lane order, a slot's buffers where core 1 rendered it, the voice itself (fm6_render_mix) where it did not. Each
 * slot starts at zero, so a slot holds exactly what fm6_render_mix would have added, and the sum is added in the
 * same order as bb_pads_render adds it: the output is bb_pads_render's to the bit (tests/test_split.c), core 1 or not.
 * Everything else (hits, the polyphony limit, the LFO, the sends, the effects, the output stage) stays on core 0 in
 * bb_pads_render's order. Core 1 needs a working FPU (stage 2): fm6_render_mix is floating point. The FM renderer's one
 * shared workspace (fm6_bus, voice/fm6_core.inc) has one owner at a time: core 1 while the job runs; core 0 renders
 * the voices past the slots only after it has waited. */
#ifdef BB_C1_SHARE
#define BB_C1_SHARE_ BB_C1_SHARE
#else
#define BB_C1_SHARE_ 1u
#endif
#if defined(BB_C0_SHARE) && BB_C0_SHARE != 1
/* with more of the voices to core 0, core 1 needs fewer places: of the guard's eight it takes its share, rounded up
 * (B-941's first build was 1 KB short of the pool's 8 KiB margin with eight). The default build is as it was. */
enum { FM1_SLOTS = (8u * BB_C1_SHARE_ + BB_C1_SHARE_ + BB_C0_SHARE - 1u) / (BB_C1_SHARE_ + BB_C0_SHARE) };
#else
enum { FM1_SLOTS = 8 };
#endif
#if defined(__APPLE__)
/* Host tests use Mach-O, which rejects the firmware linker's custom .pool section name. */
#define BB_SPLIT_POOL_ATTR __attribute__((aligned(16)))
#else
#define BB_SPLIT_POOL_ATTR __attribute__((section(".pool"), aligned(16)))
#endif
static struct {
    bb_pads *p; unsigned n, slots; int fx;
    uint32_t done_at;                            /* core 1's clock as it finished (bb_split_clock), 0 with none */
    uint8_t lane[FM1_SLOTS];
    float buf[FM1_SLOTS][6][BB_PADS_BLOCK];      /* left, right, phase left, phase right, delay, spring */
} fm_job BB_SPLIT_POOL_ATTR;
/* 1 December (Codex, Builds 969/970 against 973/974): on an FM kit core 0 has no circuit voices to render while core 1
 * works, so it only waited and the FM work moved instead of being shared. Now the sounding FM voices are dealt out in
 * turn, one to core 1, the next to core 0, and core 0 renders its own into buffers of its own while core 1 renders
 * the rest; then every voice is added in lane order as before, so the output is still bb_pads_render's to the bit. Each
 * core has its own FM workspace (fm6_core_render's buses are on its stack). */
#ifndef BB_C1_SHARE
#define BB_C1_SHARE 1u                  /* core 1's FM voices in each turn: 1 (alternate) was best on the unit (Codex 982-984) */
#endif
/* 4 December (Codex, B-936 on Build 104's code: core 0 waited for core 1 0.71 ms a block on average, 1.12 ms at most,
 * with core 0's own render 1.52 ms): core 1 also runs the delay and the room, so dealing the FM voices one-for-one
 * leaves it the longer of the two. BB_C0_SHARE is core 0's FM voices in each turn, so a turn is BB_C1_SHARE to core 1
 * then BB_C0_SHARE to core 0. 1 is the dealing as it was; 2 (one in three to core 1) is a bench trial. */
#ifndef BB_C0_SHARE
#define BB_C0_SHARE 1u
#endif
/* 2 December (Codex, Build 999: the pool 4,180 bytes short of its 8 KiB margin with job 4): core 0 takes one voice in
 * every BB_C1_SHARE + 1, so with the guard's eight it holds at most four; a voice past its slots is rendered in lane
 * order below, as before, so fewer slots change only when that voice is rendered, never the sound. 6 KB back. */
#ifndef FM0_SLOTS
#define FM0_SLOTS ((8u * BB_C0_SHARE + BB_C1_SHARE + BB_C0_SHARE - 1u) / (BB_C1_SHARE + BB_C0_SHARE))   /* of the guard's eight */
#endif
const unsigned bb_split_fm1_slots = FM1_SLOTS, bb_split_fm0_slots = FM0_SLOTS;   /* for board/c1_deal_policy.h */
static struct {
    unsigned slots;
    uint8_t lane[FM0_SLOTS];
    float buf[FM0_SLOTS][6][BB_PADS_BLOCK];
} fm_own BB_SPLIT_POOL_ATTR;
/* 4 December (Joe, from the Elixir 1.7.1 audit: it moves work between its cores by measured finishing time): the
 * dealing can change while it plays. The board may set these between blocks, from what it measured (which core waited
 * for which); 1..4 each, BB_C1_SHARE and BB_C0_SHARE to start. The sound never depends on them: a voice past either
 * core's slots is rendered here in lane order, so any dealing gives bb_pads_render's output to the bit (test_split). */
unsigned bb_split_c1_share = BB_C1_SHARE, bb_split_c0_share = BB_C0_SHARE;
uint32_t (*bb_split_clock)(void);
#if BB1 && defined(BB_BASS_CORE1)
static struct {
    bb_bass copy;
    const bb_inst *m;
    float left[BB_PADS_BLOCK], right[BB_PADS_BLOCK], delay[BB_PADS_BLOCK], spring[BB_PADS_BLOCK];
    float gain;
    unsigned n;
    uint8_t pending, ready, fx;
} bass_job __attribute__((aligned(16))); /* ordinary RAM: retain the pool reserve */
static void bass_piece_mix(const bb_inst *m,float *l,float *r,float *ds,float *ss,unsigned n,float gain)
{
    if (bass_job.ready && bass_job.m==m && bass_job.n==n &&
        bass_job.fx==(uint8_t)(ds!=0 || ss!=0) && bass_job.gain==gain) {
        *pads_bass=bass_job.copy;
        for(unsigned i=0;i<n;i++){
            l[i]+=bass_job.left[i];r[i]+=bass_job.right[i];
            if(ds)ds[i]+=bass_job.delay[i];
            if(ss)ss[i]+=bass_job.spring[i];
        }
        bass_job.ready=0;
    } else {
        bass_job.ready=0;
        bb_bass_into_sends(pads_bass,m,l,r,ds,ss,n,gain);
    }
}
#endif
/* Each worker writes only its own six buffers. During recording, 4 and 5
 * hold the post-phaser mono send and dry stem instead of delay and spring. */
static void fm_slot(bb_pads *p, unsigned v, float b[6][BB_PADS_BLOCK], unsigned n, int fx)
{
    for (unsigned i = 0; i < n; i++) b[0][i] = b[1][i] = b[2][i] = b[3][i] = b[4][i] = b[5][i] = 0.0f;
    const int tap = STEM_AT(v) != 0;
    fm6_render_mix(p, v, b[0], b[1], fx ? b[2] : 0, fx ? b[3] : 0, fx || tap ? b[4] : 0,
                   fx && !tap ? b[5] : 0, n, tap ? b[5] : 0, tap);
}

static void fm_lanes(uint32_t unused);
void (*const bb_split_fm_job)(uint32_t) = fm_lanes;
void (*bb_split_fm_measured)(uint32_t others, uint32_t t0, uint32_t t1, unsigned own, unsigned slots, unsigned sounding);
static void fm_lanes(uint32_t unused)
{
    (void)unused;
    for (unsigned k = 0; k < fm_job.slots; k++) {
        fm_slot(fm_job.p, fm_job.lane[k], fm_job.buf[k], fm_job.n, fm_job.fx);
    }
#if BB1 && defined(BB_BASS_CORE1)
    if(bass_job.pending){
        for(unsigned i=0;i<bass_job.n;i++)bass_job.left[i]=bass_job.right[i]=bass_job.delay[i]=bass_job.spring[i]=0;
        bb_bass_into_sends(&bass_job.copy,bass_job.m,bass_job.left,bass_job.right,
            bass_job.fx?bass_job.delay:0,bass_job.fx?bass_job.spring:0,bass_job.n,bass_job.gain);
        bass_job.ready=1;
    }
#endif
    fm_job.done_at = bb_split_clock ? bb_split_clock() : 0u;
}
/* The FM voices of one piece. A stall or a fault leaves the slots' voices torn: every FM voice is silenced (each
 * starts again at its next hit), the piece has no FM, and *failed keeps the result so that core 1 is not offered
 * work again by this block. */
static void fm_piece(bb_pads *p BASS_JOB_ARG(const bb_inst *m), unsigned n, int fx BASS_JOB_ARG(float lift), const bb_split_core *core, int *failed,
                     void (*others)(bb_pads *, float *, float *, bb_circuit_bus *, unsigned), float *dl, float *dr, bb_circuit_bus *bus)
{
    unsigned slots = 0, own = 0, turn = 0, phase = 0;
    const unsigned give = bb_split_c1_share - 1u < 4u ? bb_split_c1_share : 1u, keep = bb_split_c0_share - 1u < 4u ? bb_split_c0_share : 1u;
    if (core && !*failed)
        for (unsigned v = 0; v < BB_PADS; v++) {
            if (!p->fm6_active[v] || !pad_sounding(p, v)) continue;
            /* core 1 takes BB_C1_SHARE voices in every BB_C1_SHARE + 1, core 0 the next (Codex, 1 December: core 0 waited at
             * most 0.7 ms for core 1, so core 0 was the one running long; it also does the circuit voices, the effects
             * on job 3 and the output stage) */
            /* phase counts round give + keep without a division (since 107 they are run-time values, so the %
             * that 106 did against a constant became a division per voice); the same dealing as
             * turn % (give + keep) < give */
            const int to_c1 = phase < give; if (++phase == give + keep) phase = 0;
            turn++;                                /* how many are sounding (bb_split_fm_measured) */
            if (to_c1) { if (slots < FM1_SLOTS) fm_job.lane[slots++] = (uint8_t)v; }   /* core 1 */
            else if (own < FM0_SLOTS) fm_own.lane[own++] = (uint8_t)v;                                                  /* core 0 */
        }
    fm_job.p = p; fm_job.n = n; fm_job.fx = fx; fm_job.slots = slots;
    uint32_t (*clock)(void) = bb_split_clock;
    uint32_t handed_at = clock ? clock() : 0u;

#if BB1 && defined(BB_BASS_CORE1)
    unsigned bass_pending=0;
    bass_job.pending=bass_job.ready=0;
    /* Hold lite mode after a refused/lost core. Reinitializing the bass (at
     * power-on) restores full quality; never toggle it on successive pieces. */
    if(pads_bass && (!core || *failed))bass303_set_lite(&pads_bass->synth,1);
    if(core && !*failed && pads_bass &&
       (!pads_bass->synth.idle || pads_bass->gate || pads_bass->synth.gate)){
        bass_job.copy=*pads_bass; bass_job.m=m; bass_job.n=n; bass_job.fx=(uint8_t)fx;
        bass_job.gain=1.0f/lift; bass_job.pending=1; bass_pending=1;
    }
    int handed = (slots || bass_pending) && core && !*failed && core->run(fm_lanes, 0);
    if(bass_pending && !handed)bass303_set_lite(&pads_bass->synth,1);
#else
    int handed = slots && core->run(fm_lanes, 0);
#endif
    if (!handed) own = 0;                          /* core 1 not in use: every voice is rendered in lane order below */
    fm_own.slots = own;
    others(p, dl, dr, bus, n);
    uint32_t others_at = clock ? clock() : 0u;
    for (unsigned k = 0; k < own; k++) {           /* core 0's share, while core 1 renders its own */
        fm_slot(p, fm_own.lane[k], fm_own.buf[k], n, fx);
    }
    if (handed) {
        uint32_t waiting_at = clock ? clock() : 0u;
        int rc = core->wait();
        if (!rc && clock && bb_split_fm_measured) {   /* for the board's steering of the dealing (board/c1_deal_policy.h) */
            bb_split_fm_measured(others_at - handed_at, waiting_at - handed_at, fm_job.done_at - handed_at, own, slots, turn);
        }
        if (rc) {
#if BB1 && defined(BB_BASS_CORE1)
            bass_job.ready=0;
            if(pads_bass)bass303_set_lite(&pads_bass->synth,1);
#endif
            *failed = rc;
            for (unsigned v = 0; v < BB_PADS; v++) if (p->fm6_active[v]) { memset(&p->fm6[v], 0, sizeof p->fm6[v]); p->fm6_at[v] = BB_FM6_BLOCK; }
            return;
        }
    }
#if BB1 && defined(BB_BASS_CORE1)
    if(!handed) bass_job.ready=0;
#endif
    unsigned k = 0, o = 0;
    for (unsigned v = 0; v < BB_PADS; v++) {
        float (*b)[BB_PADS_BLOCK] = 0;
        if (handed && k < slots && fm_job.lane[k] == v) b = fm_job.buf[k++];
        else if (o < own && fm_own.lane[o] == v) b = fm_own.buf[o++];
        if (b) {
            for (unsigned i = 0; i < n; i++) { dl[i] += b[0][i]; dr[i] += b[1][i]; }
#ifdef BB_STEMS
            if (stem_at[v]) {
                const bb_circuit_voice *cv = &p->circuit.voice[v];
                for (unsigned i = 0; i < n; i++) stem_at[v][i] += b[5][i];
                if (fx) for (unsigned i = 0; i < n; i++) {
                    bus->phase_l[i] += b[2][i]; bus->phase_r[i] += b[3][i];
                    bus->delay[i] += b[4][i] * cv->fx_delay;
                    bus->spring[i] += b[4][i] * cv->fx_spring;
                }
                continue;
            }
#endif
            if (fx) for (unsigned i = 0; i < n; i++) { bus->phase_l[i] += b[2][i]; bus->phase_r[i] += b[3][i]; bus->delay[i] += b[4][i]; bus->spring[i] += b[5][i]; }
        } else if (fx) FM6_MIX(p, v, dl, dr, bus->phase_l, bus->phase_r, bus->delay, bus->spring, n);
        else FM6_MIX(p, v, dl, dr, 0, 0, 0, 0, n);
    }
}
static void circuit_stereo(bb_pads *p, float *dl, float *dr, bb_circuit_bus *bus, unsigned n) { (void)bus; bb_circuit_render_stereo(&p->circuit, dl, dr, n); }
static void circuit_buses(bb_pads *p, float *dl, float *dr, bb_circuit_bus *bus, unsigned n) { bb_circuit_render_buses(&p->circuit, dl, dr, bus, n); }

int bb_pads_render_fm1(bb_pads *p, const bb_inst *m, float *left, float *right, unsigned frames, const bb_split_core *core, int *failed)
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
    float dl[BB_PADS_BLOCK], dr[BB_PADS_BLOCK];
    float lift = m->kit < KITS && KIT[m->kit].lift ? fm_powf(10.0f, (float)KIT[m->kit].lift * 0.05f) : 1.0f;
    float back;
    { float punch = (float)m->punch * (1.0f / 127.0f), drive = (float)m->drive * (1.0f / 127.0f);
      back = 0.7f * lift * fm_powf((1.0f + 1.6f * punch) * (1.0f + 5.0f * drive * drive), 0.75f); }
    for (unsigned at = 0; at < frames; at += BB_PADS_BLOCK) {
        unsigned n = frames - at > BB_PADS_BLOCK ? BB_PADS_BLOCK : frames - at;
        STEMS_PIECE(m, n);
        for (unsigned i = 0; i < n; i++) dl[i] = dr[i] = 0.0f;
        if (!p->fx) {
            fm_piece(p BASS_JOB_ARG(m), n, 0 BASS_JOB_ARG(lift), core, failed, circuit_stereo, dl, dr, 0);
            BASS_PIECE(m, dl, dr, 0, 0, n, lift);
            if (lift != 1.0f) for (unsigned i = 0; i < n; i++) { dl[i] *= lift; dr[i] *= lift; }
            output_stage(p, m, dl, dr, n);
#if BB1
            for (unsigned i = 0; i < n; i++) studio_sum(p, dl + i, dr + i, 0, 0);
#endif
        } else {
            float pl[BB_PADS_BLOCK], pr[BB_PADS_BLOCK], ds[BB_PADS_BLOCK], ss[BB_PADS_BLOCK], wl[BB_PADS_BLOCK], wr[BB_PADS_BLOCK];
            for (unsigned i = 0; i < n; i++) pl[i] = pr[i] = ds[i] = ss[i] = 0.0f;
            bb_circuit_bus bus = {pl, pr, ds, ss};
            fm_piece(p BASS_JOB_ARG(m), n, 1 BASS_JOB_ARG(lift), core, failed, circuit_buses, dl, dr, &bus);
            bb_fx_phaser(p->fx, pl, pr, dl, dr, n);
            BASS_PIECE(m, dl, dr, ds, ss, n, lift);
            if (lift != 1.0f) for (unsigned i = 0; i < n; i++) { dl[i] *= lift; dr[i] *= lift; }
            output_stage(p, m, dl, dr, n);
            bb_fx_returns(p->fx, ds, ss, wl, wr, n);
            for (unsigned i = 0; i < n; i++) {
#if BB1
                studio_sum(p, dl + i, dr + i, wl[i] * back, wr[i] * back);
#else
                float x = dl[i] + wl[i] * back, y = dr[i] + wr[i] * back;
                dl[i] = x > 1.0f ? 1.0f : x < -1.0f ? -1.0f : x; dr[i] = y > 1.0f ? 1.0f : y < -1.0f ? -1.0f : y;
#endif
            }
        }
        STEMS_NEXT(n);
        for (unsigned i = 0; i < n; i++) { left[at + i] += dl[i]; right[at + i] += dr[i]; }
    }
    p->clock += frames;
    if (p->fx) {
        const float u = 1.0f / 127.0f;
        bb_fx_settings x = {0.045f * fm_powf(16.0f, (float)m->fx_set[BB_FXSET_TIME] * u),
                            (float)m->fx_set[BB_FXSET_REPEAT] * u, (float)m->fx_more[BB_FXM_DELAY_AGE] * u,
                            (float)m->fx_set[BB_FXSET_SIZE] * u, (float)m->fx_more[BB_FXM_SPRING_DEPTH] * u, (float)m->fx_more[BB_FXM_SPRING_SPACE] * u,
                            0.05f * fm_powf(120.0f, (float)m->fx_set[BB_FXSET_RATE] * u), (float)m->fx_more[BB_FXM_PHASE_DEPTH] * u, (float)m->fx_more[BB_FXM_PHASE_FBK] * u};
        bb_fx_set(p->fx, &x);
        bb_circuit_dist(&p->circuit, (float)m->fx_more[BB_FXM_DIST_CLIP] * u, (float)m->fx_more[BB_FXM_DIST_SAT] * u, (float)m->fx_more[BB_FXM_DIST_AGE] * u);
    }
    float hz = 0.1f * fm_powf(250.0f, (float)m->lfo_rate * (1.0f / 127.0f));
    uint32_t before = p->lfo_phase;
    p->lfo_phase += (uint32_t)(hz * (float)frames / p->rate * 4294967296.0f);
    if (p->lfo_phase < before) p->lfo_held = draw(p);
    unsigned wrong = 0;
    for (unsigned i = 0; i < frames; i++) {
        uint32_t a = bits_of(left[i]), b = bits_of(right[i]);
        if ((a & 0x7F800000u) >= 0x4B000000u || (b & 0x7F800000u) >= 0x4B000000u) wrong = 1;
    }
    if (wrong) {
        float rate = p->rate; bb_fx *fx = p->fx;
        memset(left, 0, frames * sizeof left[0]); memset(right, 0, frames * sizeof right[0]);
        bb_pads_init(p, rate); bb_pads_set_fx(p, fx);
    }
    return *failed;
}
