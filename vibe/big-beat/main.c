/* SPDX-License-Identifier: GPL-3.0-only */
/* The Big Beat for VIBE FM. The instrument (core/) and its sounds (voice/) are the FM-1's, unchanged; this file
 * stands where board/main.c stands on the FM-1 and web/bb_web.c in a browser, and is written for the VIBE's own
 * controls: sixteen pads, seven encoders, the colour keys and the 480 x 320 display.
 *
 * Two flows. The instrument is changed only in the audio flow. Everything the player does is put in a ring by the
 * control flow (one writer) and taken out at the top of each block by the audio flow (one reader). The draw reads
 * the instrument and never writes it. */
#include "bbv.h"
#include "vibe.h"
#include "vibe_gfx.h"
#include "vibe_dsp.h"
#include "../../voice/bb_pads.h"
#include <string.h>

VIBE_PARALLEL_AUDIO

/* ---- the instrument: the audio flow's ---- */
static bb_inst machine; static bb_pads voice; static bb_fx effects;
static unsigned drain_echo;
static uint32_t rate = 48000, frames_run;
static uint8_t white_key[16], black_key[BB_SOUNDS];        /* the FM-1 key numbers of the steps and the sounds */
static const uint8_t PAGE_BUTTON_OF[BB_PAGES] = { BB_BTN_HOME, BB_BTN_SEQ, BB_BTN_ARP, BB_BTN_ENV, BB_BTN_LFO, BB_BTN_EDIT, BB_BTN_GLO, BB_BTN_FX };

#include "params.h"
#include "lettering.h"
#include "face.h"
/* every word on the display is in his face: the SDK's own lettering is not used on our pages */
static int face_say(const char *s, int x, int y, int font, uint32_t c, int align)
{ return face_text(s ? s : "", x, y + (font == VG_BIG ? 2 : font == VG_MED ? 1 : -2), font == VG_BIG || font == VG_HUGE ? FACE_PARAM : FACE_WORD, c, align); }
#define vg_text face_say
static volatile uint32_t hit_at[BB_PADS], hit_any;   /* when each sound last sounded, in frames: its figure moves */
static int tab_x[7];
#include "../../core/bb_store.h"
#include "../../core/bb_crc.h"

enum { VIBE_CHAIN_BYTES = 16, MIX_VALUES = 2*BB_SOUNDS+3, MIX_BYTES = MIX_VALUES+8, DRUM_BYTES = 2*BB_SOUNDS+8 };
static uint32_t project_sum(void);

/* the set, kept by the host (the DAW project, the browser, the card): written a moment after the last change */
static uint8_t kept[BB_STORE_HOST_LIMIT + VIBE_CHAIN_BYTES + MIX_BYTES + DRUM_BYTES]; static uint32_t kept_sum, seen_sum, kept_count; static int still, retry_set;
static volatile uint32_t pack_len; static volatile uint8_t pack_ask;      /* pack_ask: the panel's; pack_len: set by the audio flow, cleared by the panel once written */
/* Sound changes and completed step gestures while stopped use a short quiet interval. The
 * control side consumes the generation once, including on a refused write. */
static volatile uint32_t edit_commit;
static uint32_t edit_kept;
static void keep(void)
{
    uint32_t commit = edit_commit;
    uint32_t sum = project_sum();
    if (sum != seen_sum) { seen_sum = sum; still = 0; return; }
    if (pack_ask || pack_len) return;
    if (!retry_set && sum == kept_sum) { edit_kept = commit; return; }
    if (++still < (!retry_set && commit != edit_kept ? 6 : 90)) return;
    edit_kept = commit;
    still = 0;
    kept_sum = sum; pack_ask = 1;                           /* the audio flow packs it (packing settles the model: its owner does it) */
}
/* Publish the backup before the matching set. Alternate slots so even
 * repeated refused set writes cannot overwrite the last usable backup.
 * Storage always runs on the control side, after pack_len is published. */
static const char *const drum_key[]={"drums-a","drums-b"};
static unsigned drum_active, drum_packed;
static int write_project(unsigned n);
static void keep_write(void)
{
    uint32_t n = pack_len;
    if (!n) return;
    /* A refused host write leaves the project dirty. Retry after another quiet interval. */
    retry_set = write_project(n);
    still = 0;
    pack_len = 0;                                           /* only now may the audio flow pack again */
}

/* the audio input through our effects: LEVEL straight through, and its share of the echo, the spring and the phaser */
static unsigned input_peak;
static _Atomic int watch_input;
static volatile uint8_t in_set[8] = { 0, 0, 0, 0, 0, 64, 0, 0 }; static int in_asked, in_layer, sync_layer, sync_dirty, groove_told;   /* the input: LEVEL DELAY SPRING PHASER; then TRIGGER SENS DUCK */
static void layer_reset(unsigned s);
/* Control flow only. Match a replacement to the superseded MIX1 record,
 * whose checksum includes the set revision. */
static uint8_t saved_layers[2*BB_SOUNDS];
static uint32_t saved_mix_crc;
static unsigned take_resets;
#include "sampler.h"
#include "layers.h"
#include "space.h"
/* Only the control flow owns the key and pointer arrays. After a host
 * stop the audio flow ignores their masks until the next control turn. */
static _Atomic unsigned cancel_holds;
#include "live.h"
/* One gain preserves stereo position. Unity slope at the join, no lookahead
 * or recovery tail. The mix uses the space above 0.8 up to 0.98. The cue
 * only needs a second knee where adding a metronome would exceed 0.98. */
static inline void linked_peak(float *l, float *r, float knee, float room)
{
    float x = *l < 0 ? -*l : *l, y = *r < 0 ? -*r : *r;
    float peak = x > y ? x : y;
    if (peak > knee) {
        float over = peak - knee;
        float gain = (knee + over / (1.0f + over * (1.0f / room))) / peak;
        *l *= gain; *r *= gain;
    }
}
#include "sync.h"
#include "outs.h"
#include "jacks.h"
#include "performance.h"
static void sync_host_stop(void)
{
    if (!cancel_holds) return;
    rolls_off();
    live_clear();
    cancel_holds = 0;
}
#include "listen.h"

/* Keep the arrangement in the same host write as the patterns. No tail for
 * an empty chain. Reopen stopped without carrying transport or queued cues. */
static uint32_t project_sum(void)
{
    uint32_t sum = bb_store_sum(&machine);
    unsigned count = chain_len;
    for (unsigned i = 0; i < count; i++) sum = (sum ^ (chain[i] + 1u)) * 16777619u;
    uint8_t v[MIX_VALUES];
    mix_read(v);
    return bb_crc32_more(sum,v,MIX_VALUES);
}
/* The sample files and the set can be restored independently. Keep a
 * checksum-bound backup of the borrowed controls. Two bytes per drum,
 * pitch with the presence bit, then decay. The checksum binds them to
 * this exact kit and its engines. For a sample with no borrowed controls,
 * 0/128 tells recovery to ignore a stale KIT1 in an older sample file.
 * Older readers skip this pair. No change to the set or record length. */
static unsigned project_drums(unsigned n)
{
    uint8_t *p=kept+n;
    int any=0;
    for(unsigned s=0;s<BB_SOUNDS;s++){
        uint32_t prior=kit_was[s];
        int valid=(prior>>14)==kit_drum_id(&machine.pad[bb_sound_pad(s)]);
        p[4+2*s]=valid ? 128u|(prior&127u) : 0;
        int unborrowed = !prior && smp_len[s];
        p[5+2*s]=valid ? (prior>>7)&127u : unborrowed ? 128u : 0;
        any|=valid || unborrowed;
    }
    drum_packed=any;
    if(!any)return n;
    memcpy(p,"DRM1",4);
    bb_put32(p+DRUM_BYTES-4,bb_crc32_more(bb_get32(kept+16),p,DRUM_BYTES-4));
    return n; /* leave the published set layout unchanged */
}
static int drum_valid(const uint8_t *p)
{
    return !memcmp(p,"DRM1",4) && bb_get32(p+DRUM_BYTES-4)==
           bb_crc32_more(bb_get32(kept+16),p,DRUM_BYTES-4);
}
/* The plug-in replays the saved parameter bank after init. Only missing
 * samples have borrowed pitch and decay that may need reconciling. */
static uint8_t borrowed[BB_SOUNDS][2];
static unsigned recovered_mask, restore_next;
static uint8_t retired_layers[2*BB_SOUNDS];
static _Atomic unsigned restore_pending;
static void recover_drums(unsigned n)
{
    uint8_t record[DRUM_BYTES];
    const uint8_t *p=0;
    for(unsigned i=0;i<2;i++){
        if(vibe_store_read(drum_key[i],record,DRUM_BYTES)==DRUM_BYTES && drum_valid(record)){
            drum_active=i;p=record;break;
        }
    }
    /* Also read the first private prototype's trailing record. */
    if(!p){
        if(n<BB_STORE_HEAD+bb_get32(kept+12)+DRUM_BYTES)return;
        p=kept+n-DRUM_BYTES;
        if(!drum_valid(p))return;
    }
    for(unsigned s=0;s<BB_SOUNDS;s++){
        unsigned pitch=p[4+2*s],decay=p[5+2*s];
        if(pitch==0 && decay==128){
            kit_was[s]=0;
            continue;
        }
        if(pitch<128 || decay>127 || kit_was[s])continue;
        bb_pad *pad=&machine.pad[bb_sound_pad(s)];
        if(smp_len[s])kit_was[s]=(kit_drum_id(pad)<<14)|(decay<<7)|(pitch&127u);
        else {
            recovered_mask|=1u<<s;
            borrowed[s][0]=pad->param[BB_PARAM_PITCH];
            borrowed[s][1]=pad->param[BB_PARAM_DECAY];
            pad->param[BB_PARAM_PITCH]=pitch&127u;
            pad->param[BB_PARAM_DECAY]=decay;
        }
    }
}
/* The packed generation travels with the mix. Only the control flow
 * reads host acknowledgements and owns the last accepted layer levels. */
static uint32_t packed_take[BB_SOUNDS];
static int write_project(unsigned n)
{
    if(n<MIX_BYTES || n>sizeof kept-DRUM_BYTES)return 1;
    unsigned next=drum_active^1u;
    int retry=drum_packed &&
        vibe_store_write(drum_key[next],kept+n,DRUM_BYTES)!=0;
    int backup_ok=!retry;
    uint8_t *p=kept+n-MIX_BYTES, *v=p+4;
    for(unsigned s=0;s<BB_SOUNDS;s++){
        if(!packed_take[s] || packed_take[s]==smp_saved[s])continue;
        /* Record, import and clear reset Body and Wire. Until storage
         * accepts the sample change keep its previous pair on disk. */
        v[s]=saved_layers[s];
        v[s+BB_SOUNDS]=saved_layers[s+BB_SOUNDS];
        retry=1;
    }
    unsigned i=0;
    while(i<MIX_VALUES && !v[i])i++;
    if(i==MIX_VALUES)n-=MIX_BYTES;
    else{
        memcpy(p,"MIX1",4);
        bb_put32(p+MIX_BYTES-4,bb_crc32_more(bb_get32(kept+16),p,MIX_BYTES-4));
    }
    /* A host refusing extra files must still get the ordinary project. */
    if(vibe_store_write("set",kept,(int)n)!=0)return 1;
    saved_mix_crc=i<MIX_VALUES?bb_get32(p+MIX_BYTES-4):0;
    take_resets=erase_mask=0;
    memcpy(saved_layers,v,sizeof saved_layers);
    if(drum_packed && backup_ok)drum_active=next;
    return retry;
}
static unsigned project_pack(void)
{
    unsigned n = bb_store_pack(&machine, ++kept_count, kept, BB_STORE_HOST_LIMIT);
    unsigned count = chain_len;
    if (!n) return 0;
    if (count) {
        uint8_t *p = kept + n;
        memcpy(p, "CHN1", 4);
        for (unsigned i = 0; i < 8; i++) p[4+i] = i < count ? (uint8_t)(chain[i] + 1u) : 0;
        bb_put32(p + 12, bb_crc32_more(bb_get32(kept + 16), p, 12));
        n += VIBE_CHAIN_BYTES;
    }
    /* Reserve MIX1 until the control flow knows which takes reached disk. */
    mix_read(kept+n+4);
    for(unsigned s=0;s<BB_SOUNDS;s++)
        packed_take[s]=smp_version[s]&~1u; /* last completed sample change */
    n+=MIX_BYTES;
    return project_drums(n);
}
static void project_chain(unsigned n)
{
    /* The core set was validated first. Independent records let a torn mix
     * leave the arrangement intact and a bad chain leave the mix intact. */
    unsigned base = BB_STORE_HEAD + bb_get32(kept + 12);
    if (base > n) return;
    unsigned offset = base;
    if (n-base >= VIBE_CHAIN_BYTES && (n-base == VIBE_CHAIN_BYTES+MIX_BYTES ||
        !memcmp(kept+base,"CHN1",4))) offset += VIBE_CHAIN_BYTES;
    if (n-offset >= MIX_BYTES) {
        const uint8_t *mix = kept + offset;
        if (!memcmp(mix,"MIX1",4) && bb_get32(mix+MIX_BYTES-4) ==
            bb_crc32_more(bb_get32(kept+16),mix,MIX_BYTES-4)) {
            unsigned i = 0;
            while (i < MIX_VALUES && mix[4+i] <= 127) i++;
            if (i == MIX_VALUES) { mix_apply(mix+4); saved_mix_crc=bb_get32(mix+MIX_BYTES-4); }
        }
    }
    n = offset;
    if (n < BB_STORE_HEAD + VIBE_CHAIN_BYTES ||
        bb_get32(kept + 12) != n - BB_STORE_HEAD - VIBE_CHAIN_BYTES) return;
    const uint8_t *p = kept + n - VIBE_CHAIN_BYTES;
    if (memcmp(p, "CHN1", 4) ||
        bb_get32(p + 12) != bb_crc32_more(bb_get32(kept + 16), p, 12)) return;
    unsigned used = bb_inst_pattern_used(&machine), count = 0;
    for (unsigned i = 0; i < 8; i++) {
        unsigned slot = p[4+i];
        if (!slot) continue;
        if (count != i || slot > BB_PATTERNS || !(used & (1u << (slot-1)))) return;
        count++;
    }
    for (unsigned i = 0; i < count; i++) chain[i] = p[4+i] - 1u;
    chain_len = count;
}

static uint16_t stage_pixels[1280*720];
static void stage_event(const vibe_event *e);
/* UI only. Each display refreshes independently. While CUE or STOP TO
 * HEAR is still painted, a transport stop must not enable a main hit. */
static int panel_live_label, stage_live_label;

/* ---- control -> audio: one writer, one reader ---- */
enum { Q_KEY = 0, Q_BUTTON, Q_KNOB, Q_PRESET, Q_ALGO, Q_SELECT, Q_PATTERN, Q_NOTE, Q_RUN, Q_TEMPO,
       Q_STEP, Q_MUTE, Q_FX, Q_KIT, Q_GROOVE, Q_HEAR, Q_PAGE, Q_PARAM, Q_PLAY, Q_UNSAMPLE, Q_SAMPLE, Q_AUDITION, Q_BAR, Q_LEVEL, Q_TRIM_IN, Q_PAD, Q_STEP_OFF, Q_STUDIO, Q_LEVEL_DELTA, Q_TAKE, Q_THUMB, Q_STEP_KNOB, Q_KIT_CLEAR, Q_LEVEL_DRAG, Q_TRIM_OUT, Q_TRIM_RESET, Q_SLICE, Q_PARAM_NUDGE, Q_SYNTH, Q_SOUND_TURN, Q_PULSE, Q_FILL, Q_PEDAL, Q_WAV_TARGET, Q_LAYER_NUDGE, Q_TAKE_ENGINE };
_Static_assert(Q_WAV_TARGET < 256,"control command exceeds one byte");
typedef struct { uint8_t what; int16_t a; int32_t b; } ask;
enum { Q_STAGE_RECORD = 254, Q_STAGE_LAYER = 255 }; /* reserved for generation-bound Stage moves */
enum { NORMAL_ASKS = 256, ASKS = NORMAL_ASKS + 4 };
/* 260 does not divide 2^32. Wrap each slot index independently so a
 * rollover of the producer/consumer counts cannot overwrite a live slot. */
static unsigned write_slot, read_slot;
static ask asks[ASKS]; static uint32_t asked, answered;
/* The Sound menu can receive several turns between audio callbacks.
 * Only the control thread predicts selection. The audio thread checks
 * the actual destination again before committing a choice. */
static int menu_target(void);
static void menu_selection(unsigned what,int a,int b,uint32_t mark);
/* The host can batch a page switch, a second press and the first
 * knob movement. Route input by the last accepted destinations while
 * audio catches up. Drawing still uses the actual instrument state. */
static int queued_page=-1, queued_fx=-1;
static int panel_target(int pending,const uint8_t *current)
{
    if(pending>=0 && __atomic_load_n(&asked,__ATOMIC_RELAXED)!=__atomic_load_n(&answered,__ATOMIC_ACQUIRE))
        return pending;
    return *current;
}
static int input_page(void){return panel_target(queued_page,&machine.page);}
static int input_fx(void){return panel_target(queued_fx,&machine.fx_layer);}
static void cancel_paint(void);
/* Only a direct touch of a side fader overrides the selected drum.
 * Resolve -1 in the audio queue, after any pending selection. */
static int wheel_lane=-1;
static double wheel_part;
static void wheel_target(int lane)
{
    if(lane<0 || lane!=wheel_lane)wheel_part=0;
    wheel_lane=lane;
}
static void cancel_drum_gestures(void);
static void cancel_trim(void);
static int put(unsigned what, int a, int b)
{
    /* Only consecutive absolute fader edits commute. Never fold them
     * across a hit, a kit change or a relative wheel adjustment. The
     * consumer claims each value with -1 before using it. A failed swap
     * means that block took the old value, so queue the next one. */
    static ask *pending_level[BB_SOUNDS];
    static int sweeping;
    if (what == Q_LEVEL) {
        if ((unsigned)a >= BB_SOUNDS) return 0;
        if (b < 0) b = 0; else if (b > 127) b = 127;
        ask *old = pending_level[a];
        if (old && old->a == a) {
            int32_t prior = __atomic_load_n(&old->b, __ATOMIC_RELAXED);
            if (prior >= 0 && __atomic_compare_exchange_n(&old->b, &prior, b, 0,
                __ATOMIC_RELAXED, __ATOMIC_RELAXED)) return 1;
        }
    } else if (sweeping) {
        memset(pending_level, 0, sizeof pending_level);
        sweeping = 0;
    }
    /* Producer only. Keep the last four entries for synthesis reset, STOP, recording end
     * and the current step release. Repeated stops or stale releases must
     * not consume another control's space. Preserve FIFO order throughout. */
    static unsigned reserved;
    static int pad_down = -1;
    uint32_t w = __atomic_load_n(&asked, __ATOMIC_RELAXED), used = w - __atomic_load_n(&answered, __ATOMIC_ACQUIRE);
    if (used < NORMAL_ASKS) reserved = 0;
    else {
        unsigned bit = what == Q_SYNTH ? 8u : what == Q_RUN && !b ? 1u :
                       (what == Q_SAMPLE || (what == Q_BUTTON && a == BB_BTN_REC)) && !b ? 2u :
                       what == Q_PAD && !b && a == pad_down ? 4u : 0u;
        if (!bit || (reserved & bit) || used >= ASKS) return 0;
        reserved |= bit;
    }
    /* Cancel at enqueue so a fresh touch after Undo in this same block works. */
    int selects = what==Q_SELECT || what==Q_SOUND_TURN || what==Q_KIT ||
        (what==Q_PARAM && (unsigned)a<(unsigned)param_count && param_of[a].how==P_SELECT);
    /* Step edits can switch the drum twice before audio runs. Retire
     * the old finger on the first switch, even if it lands back on the
     * original drum. Ignore releases and stale editor coordinates. */
    int step_selects=((what==Q_PAD && b) || (what==Q_STEP &&
        (b<16 || (b>>4)==1+BB_BARS*machine.pat_now+machine.bar))) &&
        (a&15)!=menu_target();
    if (selects || step_selects || what==Q_GROOVE || what==Q_BAR ||
        (what==Q_STUDIO && (a==EDIT_TURN || a==EDIT_UNDO || a==EDIT_CLEAR || a==EDIT_FLAM))) cancel_paint();
    /* A later MOVE can arrive before audio applies this selection.
     * Invalidate only drum-specific Stage gestures. Space is global. */
    if (selects || step_selects || (what==Q_PAD && b)) wheel_target(-1);
    if (selects || step_selects) cancel_drum_gestures();
    if (what==Q_SAMPLE && b) cancel_trim();
    if (what == Q_PAD && b) pad_down = a;
    if (what == Q_PAD && !b && a == pad_down) pad_down = -1;
    if(!used)queued_page=queued_fx=-1;
    if(what==Q_PAGE)queued_page=a;
    if(what==Q_FX)queued_fx=a;
    asks[write_slot] = (ask){ (uint8_t)what, (int16_t)a, b };
    if (what == Q_LEVEL) {
        pending_level[a] = &asks[write_slot];
        sweeping = 1;
    }
    if(selects)menu_selection(what,a,b,w+1);
    /* An explicit Stage cell or grid press also selects a drum. Publish
     * accepted presses only. A late finger release never changes focus. */
    else if(what==Q_PAD && b)menu_selection(Q_SELECT,a&15,0,w+1);
    else if(what==Q_STEP && b>=0 && b<16)menu_selection(Q_SELECT,a,0,w+1);
    if (++write_slot == ASKS) write_slot = 0;
    __atomic_store_n(&asked, w + 1, __ATOMIC_RELEASE);
    return 1;
}
static void press(bb_inst *m, unsigned button) { bb_inst_button(m, button, 1); bb_inst_button(m, button, 0); }
/* a step key, whatever page is open: the FM-1's white keys are steps on HOME and SEQ only */
static void step_key(bb_inst *m, unsigned key, int down)
{
    uint8_t page = m->page;
    if (page != BB_PAGE_HOME && page != BB_PAGE_SEQ) m->page = BB_PAGE_HOME;
    bb_inst_key(m, key, down);
    m->page = page;
}
static int host_ran;
/* One picker request owns this reply until the file job completes. */
static _Atomic int wav_target;
static uint32_t wav_version;
static unsigned tap_started; /* audio only: a real stopped tap establishes the first timestamp */
static void kit_take(unsigned s, uint32_t expected);
/* Check on the audio side, after any REC or erase already queued for this pad. */
static int kit_slot_unchanged(unsigned s, uint32_t expected)
{
    return s < BB_SOUNDS && !(expected & 1u) && smp_version[s] == expected &&
           !(rec_on && rec_slot == s);
}
static _Atomic uint16_t pat_thumb[16][BB_SOUNDS];
static void kit_gone(unsigned s);
static void kits_start(void);
static void answer(const ask *q)
{
    bb_inst *m = &machine;
    /* Consume panel targets in event order. A turn, a DAW selection and
     * REC may share a block. Explicit pad targets keep their own drum. */
    ask current;
    if(q->a<0 && (q->what==Q_HEAR || q->what==Q_UNSAMPLE || q->what==Q_SAMPLE)){
        int drum=bb_pad_sound(m->selected);
        if((unsigned)drum>=BB_SOUNDS)return;
        current=*q;
        current.a=(int16_t)drum;
        q=&current;
    }
    switch (q->what) {
    case Q_STUDIO: studio_edit(m,q->a,(unsigned)q->b);break;
    case Q_KEY: step_key(m, (unsigned)q->a, q->b); break;
    case Q_BUTTON:
        if(q->a==BB_BTN_REC && q->b)in_take=0;
        /* An explicit bar choice owns the pin until restart. SELECT + minus is Undo. */
        if(q->b && (q->a==BB_BTN_BAR_UP || (q->a==BB_BTN_BAR_DOWN && !m->sel)))clear_pin=0;
        bb_inst_button(m, (unsigned)q->a, q->b); break;
    case Q_PAGE: if (m->page != q->a) press(m, PAGE_BUTTON_OF[q->a]); break;
    case Q_KNOB: bb_inst_knob(m, (unsigned)q->a, q->b); break;
    case Q_STEP_KNOB: {                                      /* SEQ without pads (the hub's UI guide): the four knobs edit the step A stands on */
        /* Earlier events in this batch may have added or removed the hit,
         * moved the bar or changed which pad is held. Resolve it here. */
        unsigned knob = (unsigned)q->a & 3u, step = m->bar * 16u + ((unsigned)q->a >> 2);
        if (m->page != BB_PAGE_SEQ || step >= BB_STEPS) break;
        if (m->held != BB_NONE || !(m->pattern.lane[m->selected].step[step].flags & BB_STEP_ON)) {
            bb_inst_knob(m,knob,q->b);
            break;
        }
        int key = (int)((m->pat_now * BB_LANES + m->selected) * BB_STEPS + step) + 1;
        if (cursor_edit != key) { remember(m); cursor_edit = key; }   /* one undo point for a run of turns on one step */
        uint8_t was_on = m->held_was_on, edited = m->held_edited;
        m->held = (uint8_t)step; bb_inst_knob(m, knob, q->b); m->held = BB_NONE; m->held_was_on = was_on; m->held_edited = edited;
        break; }
    case Q_PRESET: case Q_ALGO: {
                     unsigned pad=m->selected, old=m->pad[pad].engine;
                     uint8_t page = m->page; if (q->what==Q_PRESET && (page == BB_PAGE_SEQ || page == BB_PAGE_ARP)) m->page = BB_PAGE_HOME;
                     if(q->what==Q_PRESET)bb_inst_preset(m,q->b); else bb_inst_algo(m,q->b);
                     m->page=page;
                     if(old!=m->pad[pad].engine)layer_reset(bb_pad_sound(pad));
                     break; }
    case Q_SOUND_TURN: {
        int current=bb_pad_sound(m->selected);
        int next=((current<0?0:current)+q->a+(int)BB_SOUNDS)%(int)BB_SOUNDS;
        bb_inst_select(m,bb_sound_pad((unsigned)next));
        break; }
    case Q_TAKE_ENGINE:
        if(bb_pad_sound(m->selected)==q->a){
            unsigned previous=m->pad[m->selected].engine;
            studio_edit(m,EDIT_ENGINE,(unsigned)q->b);
            if(m->pad[m->selected].engine!=previous) edit_commit++;
        }
        break;
    case Q_LAYER_NUDGE: {
        int drum=bb_pad_sound(m->selected);
        if((unsigned)drum<BB_SOUNDS){
            uint8_t *level=q->a ? &layer_wire[drum] : &layer_body[drum];
            int value=*level+q->b;
            *level=(uint8_t)(value<0?0:value>127?127:value);
        }
        break; }
    case Q_WAV_TARGET: {
        int drum=bb_pad_sound(m->selected);
        if (drum<0 || (unsigned)drum>=BB_SOUNDS || (rec_on && rec_slot==(unsigned)drum)) wav_target=-1;
        else { wav_version=smp_version[drum]; wav_target=drum+1; }
        break; }
    case Q_SELECT: bb_inst_select(m, bb_sound_pad((unsigned)q->a)); break;
    case Q_HEAR: studio_note(m, BB_LOW_NOTE + bb_sound_pad((unsigned)q->a), (unsigned)q->b); break;
    case Q_PATTERN: chain_on=0; bb_inst_pattern(m, (unsigned)q->a); break;
    case Q_NOTE: studio_note(m, (unsigned)q->a, (unsigned)q->b); break;
    case Q_RUN:
        if(!q->b){release_auto_cue(m);answer_cancelled=0;}
        /* A dedicated STOP while already stopped breaks the tape loop. A
         * single stop, a host transport update or a pedal keeps its tail. */
        if (q->a && !q->b && !m->running && effects.delay_left && !drain_echo)
            drain_echo = BB_FX_RING + rate / 100u;
        if(q->b)tap_started = 0;
        if(!m->running && q->b)chain_restart(m);
        if(!!m->running != !!q->b)press(m,BB_BTN_PLAY);
        break;
    case Q_PULSE:
        /* Interval zero marks a fresh pulse train, even before timeout. */
        if (!q->b && (!sync_set[SY_DIN] || clk_run)) {
            const vibe_transport_info *t = vibe_transport();
            clk_n = 0;
            fol_lock = 0;
            if (!t || !t->has) host_ran = 0;
        }
        follow_pulse((float)q->b * 1e-6f, 0.0);
        break;
    case Q_TEMPO: tap_started = 0; bb_inst_tempo(m, q->b); break;
    case Q_FILL:
        auto_cued=0; /* A manual cue takes ownership from Auto. */
        if (q->a && m->fill_cue) {
            m->fill_cue=0;
            answer_cancelled=1;
            answer_cancel_bar=m->tick/(16u*BB_STEP_TICKS);
        } else if (q->a) break;
        else if (m->running) bb_inst_fill_cue(m);
        break;
    case Q_PEDAL: {                                                         /* a foot on the pedal while stopped: the tempo, from the last taps (up to four gaps) */
        static uint32_t last, gap[4]; static unsigned taps;
        /* Resolve PLAY and pedal in queue order, including both in one block. */
        if (m->running) { auto_cued=0; bb_inst_fill_cue(m); break; }
        uint32_t now = frames_run, d = now - last; last = now;
        if (!tap_started) { tap_started = 1; taps = 0; break; }
        if (d < rate / 5u || d > rate * 2u) { taps = 0; break; }           /* 30 to 300 a minute; else this tap is the first */
        gap[taps++ & 3u] = d;
        { unsigned k = taps < 4u ? taps : 4u; uint64_t sum = 0; for (unsigned i = 0; i < k; i++) sum += gap[i];
          int bpm = (int)(((uint64_t)rate * 60u * k + sum / 2u) / sum); bb_inst_tempo(m, bpm - (int)m->tempo); }
        break; }
    case Q_STEP: {
        /* A browser click can arrive after a bar or pattern switch, even
         * behind a bar button in this same batch. Check before undo/select.
         * Local controls and legacy pages send just the 0..15 column. */
        if (q->b >= 16 && (q->b >> 4) != 1 + BB_BARS*m->pat_now + m->bar) break;
        remember(m);
        unsigned pad = bb_sound_pad((unsigned)q->a);
        if (pad != m->selected) bb_inst_select(m, pad);
        step_key(m, white_key[q->b & 15], 1); step_key(m, white_key[q->b & 15], 0);
        if (!m->running) edit_commit++;
        break; }
    case Q_MUTE: { bb_lane *l = &m->pattern.lane[bb_sound_pad((unsigned)q->a)]; l->mute = !l->mute; break; }
    case Q_STAGE_LAYER: {
        /* a packs drum (4 bits), row (1), value (7). b identifies the
         * sound seen at press time. Host automation remains independent. */
        unsigned drum=q->a&15;
        if(drum<BB_SOUNDS && (uint32_t)q->b==__atomic_load_n(&layer_generation[drum],__ATOMIC_RELAXED))
            (q->a&16 ? layer_wire : layer_body)[drum]=(q->a>>5)&127;
        break; }
    case Q_PARAM: param_take(q->a, q->b); break;
    case Q_PARAM_NUDGE: if (q->a >= 0 && q->a < param_count && param_of[q->a].how == P_BYTE) param_take(q->a, (int)*param_of[q->a].at + q->b); break;   /* a panel knob on a byte the DAW also holds: by the turn, so no turn is lost */
    case Q_PLAY: {                                           /* a key above middle C: the chosen sound, q->a semitones up, in the scale if one is set */
        bb_hit h = { .lane = m->selected, .velocity = (uint8_t)q->b, .slide_pitch = BB_LOCK_KEEP };
        int v = (int)m->pad[m->selected].param[BB_PARAM_PITCH] + (q->a * 16 + (q->a < 0 ? -1 : 1)) / 3;
        memset(h.lock, BB_LOCK_KEEP, sizeof h.lock);
        h.lock[BB_LOCK_TUNE] = (uint8_t)(v < 0 ? 0 : v > 127 ? 127 : v);
        extra_hit(m,&h);
        if (!smp_hit(m, &h)) bb_pads_hit(&voice, m, &h); break; }
    case Q_SYNTH:
        /* One ordered command, including when SAVE drains a full queue. */
        for (unsigned s=0;s<BB_SOUNDS;s++) {
            if (smp_len[s] && !(rec_on && rec_slot==s)) { smp_clear(s); kit_gone(s); }
        }
        break;
    case Q_KIT_CLEAR:
        if (!kit_slot_unchanged((unsigned)q->a, (uint32_t)q->b)) break;
        /* fall through */
    case Q_UNSAMPLE: smp_clear((unsigned)q->a); kit_gone((unsigned)q->a); break;
    case Q_TAKE: kit_take((unsigned)q->a, (uint32_t)q->b); break;
    case Q_THUMB: {                                        /* the menu's pattern page: a place's first bar, a bit a step, for each sound */
        static bb_pattern look; unsigned slot = (unsigned)q->a;
        if (slot >= 16) break;
        const bb_pattern *p = slot == m->pat_now ? &m->pattern : bb_bank_get(slot, &look, 0) ? &look : 0;
        for (unsigned s = 0; s < BB_SOUNDS; s++) {
            unsigned mask = 0, lane = bb_sound_pad(s);
            for (unsigned k = 0; p && k < 16; k++) if (p->lane[lane].step[k].flags & BB_STEP_ON) mask |= 1u << k;
            pat_thumb[slot][s] = (uint16_t)mask;
        }
        break; }
    case Q_STAGE_RECORD: {
        /* Never replace a take that arrived between drawing and pressing. */
        unsigned s=(unsigned)q->a;
        if(kit_slot_unchanged(s,(uint32_t)q->b) && !smp_len[s] &&
           bb_sound_pad(s)==m->selected) smp_ask(s,1);
        break; }
    case Q_SAMPLE: smp_ask((unsigned)q->a, q->b); break;
    /* Wave commands keep the full take revision in b. The low nibble
     * of a is the drum, the rest is its cut position, slice or cue flag.
     * REC, erase, kit load or selection may already be ahead in the FIFO. */
    case Q_TRIM_IN: case Q_TRIM_OUT: case Q_TRIM_RESET: case Q_SLICE: case Q_AUDITION: {
        unsigned s=q->a&15, v=(unsigned)q->a>>4;
        if (!kit_slot_unchanged(s,(uint32_t)q->b) || !smp_len[s] ||
            bb_sound_pad(s)!=m->selected) break;
        if (q->what==Q_AUDITION) {
            /* Never reroute a cue to the main speakers across STOP. */
            if (v) { if (m->running) cue_start(s); }
            else if (!m->running && !rec_live) bb_inst_note(m,BB_LOW_NOTE+bb_sound_pad(s),100);
        } else if (q->what==Q_SLICE) studio_edit(m,EDIT_SLICE,(unsigned)q->a);
        else if (q->what==Q_TRIM_RESET) trim_lo[s]=trim_hi[s]=0;
        else if (q->what==Q_TRIM_IN) {
            unsigned end=trim_hi[s]?trim_hi[s]:1024;
            trim_lo[s]=v+8>end?end-8:v;
        } else trim_hi[s]=v<trim_lo[s]+8?trim_lo[s]+8:v;
        break; }
    case Q_BAR: if (q->a >= 0 && q->a < m->bars) m->bar = (uint8_t)q->a; break;
    case Q_LEVEL_DRAG:
    case Q_LEVEL_DELTA: {
        /* Keep the displacement actually applied, not the overshoot.
         * A concurrent wheel turn or external fader still takes effect. */
        static int applied[10];
        unsigned lane = q->a < 0 ? m->selected : bb_sound_pad(q->a & 15);
        int old = m->pad[lane].volume, delta = q->b;
        int *offset = 0;
        if (q->what == Q_LEVEL_DRAG) {
            offset = &applied[(q->a >> 4) & 15];
            if (q->a & 256) *offset = 0;
            delta -= *offset;
        }
        int v = old + delta;
        v = v < 0 ? 0 : v > 127 ? 127 : v;
        m->pad[lane].volume = (uint8_t)v;
        if (offset) *offset += v - old;
        break;
    }
    case Q_PAD: {                                            /* a pad of a grid of any size: sound q->a & 15, step of the pattern q->a >> 4 */
        unsigned pad = bb_sound_pad((unsigned)q->a & 15u), step = (unsigned)q->a >> 4; uint8_t bar = m->bar;
        if (step >= m->bars * 16u || (!q->b && pad != m->selected)) break;
        if (q->b) {
            /* Only one step owns the knobs. Finish its tap before selecting
             * another lane or bar, otherwise the first accent/off is lost.
             * The engine already distinguishes a knob edit from a tap. */
            if (m->held != BB_NONE) {
                if (pad == m->selected && step == m->held) break;
                m->bar = (uint8_t)(m->held / 16u);
                step_key(m, white_key[m->held & 15u], 0);
                m->bar = bar;
            } else remember(m);
        }
        if (pad != m->selected) bb_inst_select(m, pad);
        m->bar = (uint8_t)(step / 16u);
        if (!q->b && !m->running && m->held == step) edit_commit++;
        step_key(m, white_key[step & 15u], q->b != 0);
        m->bar = bar;
        if (q->b && m->held == step) {
            bb_lane *lane = &m->pattern.lane[pad];
            /* A new hit owns its velocity. Touching an existing one never rewrites it. */
            if (!m->held_was_on) bb_lane_set_velocity(lane, step, (unsigned)q->b);
            if (!m->running) bb_inst_hear_step(m, pad, step);
        }
        break; }
    case Q_STEP_OFF: { remember(m);                                       /* SEQ without pads, B turned left: the step off, whatever it was */
        unsigned pad = bb_sound_pad((unsigned)q->a);
        if (pad != m->selected) bb_inst_select(m, pad);
        for (int i = 0; i < 3 && m->pattern.lane[pad].step[m->bar * 16u + ((unsigned)q->b & 15u)].flags & BB_STEP_ON; i++) { step_key(m, white_key[q->b & 15], 1); step_key(m, white_key[q->b & 15], 0); }
        if (!m->running) edit_commit++;
        break; }
    case Q_FX: if ((unsigned)q->a <= BB_FX) m->fx_layer = (uint8_t)q->a; break;
    case Q_KIT: { forget_history(); unsigned n = bb_inst_kit_count(); if (n) {
        bb_inst_kit(m, (unsigned)((m->kit + n * 8 + q->b) % (int)n));
        /* A factory kit replaces the controls beneath every sample.
         * Returning to the same kit later must not revive the old edits. */
        for(unsigned s=0;s<BB_SOUNDS;s++){
            kit_was[s]=0;
            layer_reset(s);
        }
    } break; }
    case Q_GROOVE: {
        if (!copy_ready(m)) break;
        forget_history();                                         /* the next groove either way, past the SONGS shelf: it is not in this version */
        int n = (int)bb_inst_groove_count(), g = (int)m->groove;
        if (q->a == 2) { if (q->b >= 1 && q->b <= n) bb_inst_groove(m, (unsigned)q->b); break; }   /* the menu's list: that one */
        for (int i = 0; n && i < n; i++) {
            const char *sh;
            g += q->b < 0 ? -1 : 1; g = g < 1 ? n : g > n ? 1 : g;
            sh = bb_factory_shelf_name(bb_factory_shelf((unsigned)g));
            if (sh[0] == 'S' && sh[1] == 'O' && sh[2] == 'N' && sh[3] == 'G') continue;
            if (q->a && m->groove && bb_factory_shelf((unsigned)g) == bb_factory_shelf(m->groove)) continue;   /* by the shelf: on to another */
            if (q->a && q->b < 0) while (g > 1 && bb_factory_shelf((unsigned)g - 1u) == bb_factory_shelf((unsigned)g)) g--;   /* going back: that shelf's first */
            bb_inst_groove(m, (unsigned)g); break;
        }
        break; }
    }
}

/* The audio flow owns this queue except during SDK 21 SAVE. The host
 * suspends audio for that event and snapshots files on return, so apply
 * outstanding edits once, without advancing transport or rendering. */
static void apply_controls(void)
{
    uint32_t a = __atomic_load_n(&asked, __ATOMIC_ACQUIRE);
    for (uint32_t r = __atomic_load_n(&answered, __ATOMIC_RELAXED); r != a;) {
        ask *q = &asks[read_slot];
        if (q->what == Q_LEVEL) {
            int v = __atomic_exchange_n(&q->b, -1, __ATOMIC_RELAXED);
            machine.pad[bb_sound_pad(q->a)].volume = (uint8_t)v;
        } else answer(q);
        if (++read_slot == ASKS) read_slot = 0;
        __atomic_store_n(&answered, ++r, __ATOMIC_RELEASE);
    }
}

/* ---- our own Editor page (editor/index.html): what it is told, and what it asks ---- */
static uint8_t page_told[10 + BB_SOUNDS * 25]; static int page_asked;
static void page_tell(void)
{
    const bb_inst *m = &machine; uint8_t b[sizeof page_told] = { 1 };
    unsigned used = bb_inst_pattern_used(m), at = m->running ? (bb_inst_pos(m) / BB_STEP_TICKS) % (m->bars * 16u) : 0xFFFFu;
    int s = bb_pad_sound(m->selected);
    b[1] = (uint8_t)bb_inst_pattern_now(m); b[2] = (uint8_t)bb_inst_pattern_cued(m); b[3] = m->bar; b[4] = m->bars; b[5] = m->running != 0;
    b[6] = (uint8_t)(s < 0 ? 0 : s); b[7] = (uint8_t)(at / 16u == m->bar ? at % 16u : 255u); b[8] = (uint8_t)used; b[9] = (uint8_t)(used >> 8);
    for (unsigned k = 0; k < BB_SOUNDS; k++) {
        unsigned lane = bb_sound_pad(k); uint8_t *o = b + 10 + k * 25; const char *name = bb_engine_at(m->pad[lane].engine)->name;
        for (unsigned i = 0; i < 8 && name && name[i]; i++) o[i] = (uint8_t)name[i];
        o[8] = m->pattern.lane[lane].mute != 0;
        for (unsigned i = 0; i < 16; i++) o[9 + i] = m->pattern.lane[lane].step[m->bar * 16u + i].flags & 3u;
    }
    if (!page_asked && !memcmp(b, page_told, sizeof b)) return;
    if (!vibe_editor_post(b, (int)sizeof b)) { memcpy(page_told, b, sizeof b); page_asked = 0; }
}

/* ---- the control flow's own ---- */
enum { PADS_STEPS, PADS_SOUNDS, PADS_PATTERNS, PADS_MUTES, PAD_MODES, PADS_LIVE };
static int shift, help, start = 1, pad_mode, cursor, fx_in, rec_held, pick;
static int seq_rec_held, stage_rec_owner=-1;
static vibe_device_info panel;
/* A pad, screen and Stage can hold the same step together. The instrument
 * edits one step at a time. Moving to another step finishes the previous
 * tap in Q_PAD. Ignore its remaining fingers until they actually lift. */
enum { STEP_SCREEN=VIBE_PADS_MAX, STEP_STAGE, STEP_OWNERS=STEP_STAGE+10 };
static uint8_t step_held[STEP_OWNERS];
static int step_target, step_count;
static void step_press(unsigned owner, int target, int velocity)
{
    if (owner>=STEP_OWNERS || step_held[owner]) return;
    if (!step_count || target!=step_target) {
        if (!put(Q_PAD,target,velocity)) return;
        if (step_count) for (unsigned i=0;i<STEP_OWNERS;i++)
            if (step_held[i]) step_held[i]=2;
        step_count=0;
        step_target=target;
    }
    step_held[owner]=1;
    step_count++;
}
static void step_release(unsigned owner)
{
    if (owner>=STEP_OWNERS) return;
    if (step_held[owner]==1 && !--step_count) put(Q_PAD,step_target,0);
    step_held[owner]=0;
}
static float turned[VE_COUNT];                              /* parts of a detent not yet a whole click */
static int clicks(int encoder, float by)
{
    float t = turned[encoder] + by; int n = (int)t;
    turned[encoder] = t - (float)n; return n;
}
static int sound_now(void) { int s = bb_pad_sound(machine.selected); return s < 0 ? 0 : s; }

/* The pad and its lamp share this mapping. Keep complete 16-step rows
 * on wide grids. Pack the remaining strip top to bottom in row order:
 * the last four columns of a 20 x 4 panel form a fifth drum's bar.
 * Narrow grids show the longest whole 1/2/4-bar group that tiles them.
 * A 4 x 4 follows the visible bar, 8 x 8 spans four bars, 8 x 16 two drums. */
static int grid_top;
static int pad_place(int id, int *sound, int *step, int now)
{
    int cols = panel.pad_cols, pads = panel.pads;
    if (id < 0 || id >= pads || !cols || id >= cols * panel.pad_rows) return 0;
    int group = 16;
    if (cols < 16) group = pads % 64 == 0 ? 64 : pads % 32 == 0 ? 32 : 16;
    int span = (pads + group - 1) / group;
    if (now < grid_top) grid_top = now;
    if (now >= grid_top + span) grid_top = now - span + 1;
    int index = id;
    if (cols > 16 && cols % 16) {
        int row = id / cols, col = id % cols, width = cols / 16 * 16;
        index = col < width ? row * width + col
                            : panel.pad_rows * width + row * (cols - width) + col - width;
    }
    *sound = grid_top + index / group;
    *step = machine.bar * 16 / group * group + index % group;
    return *sound < (int)BB_SOUNDS && *step < machine.bars * 16;
}

void vibe_on_init(float sample_rate)
{
    sync_preview_reset();
    vibe_stage(stage_pixels,1280,720,0x111111,0);
    live_clear();
    rolls_off(); chain_len=chain_on=chain_ready=was_rolling=redo=notice=0;
    fade_to=-1;forget_history();roll_rate=2;
    grid_top = 0;
    memset(step_held,0,sizeof step_held); step_count=0;
    rate = (uint32_t)(sample_rate + 0.5f); frames_run = 0; tap_started = 0;
    for (unsigned k = 0; k < BB_KEYS; k++) {
        int w = bb_key_white(k), b = bb_key_black(k);
        if (w >= 0 && w < 16) white_key[w] = (uint8_t)k;
        if (b >= 0 && b < (int)BB_SOUNDS) black_key[b] = (uint8_t)k;
    }
    bb_inst_init(&machine, bb_engine_count(), bb_engine_for_note);
    /* Let every pad sound on a downbeat. A saved set supplies its own
     * voice budget below. Leave the FM-1's shared default alone. */
    machine.polyphony = BB_SOUNDS;
    memset(scene_mix_bytes,0,sizeof scene_mix_bytes); answer_mode = auto_cued = answer_cancelled = 0;
    memset(body,0,sizeof body); memset(wire,0,sizeof wire);
    memset(layer_body,0,sizeof layer_body); memset(layer_wire,0,sizeof layer_wire);
    space_mix_level=space_decay=space_workers=early_level=0;
    space_init();
    bb_pads_init(&voice, sample_rate);
    bb_pads_set_fx(&voice, &effects);
    drain_echo = 0;
    bb_kit_load(&machine, 0); bb_inst_groove(&machine, 1);
    saved_mix_crc=take_resets=0;
    unsigned loaded_bytes = 0;
    { int n = vibe_store_read("set", kept, (int)sizeof kept);      /* what was kept last time, if it reads whole */
      if (n > 0 && bb_store_check(kept, (unsigned)n, &kept_count)) {
          if (bb_store_unpack(&machine, kept, (unsigned)n)) { loaded_bytes=(unsigned)n; project_chain(loaded_bytes); }
          else { bb_kit_load(&machine, 0); bb_inst_groove(&machine, 1); }
      }
    }
    paint_sync(&machine);
    smp_prepared = 0;
    smp_load();
    recovered_mask=restore_next=0;
    if (loaded_bytes) recover_drums(loaded_bytes);
    /* When a folder sample is lost, its replacement is the underlying
     * synth. Retire the missing sound's layers just as on explicit clear.
     * Only a valid drum backup proves which slots had borrowed controls. */
    memset(retired_layers,0,sizeof retired_layers);
    for(unsigned s=0;s<BB_SOUNDS;s++)if((take_resets|recovered_mask)&(1u<<s)){
        retired_layers[2*s]=layer_body[s];
        retired_layers[2*s+1]=layer_wire[s];
        layer_body[s]=layer_wire[s]=0;
    }
    memcpy(saved_layers,layer_body,BB_SOUNDS);
    memcpy(saved_layers+BB_SOUNDS,layer_wire,BB_SOUNDS);
    restore_pending=(recovered_mask|take_resets)!=0;
    kept_sum = seen_sum = project_sum();
    kits_start();
    params_declare();
    vibe_notes(VIBE_NOTES | VIBE_NOTES_OWN_OCTAVE); vibe_clock_out(1);   /* - and + are the bar shown (Joe, 25 December: keep), so they must not also move the keys: the low octave stays the eleven drums */
    { uint8_t s[4]; if (vibe_store_read("sync", s, 4) == 4) for (unsigned i = 0; i < 4; i++) sync_set[i] = (uint8_t)(s[i] <= sync_top(i) ? s[i] : sync_set[i]); }
    sync_tell();
    if (!vibe_device(&panel) || !panel.pad_cols) { panel.pads = 16; panel.pad_cols = panel.pad_rows = 4; }
    vf_mode(VF_ON_HOLD);                                    /* FOCUS by holding DATA or ENTER: DATA keeps its own job, the pattern */
    vibe_extras_own(1);                                     /* the encoders' pushes are ours: A pressed hears the sound */
}

/* K1-K6: SOUND ENV LFO EUCLID FX SEQ, the house's six and ours */
static const uint8_t K_PAGE[6] = { BB_PAGE_HOME, BB_PAGE_ENV, BB_PAGE_LFO, BB_PAGE_ARP, BB_PAGE_FX, BB_PAGE_SEQ };
static int kit_grid_visible(const bb_inst *m)
{
    return start && m->page != BB_PAGE_GLO && m->page != BB_PAGE_EDIT;
}
/* Two pages have a second layer, opened by pressing their key again (as IN has LISTEN): SOUND has LAYERS, a body
 * and a wire that ring with the chosen drum; SPRING has SPACE, an early room and a long one on the whole mix. */
static int snd_more, fx_more, desk;
static void open_page(int k)
{
    /* A tab names the destination, even when LIVE covers that page.
     * Keep independent Stage fingers playing. */
    int again=pad_mode!=PADS_LIVE && !start && K_PAGE[k]==BB_PAGE_HOME && input_page()==BB_PAGE_HOME;
    if(put(Q_PAGE,K_PAGE[k],0)){
        if(pad_mode==PADS_LIVE){panel_live_clear();pad_mode=PADS_STEPS;}
        snd_more=again ? !snd_more : 0;start=0;
    }
}
static int second_page(int page,int fx)                                   /* 1 LAYERS, 2 SPACE, 0 neither */
{
    if (start || desk) return 0;
    if (page == BB_PAGE_HOME && snd_more && machine.held == BB_NONE && pad_mode != PADS_LIVE) return 1;   /* Live keeps the sound's own four */
    if (page == BB_PAGE_FX && !fx_in && fx_more && fx == 1) return 2;
    return 0;
}
static int more_page(void){return second_page(machine.page,machine.fx_layer);}
/* Share display units with Stage. Project and automation values stay 7-bit. */
static unsigned layer_percent(unsigned v) { return (v * 100u + 63u) / 127u; }
static uint8_t *more_at(int w,int k)
{
    unsigned s = (unsigned)sound_now();
    if (w == 1) return k == 0 ? &layer_body[s] : k == 1 ? &layer_wire[s] : 0;
    if (w == 2) return k == 0 ? &early_level : k == 1 ? &space_mix_level : k == 2 ? &space_decay : 0;
    return 0;
}
static int param_id_at(const uint8_t *at) { for (int i = 0; i < param_count; i++) if (param_of[i].at == at) return i; return -1; }
/* SEQ, nothing held, and the step A stands on is a hit: the four knobs are that hit's */
static int cursor_step_on(void)
{
    return !start && !desk && pad_mode != PADS_LIVE && input_page() == BB_PAGE_SEQ && machine.held == BB_NONE &&
           (machine.pattern.lane[machine.selected].step[machine.bar * 16u + (unsigned)cursor].flags & BB_STEP_ON);
}
static void soft_key(int f)                                  /* F1-F6, by key or by touch: the same */
{
    /* SHIFT held: the six words change to what SHIFT does here, so nothing has to be remembered */
    if (shift) {                                             /* on every page, FX included */
        if (f == 0) put(Q_STUDIO, EDIT_CLEAR, 1);                                  /* the chosen sound's steps */
        else if (f == 1) put(Q_STUDIO, EDIT_CLEAR, 0);                             /* the whole pattern */
        else if (f == 2) put(Q_STUDIO, EDIT_UNDO, 0);
        else if (f == 3) put(Q_STUDIO, EDIT_FLAM, (int)(machine.bar * 16u) + cursor);
        else if (f == 4) put(Q_STUDIO, EDIT_SCALE, 0);
        else if (f == 5) put(Q_STUDIO, EDIT_ANSWER, 0);
        return;
    }
    if (start) {
        if (f < PAD_MODES) pad_mode = f;
        else if (f == 4 && input_page() == BB_PAGE_GLO) sync_layer = !sync_layer;   /* on GLOBAL, F5 is SYNC: the clock in and out */
        else if (f == 4) put(Q_PAGE, BB_PAGE_EDIT, 0);       /* LEVEL: the chosen sound's engine and volume */
        else { sync_layer = 0; put(Q_PAGE, input_page() == BB_PAGE_GLO ? BB_PAGE_HOME : BB_PAGE_GLO, 0); }
    } else if (input_page() == BB_PAGE_FX) {
        int again = f == 1 && !fx_in && input_fx() == 1;
        if (f <= BB_FX && !put(Q_FX, f, 0)) return;
        fx_more = again ? !fx_more : 0;   /* F2 again: SPACE */
        in_layer = f == 5 && fx_in ? !in_layer : in_layer; fx_in = f == 5;   /* F6 again: what it does with what it hears */
        if (fx_in && !in_asked) { in_asked = 1; vibe_request(VIBE_REQ_AUDIO_INPUT); }
    }
    else if (f == 4) pad_mode = PADS_LIVE;
    else if (f == 5) {                                       /* RETURN: out of Live to the steps; from any other page, to the kit, as the RETURN key */
        if (pad_mode == PADS_LIVE) { panel_live_clear(); pad_mode = PADS_STEPS; }
        else { start = 1; put(Q_PAGE, BB_PAGE_HOME, 0); }
    }
    else if (f < PAD_MODES) pad_mode = f;
}
/* the grid on the start page: eleven lanes of sixteen steps */
enum { HS_X = 6, HS_Y = 188, HS_W = 29, HS_H = 26 };   /* the kit page's sixteen steps */
enum { GRID_X = 62, GRID_Y = 72, STEP_W = 26, LANE_H = 13, SQ_X = 12, SQ_Y = 95, SQ_W = 57, SQ_H = 59 };

/* Same release reservation as panel REC. Only the original pointer
 * or an explicit Stop ends the take, even after a page change. */
static void stage_record_end(int p)
{
    if(p>=0 && p==stage_rec_owner){
        put(Q_SAMPLE,0,0);
        stage_rec_owner=-1;
    }
}
/* STOP cancels temporary playing gestures across both surfaces. */
static void stop_gestures(void)
{
    stage_record_end(stage_rec_owner);
    rolls_off();
    live_clear();
    if (pad_mode == PADS_LIVE) pad_mode = PADS_STEPS;
}
#include "kits.h"
#include "desk.h"
/* Only reconcile a complete, ordered startup bank. Partial messages,
 * different values and later automation belong to the player. */
static void reconcile_restore(unsigned id)
{
    if(!restore_pending)return;
    if(id!=restore_next){restore_pending=0;return;}
    if(++restore_next!=(unsigned)param_count)return;
    restore_pending=0;
    /* Ignore the retired sound only on an exact startup replay. */
    for(unsigned k=0;k<2*BB_SOUNDS;k++)if(retired_layers[k]){
        int i=param_id_at(k&1?&layer_wire[k/2]:&layer_body[k/2]);
        if(i>=0 && param_told[i]==retired_layers[k] && put(Q_PARAM,i,0)){
            param_told[i]=0;
            vibe_param_set(i,0);
        }
    }
    for(unsigned s=0;s<BB_SOUNDS;s++)if(recovered_mask&(1u<<s)){
        for(unsigned k=0;k<2;k++){
            int i=(int)(s*8+k); /* first two of each drum's eight parameters */
            float original=param_list[i].def;
            if((int)(param_told[i]+.5f)!=borrowed[s][k] || original==borrowed[s][k])continue;
            if(put(Q_PARAM,i,(int)original)){
                param_told[i]=original;
                vibe_param_set(i,original);
            }
        }
    }
}
/* Only retry a refused SAVE. An ordinary clock edit still waits for
 * the host to save the project. Coalesce intervening changes. */
static unsigned sync_retry;
static void save_sync(void)
{
    if (!sync_dirty) return;
    uint8_t s[4] = { sync_set[0], sync_set[1], sync_set[2], sync_set[3] };
    sync_dirty = vibe_store_write("sync", s, 4) != 0;
    sync_retry = sync_dirty ? 90u : 0;
}

void vibe_on_event(const vibe_event *e)
{
    /* One REC key, one owner. Finish automation before the visible page
     * can reinterpret the release as the end of an Audio In take. Ignore
     * auto-repeat so a page switch cannot start a second operation. */
    if(e->type==VIBE_EV_BUTTON && e->id==VB_REC){
        if(e->down && (seq_rec_held || rec_held || stage_rec_owner>=0))return;
        if(!e->down && !rec_held){
            if(seq_rec_held)put(Q_BUTTON,BB_BTN_REC,0);
            seq_rec_held=0;
            return;
        }
    }
    /* Finish the touch on its original step even behind help or focus. */
    if (e->type == VIBE_EV_TOUCH && e->id == VIBE_TOUCH_UP && step_held[STEP_SCREEN]) {
        step_release(STEP_SCREEN); return;
    }
    if (e->type == VIBE_EV_MEDIA && e->id == VIBE_MEDIA_EV_DROPPED)
        kits_dropped(e->value);
    if (e->type == VIBE_EV_MEDIA && e->id == VIBE_MEDIA_EV_SOURCES && desk == KITS)
        kit_refresh = 1;
    if(desk_event(e))return;
    if (e->type == VIBE_EV_TOUCH && e->id == VIBE_TOUCH_UP && live_screen) {
        live_screen = 0; live_publish(); return;
    }
    if (e->type == VIBE_EV_TOUCH && e->id == VIBE_TOUCH_DOWN && !help &&
        pad_mode == PADS_LIVE && !start && input_page() != BB_PAGE_FX) {
        int x = VIBE_TOUCH_X(e) - 6, y = VIBE_TOUCH_Y(e) - 72;
        if (x >= 0 && x < 468 && y >= 0 && y < 144) {
            live_screen = 1u << (4 * (y / 36) + x / 117); live_publish(); return;
        }
    }
    if (e->type == VIBE_EV_STAGE) { stage_event(e); return; }
    if (e->type == VIBE_EV_PAD && !e->down && e->id < 16 && (live_keys & (1u << e->id))) {
        live_keys &= ~(1u << e->id); live_publish(); return;
    }
    if (e->type == VIBE_EV_BUTTON && e->id == VB_PLAY && shift && machine.running) { if (e->down) put(Q_FILL, 0, 0); return; }   /* SHIFT + PLAY: a fill */
    if (e->type == VIBE_EV_BUTTON && e->down && (e->id == VB_STOP || (e->id == VB_PLAY && machine.running))) {
        stop_gestures();
    } else if (e->type == VIBE_EV_BUTTON && e->down && e->id == VB_RETURN && !help) {
        panel_rolls_off(); panel_live_clear(); if (pad_mode == PADS_LIVE) pad_mode = PADS_STEPS;
    }
    { int id, r = vf_event(e, &id);
      if (r == VF_PRESS && id >= 100 && id < 116) put(Q_STEP, menu_target(), id - 100);   /* FOCUS on one of SEQ's sixteen steps */
      if (r != VF_NO) return; }      /* FOCUS took it: DATA walks the tabs, the four values and the soft keys */
    if (e->type == VIBE_EV_SAVE) { apply_controls(); bb_inst_service(&machine); }
    switch (e->type) {
    case VIBE_EV_PAD:
        if (e->id >= VIBE_PADS_MAX || (e->id >= 16 && e->id >= panel.pads)) break;
        if (!e->down) {                                     /* release in the original mode and bank */
            step_release(e->id);
            break;
        }
        if (step_held[e->id]) break;
        if (pad_mode == PADS_LIVE) {
            if (e->id < 16) { key_depth[e->id]=strength(e->value); live_keys |= 1u << e->id; live_publish(); }
            break;
        }
        if (pad_mode == PADS_STEPS) {
            int sound, step;
            if (!pad_place(e->id, &sound, &step, menu_target())) break;
            int v = e->value > 0 ? (e->value >= 1 ? 127 : (int)(e->value * 127.0f + 0.5f)) : 100;
            step_press(e->id,sound | step << 4,v ? v : 1);
        }
        else if (pad_mode == PADS_SOUNDS) { if (e->id < BB_SOUNDS) { int v = (int)(e->value * 127.0f + 0.5f); put(Q_SELECT, e->id, 0); put(Q_HEAR, e->id, v < 1 ? 100 : v > 127 ? 127 : v); } }
        else if (pad_mode == PADS_PATTERNS) { if (e->id < 16) { pick = e->id; put(Q_PATTERN, e->id, 0); } }
        else if (e->id < BB_SOUNDS) put(Q_MUTE, e->id, 0);
        break;
    case VIBE_EV_NOTE:                                       /* below middle C the eleven sounds; from it up, the chosen sound as a tuned voice */
        if (e->down) {
            int v = (int)(e->value * 127.0f + 0.5f); v = v < 1 ? 1 : v > 127 ? 127 : v;
            if (e->id >= 60) put(Q_PLAY, e->id - 60, v);
            else if (e->id % 12 < (int)BB_SOUNDS) { put(Q_SELECT, e->id % 12, 0); put(Q_HEAR, e->id % 12, v); }
            else put(Q_HEAR, -1, v);
        }
        break;
    case VIBE_EV_CLOCK: put(Q_PULSE, 0, (int)(e->value * 1e6f)); break;   /* CLK IN: a pulse a sixteenth */
    case VIBE_EV_PEDAL:                                    /* the footswitch: a fill while it plays, the tempo tapped while it does not */
        if (e->id == VIBE_PEDAL_SWITCH && e->down) put(Q_PEDAL, 0, 0);
        break;
    case VIBE_EV_ENCODER: {
        if (e->id >= VE_COUNT) break;                        /* an encoder this panel has no job for */
        int n = clicks(e->id, e->value), seq = !start && input_page() == BB_PAGE_SEQ;
        if (!n) break;
        if (n > 64) n = 64; else if (n < -64) n = -64;
        int more = second_page(input_page(),input_fx());
        if (e->id <= VE_4 && more) {
            if(more==1){
                if(e->id<=VE_2)put(Q_LAYER_NUDGE,e->id-VE_1,n);
                break;
            }
            uint8_t *at = more_at(more,e->id - VE_1); int id = at ? param_id_at(at) : -1;
            if (id >= 0) put(Q_PARAM_NUDGE, id, n);
        } else if (e->id <= VE_4 && fx_in && !start && input_page() == BB_PAGE_FX) {
            int at = in_layer * 4 + e->id - VE_1, top = at == 4 ? 1 : at == 7 ? 2 : 127, v = (int)in_set[at] + n; in_set[at] = (uint8_t)(v < 0 ? 0 : v > top ? top : v);
            if (v > 0 && !in_asked) { in_asked = 1; vibe_request(VIBE_REQ_AUDIO_INPUT); }
        } else if (e->id <= VE_4 && start && sync_layer && input_page() == BB_PAGE_GLO) {
            int k = e->id - VE_1, v = (int)sync_set[k] + n, top = (int)sync_top((unsigned)k); sync_set[k] = (uint8_t)(v < 0 ? 0 : v > top ? top : v); sync_tell(); sync_dirty = 1;
        } else if (e->id <= VE_4) {
            if (seq && !desk && pad_mode != PADS_LIVE && !shift) put(Q_STEP_KNOB, (e->id - VE_1) | (cursor << 2), n);   /* SHIFT: the page's own (swing, quantize, grid) */
            else put(Q_KNOB, e->id - VE_1, n);
        }
        else if (e->id == VE_A) {
            if (shift) put(Q_KIT, 0, n);
            else if (seq) cursor = (cursor + 64 + n) & 15;   /* the house's SEQ without pads: A the step */
            else put(Q_SOUND_TURN, n % (int)BB_SOUNDS, 0);
        } else if (e->id == VE_B) {
            if (seq && !shift) { if (n < 0) put(Q_STEP_OFF, menu_target(), cursor); else for (int i = 0; i < n && i < 3; i++) put(Q_STEP, menu_target(), cursor); }   /* B its value: right on, accent; left off */
            else put(shift ? Q_ALGO : Q_PRESET, 0, n);
        } else if (e->id == VE_DATA) {
            if (shift) { put(Q_GROOVE, 0, n); groove_told = 90; }   /* (a host that passes SHIFT + DATA on) */
            else if (input_page() == BB_PAGE_GLO) put(Q_TEMPO, 0, n);
            else { pick = (pick + 64 + n) & 15; put(Q_PATTERN, pick, 0); }
        }
        break; }
    case VIBE_EV_BUTTON:
        if (e->id == VB_SHIFT) { shift = e->down; break; }
        if (e->id == VB_REC && fx_in && !start && input_page() == BB_PAGE_FX) {      /* on the input page REC samples the input into the chosen sound */
            if (e->down && shift) put(Q_UNSAMPLE, -1, 0);
            else if (e->down) { if (!in_asked) { in_asked = 1; vibe_request(VIBE_REQ_AUDIO_INPUT); } rec_held = 1; put(Q_SAMPLE, -1, 1); }
            else if (rec_held) { rec_held = 0; put(Q_SAMPLE, 0, 0); }
            break;
        }
        if (e->id == VB_REC && !e->down && rec_held) { rec_held = 0; put(Q_SAMPLE, 0, 0); break; }   /* let go on another page: it still ends */
        if (e->id == VB_REC) { seq_rec_held = put(Q_BUTTON, BB_BTN_REC, 1); break; }
        if ((e->id == VB_LEFT || e->id == VB_RIGHT) && shift) { if (e->down) { put(Q_GROOVE, 1, e->id == VB_RIGHT ? 1 : -1); groove_told = 90; } break; }   /* SHIFT + < / >: by the shelf */
        /* SHIFT + OCT - / +: the groove before or after (the SDK keeps SHIFT + DATA for itself: the soft keys) */
        if ((e->id == VB_OCT_DOWN || e->id == VB_OCT_UP) && shift) { if (e->down) { put(Q_GROOVE, 0, e->id == VB_OCT_UP ? 1 : -1); groove_told = 90; } break; }
        if (e->id == VB_OCT_DOWN) { put(Q_BUTTON, BB_BTN_BAR_DOWN, e->down); break; }
        if (e->id == VB_OCT_UP) { put(Q_BUTTON, BB_BTN_BAR_UP, e->down); break; }
        if (!e->down) break;
        if (e->id == VB_HOME) help = !help;
        else if (e->id == VB_RETURN) { if (help) help = 0; else { start = 1; put(Q_PAGE, BB_PAGE_HOME, 0); } }
        else if (e->id >= VB_K1 && e->id <= VB_K6) { help = 0; open_page(e->id - VB_K1); }
        else if (e->id >= VB_F1 && e->id <= VB_F6) soft_key(e->id - VB_F1);
        else if (e->id == VB_PLAY) put(Q_RUN, 0, !machine.running);
        else if (e->id == VB_STOP) put(Q_RUN, 1, 0);
        else if (e->id == VB_DATA_PUSH) { if (!start && input_page() == BB_PAGE_SEQ) put(Q_STEP, menu_target(), cursor); }
        else if (e->id == VB_X1 + 4) put(Q_HEAR, -1, 100);          /* A pressed: hear the sound */

        break;
    case VIBE_EV_SAVE: { unsigned n;
        save_sync();
        pack_len = 0; pack_ask = 0; n = project_pack();
        smp_keep(1);
        retry_set = write_project(n);
        still = 0;
        if (kit_name_wait) kit_name_save();
        edit_kept = edit_commit; kept_sum = seen_sum = project_sum(); break; }
    case VIBE_EV_EDITOR_DATA: {
        const uint8_t *b = vibe_editor_data(); int n = (int)e->value;
        if (!b || n < 1) break;
        if (b[0] == 0) page_asked = 1;
        else if (b[0] == 1 && n >= 3 && b[1] < BB_SOUNDS && b[2] < 16) {
            if (n == 3) put(Q_STEP, b[1], b[2]);
            else if (n == 5 && b[3] < BB_PATTERNS && b[4] < BB_BARS)
                put(Q_STEP, b[1], b[2] + 16*(1 + BB_BARS*b[3] + b[4]));
        }
        else if (b[0] == 2 && n >= 2 && b[1] < 16) put(Q_PATTERN, b[1], 0);
        else if (b[0] == 3) {
            int play = !machine.running;
            if (!play) stop_gestures();
            put(Q_RUN, 0, play);
        }
        else if (b[0] == 4 && n >= 2 && b[1] < BB_SOUNDS) { put(Q_SELECT, b[1], 0); put(Q_HEAR, b[1], 100); }
        else if (b[0] == 5 && n >= 2) { put(Q_BUTTON, b[1] ? BB_BTN_BAR_UP : BB_BTN_BAR_DOWN, 1); put(Q_BUTTON, b[1] ? BB_BTN_BAR_UP : BB_BTN_BAR_DOWN, 0); }
        break; }
    case VIBE_EV_PARAM:
        if (e->id < param_count) { int how = param_of[e->id].how; param_told[e->id] = e->value; param_wait[e->id] = 20;
            put(Q_PARAM, e->id, how == P_LEVEL ? (int)(e->value * 127.0f + 0.5f) : how == P_MUTE ? e->value >= 0.5f : (int)(e->value + 0.5f));
            reconcile_restore(e->id); }
        break;
    case VIBE_EV_TOUCH: {
        int x = VIBE_TOUCH_X(e), y = VIBE_TOUCH_Y(e);
        if (help) break;
        if (e->id != VIBE_TOUCH_DOWN) break;
        if (y >= 282 && y < 320 && x >= 0 && x < 480) { soft_key(x / 80); break; }   /* the house strip: y 282 to 320 (UI guide) */
        if (start && machine.page == BB_PAGE_GLO &&
            ((!sync_layer && x >= 12 && x < 468 && y >= 176 && y < 208) ||
             (sync_layer && x >= 320 && x < 480 && y >= 99 && y < 127))) {
            soft_key(4);
            break;
        }
        if (!start && machine.page==BB_PAGE_FX && !fx_in && x>=204 && x<468 && y>=140 && y<214) { put(Q_SELECT,(x-204)/24,0); break; }
        if (!start && machine.page==BB_PAGE_FX && fx_in && x>=12 && x<468 && y>=150 && y<210) {
            if(x>=336 && y>=165 && smp_len[sound_now()] && !rec_live) {
                int live = machine.running;
                int s = sound_now();
                if (live ? cue_available() : !panel_live_label) put(Q_AUDITION,s|(live<<4),(int)smp_version[s]);
            }
            break;
        }
        if (y < 30) { for (int i = 0; i < 6; i++) if (x >= tab_x[i] && x < tab_x[i + 1]) open_page(i); break; }   /* the six pages */
        if (!start && pad_mode==PADS_LIVE && input_page()==BB_PAGE_SEQ &&
            x>=HS_X && x<HS_X+16*HS_W && y>=51 && y<72){
            cursor=(x-HS_X)/HS_W;break; /* select only, never strike */
        }
        if (kit_grid_visible(&machine) && panel.pads <= 16 && pad_mode != PADS_LIVE) {      /* the kit: a drum chosen and heard, or one of its steps */
            if (y >= HS_Y - 4 && y < HS_Y + HS_H + 6) { int s = (x - HS_X) / HS_W; if (s > 15) s = 15; if (s >= 0) step_press(STEP_SCREEN, menu_target() | ((machine.bar * 16 + s) << 4), 100); }
            else if (y >= 30 && y < 164) { int best = -1, far = 44 * 44;
                for (unsigned k = 0; k < BB_SOUNDS; k++) { int fx, fy; face_place(k, &fx, &fy); int d = (x - fx) * (x - fx) + (y - fy) * (y - fy); if (d < far) { far = d; best = (int)k; } }
                if (best >= 0 && pad_mode == PADS_MUTES) put(Q_MUTE, best, 0);      /* MUTES is on: a touch on a drum silences it or brings it back, as a pad does */
                else if (best >= 0) { put(Q_SELECT, best, 0); put(Q_HEAR, best, 100); } }
            break;
        }
        if (!start && machine.page == BB_PAGE_SEQ) {         /* SEQ's two rows of eight: a press is the pad's, held for its values */
            int c = (x - SQ_X) / SQ_W, r = (y - SQ_Y) / SQ_H;
            if (x >= SQ_X && y >= SQ_Y && c < 8 && r < 2 && !step_held[STEP_SCREEN]) { int step = machine.bar * 16 + r * 8 + c; cursor = r * 8 + c; step_press(STEP_SCREEN,menu_target() | step << 4,100); }
        } else if (y >= GRID_Y && y < GRID_Y + LANE_H * (int)BB_SOUNDS && kit_grid_visible(&machine)) {
            int sound = (y - GRID_Y) / LANE_H, s = (x - GRID_X) / STEP_W;
            if (x < GRID_X) put(Q_SELECT, sound, 0);
            else if (s >= 0 && s < 16) step_press(STEP_SCREEN, sound | ((machine.bar * 16 + s) << 4), 100);
        }
        break; }
    default: break;
    }
}

/* The host's clock (a DAW, a MIDI clock, Ableton Link): given to the instrument as the MIDI clock it already follows
 * on the FM-1, twenty-four to the quarter, made from the host's own position. Start from the middle of a song lands
 * on the right step (Song Position, as Build 101). With no host clock the instrument keeps its own tempo. */
/* A CLAP beat position has 31 fractional bits. Allow one unit for hosts truncating the position
 * on both the pulse comparison and the split immediately preceding it. */
static const double beat_slop = 1.0 / 2147483648.0;
static double clock_at; static uint32_t clock_frames;
static void host_clock(double beat, int playing, int timeline, double bpm)
{
    bb_inst *m = &machine;
    /* A negative count-in has no pattern yet. Keep the 96 PPQN counter in range. */
    if (!(beat >= 0.0 && beat < 44000000.0)) playing = 0;
    if (!playing) {
        if (host_ran) { release_auto_cue(m); answer_cancelled=0; bb_inst_ext_stop(m); cancel_holds = 1; }
        host_ran = 0;
        return;
    }
    /* The incoming clock may have a different song position. Adopt it
     * directly once, without playing through the gap between sources. */
    static int last_timeline;
    /* A short loop can wrap entirely inside one MIDI clock pulse. */
    static double previous_beat;
    int wrapped = timeline && beat + beat_slop < previous_beat;
    previous_beat = beat;
    int switched = last_timeline != timeline;
    last_timeline = timeline;
    double pulse = beat * 24.0;
    if (timeline) {
        double nearest = (double)(uint32_t)(pulse + 0.5);
        if (pulse >= nearest - beat_slop * 24 && pulse <= nearest + beat_slop * 24) {
            pulse = nearest;
            beat = nearest / 24.0;
        }
    }
    /* A discontinuous host position replaces the playhead. Never clock through
     * skipped bars. The audio follower corrects its estimate without seeking. */
    if (!host_ran || switched || wrapped || (timeline && (pulse < clock_at - 1.0 || pulse >= clock_at + 2.0))) {
        release_auto_cue(m);answer_cancelled=0;
        if (m->ext) bb_inst_ext_stop(m);
        if (m->running) { bb_inst_button(m, BB_BTN_PLAY, 1); bb_inst_button(m, BB_BTN_PLAY, 0); }
        double ticks = beat * 96.0;
        uint32_t whole = (uint32_t)ticks;
        /* A loop boundary often falls between two samples. The first
         * sample on or after the boundary owns that hit, no later one. */
        double tick_per_frame = timeline && bpm >= 20 && bpm <= 999
                              ? bpm * 96.0 / (60.0 * rate) : 0.0;
        int due = ticks == whole || ticks - whole < tick_per_frame;
        if (!whole && due) chain_restart(m);
        /* A DAW seek starts a new pass. A short loop inside a fill
         * would otherwise replay it forever. Keep any new manual cue. */
        if (timeline) m->fill_now = 0;
        bb_inst_ext_start(m);
        /* A held roll follows the destination grid. Compare against
         * the preceding tick only when this sample owns the boundary.
         * At tick zero unsigned wrap gives a distinct preceding slot.
         * A new finger still gets its immediate first strike. */
        if (timeline) last_roll_tick = whole - (unsigned)due;
        m->tick = whole;
        m->due = due;
        m->ext_clocks = whole / 4u;
        clock_at = m->ext_clocks;
        bb_inst_ext_clock(m, 0);
        m->ext_phase_q8 = (uint32_t)((ticks - whole) * rate * 60.0 * 256.0);
        if (bpm >= 20 && bpm <= 999) {
            m->ext_frames = (uint32_t)(rate * 60.0 * 256.0 / (bpm * 24.0));
            clock_frames = (uint32_t)((pulse - clock_at) * m->ext_frames / 256.0);
        } else clock_frames = 0;
        host_ran = 1;
        return;
    }
    if (pulse < clock_at - 1.0) clock_at = (double)(uint32_t)pulse;
    for (int n = 0; pulse >= clock_at + 1.0 && n < 8; n++) {
        bb_inst_ext_clock(m, clock_frames); clock_frames = 0; clock_at += 1.0;
        /* The rounded Q8 period can finish just behind the host pulse.
         * Anchor the next tick here without discarding a pending note. */
        if ((timeline || fol_lock) && bpm >= 20 && bpm <= 999 && !m->due &&
            m->tick + 1u == (uint32_t)clock_at * 4u) {
            m->tick++;
            m->due = 1;
            m->ext_phase_q8 = 0;
        }
    }
}

static const char *listen_text(void)                       /* what was last heard, and the tempo it hears */
{
    static char t[28]; const char *k = ls_last == 1 ? "KICK" : ls_last == 2 ? "SNARE" : ls_last == 3 ? "HAT" : "LISTEN"; int n = 0;
    while (k[n]) { t[n] = k[n]; n++; }
    if (fol_lock && fol_shown) { t[n++] = ' '; t[n++] = ' '; vg_itoa(fol_shown / 10, t + n); while (t[n]) n++; t[n++] = '.'; t[n++] = (char)('0' + fol_shown % 10); }
    t[n] = 0; return t;
}
/* the next frames of sound, as the browser build makes them: in pieces on one grid of 64 frames from the start */
void vibe_on_audio(const float *in, float *l, float *r, int n)
{
    if(restore_pending)restore_pending=0;
    outs_block((unsigned)n);
    const vibe_transport_info *t = vibe_transport();
    double beat = t && t->has ? t->beat : 0.0, per_frame = t && t->has && t->bpm > 0.0f ? (double)t->bpm / 60.0 / (double)rate : 0.0;
    int hosted = t && t->has; static uint8_t fol_was;
    sync_block(&machine, (unsigned)n);
    if (!hosted && !fol_lock && host_ran) {
        bb_inst_ext_stop(&machine);
        cancel_holds = 1;
        machine.ext = host_ran = 0;
    }
    if (!in) in = vibe_input(0);
    { const float *two = vibe_input(1); click_own = two != 0; click_in = two ? two : in; }
    if (in && watch_input) {
        float p = 0;
        for (int i=0;i<n;i++) { float v=in[i]<0?-in[i]:in[i]; if(v>p)p=v; }
        unsigned peak=p>=1?1024u:(unsigned)(p*1024);
        if(peak>__atomic_load_n(&input_peak,__ATOMIC_RELAXED)) __atomic_store_n(&input_peak,peak,__ATOMIC_RELAXED);
    }
    listen_run_wire();
    apply_controls();
    bb_inst_service(&machine);
    jack_routes();
    if (pack_ask && !pack_len) { unsigned k = project_pack(); pack_ask = 0; pack_len = k ? k : 0xFFFFFFFFu; }
    for (int i = 0; i < n; i++) l[i] = r[i] = 0.0f;
    /* LIVE plays the complete stereo return. Keep sequencer timing per
     * slice but dispatch the four room jobs just once per normal block.
     * Flush a bounded batch even under unusually dense clock edges. */
    struct {unsigned tick; uint8_t n, running;} spans[32];
    unsigned count_spans=0, mixed=0;
    int sync_running = -1;
    for (unsigned done = 0; done < (unsigned)n;) {
        bb_hit hits[BB_LANES * 2 + BB_AUDITIONS];
        unsigned count, edge = 64u - frames_run % 64u, want = (unsigned)n - done > edge ? edge : (unsigned)n - done;
        if (click_in && !hosted && in_set[7] == 2) want = click_ahead(click_in, want);
        if (hosted) {
            double now = beat + per_frame * (double)done;
            /* Split a count-in at the first sample of the downbeat, even
             * when the host buffer straddles zero. */
            if (beat < 0 && per_frame > 0 && t->playing) {
                /* Hosts rounding or truncating to 31 fractional bits
                 * can land up to one tick before an exact sample boundary. */
                if (now >= -beat_slop && now < per_frame) now = 0;
                else if (now < 0 && now + want * per_frame >= 0) {
                    unsigned before = (unsigned)(-now / per_frame);
                    if (now + before * per_frame < -beat_slop) before++;
                    if (before && before < want) want = before;
                }
            }
            host_clock(now, t->playing, 1, t->bpm);
            /* A DAW supplies the tempo directly. Estimating it from quantised
             * block starts adds lag whenever the tempo changes. Split the
             * slice at the next clock so a boundary hit is never held back. */
            if (host_ran && t->bpm >= 20 && t->bpm <= 999) {
                machine.ext_frames = (uint32_t)(rate * 60.0 * 256.0 / (t->bpm * 24.0) + 0.5);
                double until = (clock_at + 1.0 - now * 24.0 - beat_slop * 24.0) / (per_frame * 24.0);
                if (until > 0 && until < want) {
                    unsigned nframes = (unsigned)until;
                    want = nframes + (until > nframes);
                }
            }
        }
        else if (fol_lock || fol_was) { int go = fol_lock && fol_beat >= 0.0; host_clock(fol_beat < 0.0 ? 0.0 : fol_beat, go, 0, fol_bpm); fol_was = (uint8_t)go; }
        /* What it follows moved the beat on (a pulse came early, the tempo rose): the ticks in between are played at
         * once, a frame each, so the step the pulse stands for sounds with it and not a tick or two after. */
        if (!hosted && fol_lock && machine.ext && machine.running && machine.ext_clocks && machine.tick < (machine.ext_clocks - 1u) * 4u)
            machine.ext_phase_q8 = rate * 60u * 256u - 1u;
        if (sync_running != machine.running) {
            if (machine.running) tap_started = 0;
            sync_transport(&machine);
            sync_running = machine.running;
        }
        unsigned tick = machine.tick, was_due = machine.running && machine.due;
        unsigned stretch = bb_inst_run(&machine, want, rate, hits, &count);
        if (host_ran) clock_frames += stretch;
        jacks_hits(&machine,hits,count,(int)done);
        double bpm=hosted?t->bpm:fol_lock?fol_bpm:machine.tempo;
        studio_tick(&machine,stretch,bpm,tick,(int)done);
        jacks_run(&machine,stretch,!hosted,(float)bpm,(int)done);
        sync_slice(was_due && (!machine.due || machine.tick != tick), tick - machine.pat_base, done, stretch, bpm);
        if (fol_lock) { fol_beat += fol_bpm / 60.0 / (double)rate * (double)stretch; follow_ahead(); }
        /* frames_run already advances after every stretch. Adding the
         * callback offset again dates later hits in the future. */
        for (unsigned i = 0; i < count; i++) { if (hits[i].lane < BB_PADS) { hit_at[hits[i].lane] = frames_run; hit_any |= 1u << hits[i].lane; } extra_hit(&machine,&hits[i]); if (!smp_hit(&machine, &hits[i])) bb_pads_hit(&voice, &machine, &hits[i]); }
        machine.midi = 0; machine.out_notes = 0;
        /* ANSWER by itself: in the last sixteenth of a bar the player was heard in, cue the fill that answers it. A bar that is a fill cues none, so call and answer take turns. */
        if(!machine.fill_cue)auto_cued=0;
        if(answer_cancelled && machine.tick/(16u*BB_STEP_TICKS)!=answer_cancel_bar)answer_cancelled=0;
        if (answer_mode == 2 && !answer_cancelled && !machine.fill_cue && !machine.fill_now && machine.tick % (16u * BB_STEP_TICKS) >= 15u * BB_STEP_TICKS && bb_inst_answer_ready(&machine)) {
            auto_cued=1;
            bb_inst_fill_cue(&machine);
        }
        smp_record(in ? in + done : 0, stretch); smp_render(&machine, in ? in + done : 0, stretch);
        extra_render(&machine,stretch);
        voice.ext_dry = bus_dry; voice.ext_delay = bus_delay; voice.ext_spring = bus_spring; voice.ext_phase = bus_phase;
        /* One complete turn overwrites every old echo, even on a quick
         * restart. While stopped, also drain the last drum tails: even a
         * tiny residual hit can restart self-oscillation. Render restores
         * the knob settings after each stretch. */
        if (drain_echo) {
            /* Ease the feedback down over 10 ms before the last pass. */
            if (drain_echo > BB_FX_RING)
                effects.repeat *= (float)(drain_echo - BB_FX_RING) / (float)(rate / 100u);
            else effects.repeat = 0;
            if (drain_echo > stretch) drain_echo -= stretch;
            else drain_echo = !machine.running && effects.delay_left;
        }
        bb_pads_render(&voice, &machine, l + done, r + done, stretch);
        listen_audio(in ? in + done : 0, stretch);
        spans[count_spans].tick=bb_inst_pos(&machine);
        spans[count_spans].n=(uint8_t)stretch; /* want is at most 64 */
        spans[count_spans++].running=machine.running;
        if(count_spans==32 || done+stretch==(unsigned)n){
            int frames=(int)(done+stretch-mixed);
            early_room(l+mixed,r+mixed,frames);
            space_mix(l+mixed,r+mixed,frames);
            for(unsigned i=0;i<count_spans;i++){
                live_audio(l+mixed,r+mixed,spans[i].n,spans[i].tick,spans[i].running);
                mixed+=spans[i].n;
            }
            count_spans=0;
        }
        done += stretch; frames_run += stretch;
    }
    for (int i = 0; i < n; i++) {
        float a = l[i] * 0.8f, b = r[i] * 0.8f;
        linked_peak(&a, &b, 0.8f, 0.18f);
        l[i] = a > 1.0f ? 1.0f : a < -1.0f ? -1.0f : a == a ? a : 0.0f;
        r[i] = b > 1.0f ? 1.0f : b < -1.0f ? -1.0f : b == b ? b : 0.0f;
    }
    sync_out(l, r, n); outs_send((unsigned)n);
}

/* Will's colours: pink sound, blue sequencing, yellow effects, red recording */
/* black ground, white ink; pink (209, 67, 142) and blue (3, 98, 177) from his Photoshop files, yellow Pantone 803 C,
 * red (220, 65, 49) from his Record file */
enum { INK = 0xFFFFFF, PAPER = 0x000000, SHADE = 0x1C1C1C, PINK = 0xD1438E, BLUE = 0x0362B1, YELLOW = 0xFFE800, RED = 0xDC4131, GREY = 0x8C8C8C, FAINT = 0x4A4A4A, SKY = 0x2A8FE6 };
#include "page_help.h"
static const char *const K_NAME[6] = { "SOUND", "ENV", "LFO", "EUCLID", "FX", "SEQ" };
static const uint32_t K_INK[6] = { PINK, PINK, PINK, BLUE, YELLOW, BLUE };
static const char *const PAD_NAME[PAD_MODES] = { "STEPS", "SOUNDS", "PATTS", "MUTES" };
static const char *const FX_NAME[5] = { "DELAY", "SPRING", "DIST", "PHASER", "PUMP" };

static char *short_name(const char *from, char *to, int room)
{
    int i = 0;
    for (; from && from[i] && i < room; i++) to[i] = from[i];
    to[i] = 0; return to;
}
static void steps_row(const bb_inst *m, unsigned lane, int x, int y, int w, int h, int gap, unsigned now, int chosen)
{
    for (unsigned s = 0; s < 16; s++) {
        const bb_step *st = &m->pattern.lane[lane].step[m->bar * 16u + s];
        int on = st->flags & BB_STEP_ON, sx = x + (int)s * (w + gap);
        /* the same step everywhere: a line to stand on, and a bar as tall as it is struck (ghost, soft, plain, accent) */
        int here = now == m->bar * 16u + s, top = h - 3;
        uint32_t c = m->pattern.lane[lane].mute ? 0x4A4A4A : st->flags & BB_STEP_ACCENT ? INK : chosen ? SKY : BLUE;
        vg_rect(sx, y + h - 2, w, 2, here ? INK : s % 4 == 0 ? 0x4A4A4A : 0x262626);
        if (on) {
            unsigned strike = bb_step_strike(st), parts = h >= 16 ? bb_step_ratchet(st) : 1;
            int tall = st->flags & BB_STEP_ACCENT ? top : strike == BB_STRIKE_GHOST ? (top + 3) / 4 : strike == BB_STRIKE_SOFT ? top / 2 : top * 3 / 4;
            int g2 = parts > 1 ? 2 : 0, pw = (w - g2 * ((int)parts - 1)) / (int)parts;
            for (unsigned k = 0; k < parts; k++) vg_rect(sx + (int)k * (pw + g2), y + h - 3 - tall, pw, tall, here ? INK : c);
        }
    }
}

#include "panels.h"
#include "desk_draw.h"

/* Page help leaves playing controls active. Menu help blocks new
 * pad actions, so its previous selection must not stay lit. */
static void pad_lights(const bb_inst *m, unsigned now)
{
    if (desk) {
        for (int i=0; i<panel.pads && i<VIBE_PADS_MAX; i++) vibe_led_pad(i,0,0);
        return;
    }
    /* the pads, however many the panel has */
    for (int i = 0; i < (panel.pads > 16 ? panel.pads : 16) && i < VIBE_PADS_MAX; i++) {
        uint32_t c = 0; float level = 0.0f;
        if (pad_mode == PADS_STEPS) {
            int sound, step;
            if (pad_place(i, &sound, &step, sound_now())) {
                const bb_step *st = &m->pattern.lane[bb_sound_pad((unsigned)sound)].step[step];
                int on = st->flags & BB_STEP_ON, here = now == (unsigned)step;
                c = here ? 0xFFFFFF : sound == sound_now() ? BLUE : PINK; level = here ? 1.0f : !on ? 0.0f : st->flags & BB_STEP_ACCENT ? 1.0f : 0.4f;
            }
        } else if (pad_mode == PADS_SOUNDS) { if (i < (int)BB_SOUNDS) { c = PINK; level = bb_sound_pad((unsigned)i) == m->selected ? 1.0f : 0.3f; } }
        else if (pad_mode == PADS_PATTERNS && i < 16) {
            unsigned used = bb_inst_pattern_used(m);
            c = bb_inst_pattern_now(m) == (unsigned)i ? INK : BLUE;   /* playing white, waiting or kept blue: as on the screen */
            level = bb_inst_pattern_now(m) == (unsigned)i || bb_inst_pattern_cued(m) == (unsigned)i + 1 ? 1.0f : used >> i & 1 ? 0.35f : 0.0f;
        } else if (pad_mode == PADS_MUTES && i < (int)BB_SOUNDS) { c = RED; level = m->pattern.lane[bb_sound_pad((unsigned)i)].mute ? 1.0f : 0.15f; }
        else if (pad_mode == PADS_LIVE && i < 16) {
            c = i < 4 ? PINK : i < 8 ? YELLOW : i < 12 ? INK : BLUE;
            /* Zero pressure is still a held pad. Show the strongest
             * owner on both LED buses, as on the Stage depth strip. */
            level = (live_mask >> i & 1) ? .4f + .6f * live_depth[i] / 127.f : .25f;
        }
        vibe_led_pad(i, c, level);
    }
}

static void draw_panel(uint16_t *fb)
{
    sync_host_stop();
    const bb_inst *m = &machine; char buf[24];
    int k_now = -1, big = !start && m->page == BB_PAGE_SEQ, grid = kit_grid_visible(m), grid_small = grid && panel.pads <= 16 && pad_mode != PADS_LIVE;
    watch_input = !start && m->page == BB_PAGE_FX && fx_in;
    smp_prepare();
    if (sync_retry && !--sync_retry) save_sync();
    params_tell(); keep(); keep_write(); page_tell(); smp_keep(0); kits_turn();
    if (!bb_inst_pattern_cued(m) && __atomic_load_n(&asked, __ATOMIC_RELAXED) == __atomic_load_n(&answered, __ATOMIC_ACQUIRE)) pick = (int)bb_inst_pattern_now(m);
    /* The plug-in may draw from process(). Use WASM bulk memory for
     * the black background instead of 153600 individual stores. */
    _Static_assert(PAPER==0,"bulk clear assumes black paper");
    __builtin_memset(fb,0,480*320*sizeof *fb);
    face_into(fb, 480, 320);
    unsigned now = m->running ? (bb_inst_pos(m) / BB_STEP_TICKS) % (m->bars * 16u) : 0xFFFFu;
    if (help) {
        page_help(m);
        pad_lights(m,now);
        return;
    }
    if(desk){desk_draw(fb);return;}
    vf_begin();
    if (!start) for (int i = 0; i < 6; i++) if (K_PAGE[i] == m->page) k_now = i;
    const bb_engine *eng = bb_engine_at(m->pad[m->selected].engine);

    /* the top line: the six pages in his words, the one open in its colour; the tempo in his figures */
    face_fb = fb;
    { int x = 8;
      for (int i = 0; i < 6; i++) {
        static const char *const HEAD[6] = { "SOUND", "ENV", "LFO", "EUCLID", "FX", "SEQ" };
        uint32_t c = i == k_now ? K_INK[i] : 0x707070; int w = face_word(HEAD[i], 1, x, 23, c, 1);
        if (!w) w = face_word(HEAD[i], 0, x, 23, c, 1);
        if (!w) w = vg_text(HEAD[i], x, 6, VG_MED, c, VG_LEFT);
        /* a page with a second layer says so: two short lines under its word, the one you are on lit. Press the key again for the other. */
        if (i == k_now && (i == 0 || (i == 4 && !fx_in && m->fx_layer == 1) || (i == 4 && fx_in))) {
            int second = i == 0 ? more_page() == 1 : fx_in ? in_layer : more_page() == 2, half = (w - 4) / 2;
            vg_rect(x, 27, half, 2, second ? FAINT : c); vg_rect(x + half + 4, 27, w - half - 4, 2, second ? c : FAINT);
        }
        tab_x[i] = x - 8; x += w + 18;
        vibe_label(VB_K1 + i, K_NAME[i]); vf_key(VB_K1 + i, tab_x[i], 0, w + 16, 30);
        vibe_led_button(VB_K1 + i, K_INK[i], i == k_now ? 1.0f : 0.25f);
      }
      tab_x[6] = x - 8; }
    face_small((unsigned)m->tempo, 474, 23, m->recording ? RED : INK);
    if (m->running) vg_tri(418, 9, 418, 23, 430, 16, m->recording ? RED : INK);
    if (m->running && (m->fill_cue || m->fill_now)) vg_text(m->fill_cue ? "FILL+" : "FILL", 408, 8, VG_SMALL, m->fill_cue ? YELLOW : PINK, VG_RIGHT);

    if (start && grid_small) {
        /* the kit: eleven drums, each his pair for its kind, moving on its own hits; under each its bar as sixteen
         * dots. The chosen one is in full colour and its sixteen steps stand below, a finger wide. */
        uint32_t ms_now = (uint32_t)((uint64_t)frames_run * 1000u / rate);
        for (unsigned sound = 0; sound < BB_SOUNDS; sound++) {
            unsigned lane = bb_sound_pad(sound), age = 0xFFFFu; int x, y, chosen = lane == m->selected, mute = m->pattern.lane[lane].mute;
            face_place(sound, &x, &y);
            if (hit_any >> lane & 1u) { uint32_t a = ms_now - (uint32_t)((uint64_t)hit_at[lane] * 1000u / rate); age = a > 60000u ? 60000u : a; }
            uint32_t c = mute ? 0x333333 : age < 70u ? INK : chosen ? PINK : vg_mix(PAPER, PINK, 0.45f);
            if (chosen) vg_rect(x - 31, y + 39, 66, 2, PINK);   /* the chosen drum: full colour and a line under its bar */
            face_figure(bb_engine_at(m->pad[lane].engine)->kind, (float)x, (float)y, 0.38f, mute ? 0xFFFFu : age, c);
            for (unsigned s = 0; s < 16; s++) {
                const bb_step *st = &m->pattern.lane[lane].step[m->bar * 16u + s]; int on = st->flags & BB_STEP_ON;
                int dx = x - 31 + (int)s * 4 + (int)(s / 4u);
                vg_rect(dx, y + 32, 2, on ? 4 : 2, now == m->bar * 16u + s ? INK : !on ? 0x2A2A2A : mute ? FAINT : st->flags & BB_STEP_ACCENT ? INK : chosen ? SKY : BLUE);
            }
        }
        if (groove_told && m->groove) {
            char t[40]; const char *a = bb_factory_shelf_name(bb_factory_shelf(m->groove)), *b = bb_factory_name(m->groove); unsigned k = 0;
            while (*a && k < 14) t[k++] = *a++;
            t[k++] = ' '; t[k++] = '/'; t[k++] = ' ';
            while (*b && k < 38) t[k++] = *b++;
            t[k] = 0; groove_told--;
            vg_text(t, 8, 170, VG_SMALL, SKY, VG_LEFT);
        } else { int kw = kits_name() ? face_text(kits_name(), 8, 168, FACE_WORD | FACE_ASIS, GREY, 0) : vg_text(bb_inst_kit_name(m), 8, 170, VG_SMALL, GREY, VG_LEFT); vg_text("+", 14 + kw, 170, VG_SMALL, INK, VG_LEFT); }   /* a tap here: the menu */
        if (smp_len[sound_now()]) {                        /* a sampled sound says so: the drum beneath is not what plays */
            static const char *const ROLE[BB_SOUNDS] = { "Kick", "Snare", "Rim", "Clap", "Closed hat", "Open hat", "Low tom", "Mid tom", "High tom", "Cymbal", "Ride" };
            char t[32]; unsigned k = 0; const char *r = ROLE[sound_now()], *w = "  /  sample";
            while (*r) t[k++] = *r++;
            while (*w) t[k++] = *w++;
            t[k] = 0; vg_text(t, 240, 170, VG_SMALL, INK, VG_CENTER);
        } else {                                           /* and whose it is, quietly beside it: B's next engine is often the same name from another machine */
            int nw = vg_text(eng->name, 240, 170, VG_SMALL, INK, VG_CENTER);
            if (eng->from && eng->from[0]) vg_text(eng->from, 240 + nw / 2 + 8, 170, VG_SMALL, GREY, VG_LEFT);
        }
        { char t[24] = "P"; char *q = t + 1; vg_itoa((int)bb_inst_pattern_now(m) + 1, q); while (*q) q++;
          *q++ = ' '; *q++ = ' '; *q++ = 'B'; *q++ = 'A'; *q++ = 'R'; *q++ = ' '; vg_itoa(m->bar + 1, q); while (*q) q++; *q++ = '/'; vg_itoa((int)m->bars, q);
          vg_text(t, 472, 170, VG_SMALL, bb_inst_pattern_cued(m) ? SKY : GREY, VG_RIGHT); }
        const bb_lane *ln = &m->pattern.lane[m->selected];
        for (int i = 0; i < 16; i++) {
            unsigned at = m->bar * 16u + (unsigned)i; const bb_step *st = &ln->step[at]; int on = st->flags & BB_STEP_ON, x = HS_X + i * HS_W + (i / 4) * 2;
            int here = now == at, w = HS_W - 4, top = HS_H - 3;
            vg_rect(x, HS_Y + HS_H - 2, w, 2, here ? (m->recording ? RED : INK) : i % 4 == 0 ? 0x4A4A4A : 0x262626);
            if (on) {
                unsigned strike = bb_step_strike(st), parts = bb_step_ratchet(st);
                int tall = st->flags & BB_STEP_ACCENT ? top : strike == BB_STRIKE_GHOST ? top / 4 : strike == BB_STRIKE_SOFT ? top / 2 : top * 3 / 4;
                int g2 = parts > 1 ? 2 : 0, pw = (w - g2 * ((int)parts - 1)) / (int)parts;
                for (unsigned k = 0; k < parts; k++) vg_rect(x + (int)k * (pw + g2), HS_Y + HS_H - 3 - tall, pw, tall, here ? INK : ln->mute ? FAINT : st->flags & BB_STEP_ACCENT ? INK : SKY);
                if (st->flags & BB_STEP_FLAM) vg_rect(x, HS_Y + HS_H - 3 - tall - 4, w / 3, 2, SKY);
            }
        }
    } else
    if (pad_mode == PADS_LIVE && !start && m->page != BB_PAGE_FX) {
        if(m->page==BB_PAGE_SEQ){
            /* A and B still edit the sequence during performance. */
            steps_row(m,m->selected,HS_X,52,HS_W-4,14,4,now,1);
            vg_rect(HS_X+cursor*HS_W,68,HS_W-4,2,PINK);
        }
        for (int i=0;i<16;i++) {
            int x=6+117*(i%4),y=72+36*(i/4),on=live_mask>>i&1;
            uint32_t c=i<4?SKY:i<8?YELLOW:i<12?GREY:PINK;     /* four rows: repeats (blue, sequencing), the gate, the picture, the tone (pink, sound) */
            vg_rect(x+3,y+31,106,1,0x262626);
            if(on)vg_rect(x+3,y+27,106*live_depth[i]/127,3,i>=8&&i<12?INK:c);   /* held: white, its line as deep as it is pressed */
            vg_text(live_label[i],x+56,y+6,VG_MED,on?INK:c,VG_CENTER);
        }
    } else if (grid) {                                             /* the whole kit: eleven lanes of sixteen steps */
        for (unsigned sound = 0; sound < BB_SOUNDS; sound++) {
            unsigned lane = bb_sound_pad(sound);
            int y = GRID_Y + (int)sound * LANE_H, chosen = lane == m->selected;
            if (chosen) vg_rect(0, y - 1, 480, LANE_H, SHADE);
            vg_text(short_name(bb_engine_at(m->pad[lane].engine)->name, buf, 8), 4, y - 2, VG_SMALL, m->pattern.lane[lane].mute ? 0x4A4A4A : smp_len[sound] ? PINK : chosen ? INK : GREY, VG_LEFT);
            steps_row(m, lane, GRID_X, y, STEP_W - 4, LANE_H - 3, 4, now, chosen);
        }
    } else if (big) {                                       /* SEQ: the chosen sound's bar as two rows of eight, a finger wide (Codex's study, 25 December) */
        const bb_lane *ln = &m->pattern.lane[m->selected];
        vg_text(eng->name, 12, 72, VG_MED, INK, VG_LEFT);
        if (m->held != BB_NONE) { char t[12] = "STEP "; vg_itoa((int)(m->held % 16u) + 1, t + 5); vg_text(t, 468, 72, VG_MED, PINK, VG_RIGHT); }
        else { char t[12] = "BAR "; vg_itoa(m->bar + 1, t + 4); vg_text(t, 468, 72, VG_MED, GREY, VG_RIGHT); }
        for (int i = 0; i < 16; i++) {
            unsigned at = m->bar * 16u + (unsigned)i; const bb_step *st = &ln->step[at];
            int x = SQ_X + (i % 8) * SQ_W + 3, y = SQ_Y + (i / 8) * SQ_H + 3, w = SQ_W - 6, h = SQ_H - 6, on = st->flags & BB_STEP_ON;
            /* a step is a bar as tall as it is struck: ghost, soft, plain, accent. No box, no number: the beat is marked beneath. */
            int here = now == at, base = y + h - 20, top = h - 26;
            uint32_t ink = ln->mute ? 0x4A4A4A : st->flags & BB_STEP_ACCENT ? INK : SKY;
            vg_rect(x, base, w, 2, here ? (m->recording ? RED : INK) : i % 4 == 0 ? 0x4A4A4A : 0x262626);
            if (on) {
                unsigned strike = bb_step_strike(st), parts = bb_step_ratchet(st);
                int tall = st->flags & BB_STEP_ACCENT ? top : strike == BB_STRIKE_GHOST ? top / 4 : strike == BB_STRIKE_SOFT ? top / 2 : top * 3 / 4;
                int gap = parts > 1 ? 3 : 0, pw = (w - gap * ((int)parts - 1)) / (int)parts;
                for (unsigned k = 0; k < parts; k++) vg_rect(x + (int)k * (pw + gap), base - 2 - tall, pw, tall, here ? INK : ink);
                if (st->flags & BB_STEP_FLAM) vg_rect(x, base - 2 - tall - 4, w / 3, 2, ink);     /* a flam: a short mark before the bar */
            }
            if (i % 4 == 0) face_small((unsigned)(m->bar * 4u) + (unsigned)i / 4u + 1u, x + 8, base + 19, here ? INK : 0x5A5A5A);
            if (m->held == at) vg_rect(x, base + 3, w, 2, PINK);
            else if (cursor == i) vg_rect(x, base + 3, w, 2, INK);
            vf_button(100 + i, x, y, w, h);
        }
    } else if (start && m->page == BB_PAGE_GLO) {
        panel_global(fb, m, sync_layer);
    } else {                                                /* a page about the chosen sound */
        /* one sound: at the left his figure for it (or the page's own: the envelope, the wave, the rhythm's shape),
         * at the right its name in his lettering, where it came from, and its bar */
        int w = name_width(eng->name), wide = m->page == BB_PAGE_FX && fx_in, nx = wide ? 240 : 336;
        uint32_t ms_now = (uint32_t)((uint64_t)frames_run * 1000u / rate); unsigned age = 0xFFFFu;
        if (hit_any >> m->selected & 1u) { uint32_t a = ms_now - (uint32_t)((uint64_t)hit_at[m->selected] * 1000u / rate); age = a > 60000u ? 60000u : a; }
        if (w > 0 && w <= (wide ? 470 : 270)) name_draw(fb, eng->name, nx - w / 2, wide ? 44 : 50, INK);
        else vg_text(short_name(eng->name, buf, 14), nx, wide ? 56 : 62, VG_BIG, INK, VG_CENTER);
        if (!wide) {
            vg_text(eng->from, nx, 108, VG_SMALL, GREY, VG_CENTER);
            if (m->page == BB_PAGE_ENV) panel_env(m);
            else if (m->page == BB_PAGE_LFO && !m->lfo_layer) panel_lfo(m);
            else if (m->page == BB_PAGE_ARP) panel_euclid(m, now);
            else face_figure(eng->kind, 100.0f, 122.0f, 0.62f, age, m->page == BB_PAGE_FX ? YELLOW : age < 70u ? INK : PINK);
        }
        if (m->page == BB_PAGE_FX) vg_text(fx_in ? (in_layer ? listen_text() : "AUDIO IN") : more_page() == 2 ? "SPACE" : FX_NAME[m->fx_layer > 4 ? 4 : m->fx_layer], nx, wide ? 104 : 128, VG_BOLD, YELLOW, VG_CENTER);
        if (more_page() == 1) vg_text("LAYERS", nx, 128, VG_BOLD, PINK, VG_CENTER);
        if (m->page == BB_PAGE_GLO) { char t[8]; vg_itoa(m->tempo, t); w = bpm_width(t); bpm_draw(fb, t, nx - w / 2, 140, INK); }
        else if (m->page == BB_PAGE_FX && fx_in) panel_input((unsigned)sound_now());
        else if (m->page == BB_PAGE_FX) panel_sends(m);
        else steps_row(m, m->selected, 204, 160, 13, 22, 4, now, 1);
    }

    /* the four values, in the four columns the host turns by a drag */
    const char *names[BB_PARAMS];
    bb_engine_param_names(m->pad[m->selected].engine, names);
    for (unsigned k = 0; k < 4; k++) {
        int x = 10 + (int)k * 115;
        static const char *const IN_NAME[8] = { "LEVEL", "DELAY", "SPRING", "PHASER", "TRIGGER", "SENS", "DUCK", "FOLLOW" };
        int in_page = fx_in && !start && m->page == BB_PAGE_FX, sy_page = start && sync_layer && m->page == BB_PAGE_GLO;
        static const char *const SY_NAME[4] = { "CLK IN", "GATE", "DIN", "PULSE" }, *const FOL[3] = { "OFF", "BEAT", "CLICK" };
        static const char *const SEQ_NAME[4] = { "SWING", "QUANTIZE", "GRID", "" };
        const char *name = in_page ? IN_NAME[in_layer * 4 + k] : m->page == BB_PAGE_SEQ && m->held == BB_NONE ? SEQ_NAME[k] : bb_inst_knob_name(m, k, names), *text = in_page ? (in_layer && k == 0 ? (in_set[4] ? "ON" : "OFF") : in_layer && k == 3 ? FOL[in_set[7] < 3 ? in_set[7] : 0] : 0) : bb_inst_knob_text(m, k);
        unsigned max = in_page ? 127u : bb_inst_knob_max(m, k), v = in_page ? in_set[in_layer * 4 + k] : bb_inst_knob_value(m, k);
        if (sy_page) { name = SY_NAME[k]; text = sync_text(k); max = sync_top(k); v = sync_set[k]; }
        int more = more_page();
        if (more) { static const char *const MORE_NAME[2][4] = { { "BODY", "WIRE", "", "" }, { "EARLY", "MIX", "TAIL", "" } };
            const uint8_t *at = more_at(more,(int)k); name = MORE_NAME[more - 1][k]; text = 0; max = 100; v = at ? layer_percent(*at) : 0; }
        int own_step = cursor_step_on() && !shift;
        if (own_step) {                                       /* the cursor step's own four, read as the core reads a held step's */
            static const char *const held[4] = {"SLIDE", "ROLL", "ODDS", "NUDGE"}; static char cyc[4];
            const bb_lane *ln = &m->pattern.lane[m->selected]; unsigned at = m->bar * 16u + (unsigned)cursor; const bb_step *st = &ln->step[at];
            unsigned kind = st->cond & 0xE0u;
            name = held[k]; text = 0; max = k == 0 ? 1 : k == 1 ? 4 : 100;
            v = k == 0 ? bb_lane_slide(ln, at) : k == 1 ? bb_step_ratchet(st) : k == 2 ? (kind == BB_COND_CHANCE ? ((st->cond & 31u) * 100u + 16u) / 32u : 100u) : (unsigned)(50 + st->nudge * 4);
            if (k == 2 && (kind == BB_COND_CYCLE || kind == (7u << 5))) { cyc[0] = (char)('1' + (st->cond >> 3 & 3u) + (kind == BB_COND_CYCLE ? 0 : 4)); cyc[1] = ':'; cyc[2] = (char)('2' + (st->cond & 7u)); cyc[3] = 0; text = cyc; }
        }
        if (m->page == BB_PAGE_LFO && !m->lfo_layer && m->held == BB_NONE) {
            static const char *const shape[] = {"TRI", "SQUARE", "RAMP", "RANDOM"};
            static const char *const dest[] = {"PITCH", "DECAY", "EMPH", "LEVEL", "MORE 1", "MORE 2", "MORE 3", "MORE 4"};
            if (k == 1 && m->lfo_shape < 4) text = shape[m->lfo_shape];
            if (k == 3 && m->pad[m->selected].lfo_to < 8) text = dest[m->pad[m->selected].lfo_to];
        }
        x = 60 + (int)k * 120;                                /* his word over his number, a column to each knob */
        uint32_t ink = m->held != BB_NONE || own_step ? PINK : INK;
        if (name && name[0] && !face_word(name, 0, x, 243, GREY, 0)) face_text(name, x, 223, FACE_PARAM, GREY, 1);
        if (text && text[0] >= '0' && text[0] <= '9' && !text[1 + (text[1] >= '0' && text[1] <= '9')]) face_number((unsigned)(text[1] ? (text[0] - '0') * 10 + text[1] - '0' : text[0] - '0'), x, 251, ink);
        else if (text && own_step && text[1] == ':') {          /* a cycle, 1:2: two of his numbers and two dots between, at the size of every other value */
            face_number((unsigned)(text[0] - '0'), x - 20, 251, ink); face_number((unsigned)(text[2] - '0'), x + 20, 251, ink);
            vg_rect(x - 1, 258, 3, 3, ink); vg_rect(x - 1, 268, 3, 3, ink);
        }
        else if (text) { if (!face_word(text, 0, x, 274, ink, 0)) face_text(text, x, 254, FACE_PARAM, ink, 1); }
        else if (name && name[0]) face_number(v, x, 251, ink);
        char value[4]={(char)('0'+v/100%10),(char)('0'+v/10%10),(char)('0'+v%10),0};
        vibe_link_encoder(VE_1+(int)k,name?name:"",text?text:value+(v>=100?0:v>=10?1:2));
        vibe_led_ring(VE_1 + (int)k, max ? (float)v / (float)max : 0.0f, 0); vf_encoder(VE_1 + (int)k, x - 52, 222, 104, 62);
    }

    /* F1-F6: captions on the display, right above the keys */
    for (int f = 0; f < 6; f++) {
        const char *cap = ""; int lit = 0;
        if (shift) { static const char *const SCALE[BB_TUNED_SCALES + 1] = { "SCALE", "SEMI", "MAJOR", "MINOR", "MIN 5", "MAJ 5", "DORIAN", "PHRYG" };
            static const char *const SH[4] = { "CLEAR", "CLEAR ALL", "UNDO", "FLAM" };
            cap = f < 4 ? (f == 2 && redo ? "REDO" : SH[f]) : f == 4 ? SCALE[m->tuned <= BB_TUNED_SCALES ? m->tuned : 0] : answer_mode == 2 ? "ANS AUTO" : "ANSWER"; lit = f == 4 ? m->tuned != 0 : f == 5 && answer_mode != 0; }
        else if (!start && m->page == BB_PAGE_FX) { if (f < 5) { cap = f == 1 && more_page() == 2 ? "SPACE" : FX_NAME[f]; lit = !fx_in && m->fx_layer == f; } else { cap = fx_in && in_layer ? "LISTEN" : "IN"; lit = fx_in; } }
        else if (f < PAD_MODES) { cap = PAD_NAME[f]; lit = pad_mode == f; }
        else if (!start) { cap = f == 4 ? "LIVE" : "RETURN"; lit = f == 4 && pad_mode == PADS_LIVE; }
        else if (start) { cap = f == 4 ? (m->page == BB_PAGE_GLO ? "SYNC" : "LEVEL") : "GLOBAL"; lit = f == 4 ? m->page == BB_PAGE_EDIT || (m->page == BB_PAGE_GLO && sync_layer) : m->page == BB_PAGE_GLO; }
        { int w = vg_text(cap, f * 80 + 40, 296, VG_BOLD, lit ? INK : GREY, VG_CENTER);
          if (lit) vg_rect(f * 80 + 40 - w / 2, 287, w, 2, k_now < 0 ? INK : K_INK[k_now]); }
        vibe_label(VB_F1 + f, shift && f == 1 && cap[0] == 'C' ? "CLR ALL" : cap); if (cap[0]) vf_key(VB_F1 + f, f * 80 + 1, 282, 78, 38);
    }

    vf_end(RED);
    pad_lights(m,now);
}

/* Only show a refusal reported by the host. Silence is not proof of
 * durable storage. Leave the transport, tempo and knob legends visible. */
static void save_warning(int x, int y)
{
    if (!retry_set && !sync_retry && !kit_name_wait && !sample_refused) return;
    const char *text = "SAVE RETRY";
    int w = face_text_w(text, FACE_WORD) + 12;
    vg_rect(x-w/2, y, w, 20, YELLOW);
    face_text(text, x, y+2, FACE_WORD, PAPER, VG_CENTER);
}
#include "stage.h"

/* Link keeps the whole panel in proportion. Bottom strip shows position and activity. */
void vibe_on_draw(uint16_t *fb)
{
    static uint16_t link[240*240];
    draw_panel(fb);
    save_warning(240, 31);
    static const char *const titles[]={"","SOUND","PATTERNS","COPY","ROLLS","KITS","GROOVES"};
    static const char *const pages[BB_PAGES]={"SOUND","SEQ","EUCLID","ENVELOPE","LFO","EDIT","GLOBAL","FX"};
    vibe_link_page(help?"HELP":desk>=1&&desk<=GROOVES?titles[desk]:start?"KIT":pad_mode==PADS_LIVE?"LIVE":more_page()==1?"LAYERS":more_page()==2?"SPACE":machine.page<BB_PAGES?pages[machine.page]:"BIG BEAT");
    if(!help&&!desk){
        int step=machine.page==BB_PAGE_SEQ&&!start;
        vibe_link_encoder(VE_A,shift?"KIT":step?"STEP":"SOUND","");
        vibe_link_encoder(VE_B,shift?"ENGINE":step?"VALUE":"PRESET","");
        vibe_link_encoder(VE_DATA,shift?"GROOVE":machine.page==BB_PAGE_GLO?"TEMPO":"PATTERN","");
    }
    /* Average the same four RGB565 pixels as before. Most of the panel
     * is black. Clear once, skip four output pixels at a time where
     * both source rows are blank. Fixed-size copies allow unaligned loads. */
    __builtin_memset(link,0,sizeof link);
    for(unsigned y=0;y<160;y++)for(unsigned x=0;x<240;x+=4){
        const uint16_t *p=fb+960*y+2*x;
        uint64_t a,b,c,d;
        __builtin_memcpy(&a,p,8); __builtin_memcpy(&b,p+4,8);
        __builtin_memcpy(&c,p+480,8); __builtin_memcpy(&d,p+484,8);
        if(!(a|b|c|d))continue;
        for(unsigned i=0;i<4;i++,p+=2){
            unsigned rb=(p[0]&0xf81f)+(p[1]&0xf81f)+(p[480]&0xf81f)+(p[481]&0xf81f);
            unsigned g=(p[0]&0x7e0)+(p[1]&0x7e0)+(p[480]&0x7e0)+(p[481]&0x7e0);
            link[y*240+x+i]=(uint16_t)(((rb>>2)&0xf81f)|((g>>2)&0x7e0));
        }
    }
    face_into(link,240,240);
    unsigned pos=bb_inst_pos(&machine)/BB_STEP_TICKS%16;
    for(unsigned i=0;i<16;i++)for(int y=166;y<171;y++)for(int x=0;x<12;x++)
        link[y*240+i*15+x]=ink565(machine.running&&pos==i?PINK:GREY);
    face_text(machine.running?"PLAY":"STOP",6,180,FACE_PARAM,machine.running?BLUE:INK,0);
    face_text(machine.recording?"REC":"",160,180,FACE_PARAM,PINK,0);
    for(unsigned i=0;i<BB_SOUNDS;i++){
        unsigned p=bb_sound_pad(i);
        int active=(hit_any&(1u<<p)) && frames_run-hit_at[p]<rate/10;
        for(int y=214;y<230;y++)for(int x=0;x<16;x++)
            link[y*240+i*21+x+5]=ink565(active?PINK:machine.selected==p?BLUE:GREY);
    }
    face_into(fb,480,320);
    vibe_link_screen(link);
}
