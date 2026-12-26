/* SPDX-License-Identifier: GPL-3.0-only */
/* Session tools. Pattern changes use the existing bank and transport. */
#include "../../core/bb_patterns.h"
unsigned vibe_listed_kind(unsigned engine);
enum { EDIT_UNDO, EDIT_TURN, EDIT_COPY, EDIT_KEEP, EDIT_FADE, EDIT_ENGINE,
       EDIT_LOCK, EDIT_SLICE, EDIT_CHAIN, EDIT_CHAIN_RUN, EDIT_BLEND, EDIT_CLEAR, EDIT_FLAM, EDIT_SCALE, EDIT_ANSWER, EDIT_CIRCLE };
/* Audio-owned. Reuse the two old pattern buffers for the two most recently
 * edited slots. Visiting a slot never evicts an edit. Only the label is shared. */
static bb_pattern undo_pattern[2];
static int undo_owner[2], undo_recent, history_slot;
static unsigned char undo_reversed[2];
static _Atomic int redo, notice;
static int clear_pin;     /* audio only: the bar shown is held at 1 after a clear, until the new length is taken */
static int cursor_edit;   /* audio only: the step whose knobs were last turned from SEQ's cursor (0 none) */
/* Keep the full revision on each finger, and a byte in the queue for
 * moves already posted when a pattern change takes effect. */
static _Atomic unsigned paint_epoch;
static unsigned paint_pattern;
static unsigned clear_epoch; /* audio only, epoch just after a whole-pattern clear */
static void paint_sync(const bb_inst *m)
{
    if(paint_pattern!=m->pat_now){paint_pattern=m->pat_now; ++paint_epoch;}
}
enum { CHAIN_WAIT=1, CHAIN_PLAYING=2 };
static _Atomic unsigned chain[8], chain_len, chain_at, chain_on, chain_bar, chain_ready;
static unsigned roll_rate=2;
static _Atomic unsigned rolls, roll_value[11];
static unsigned last_roll_tick, was_rolling;
static int fade_to=-1;
static double fade_phase;
/* UI only. One hold per pad, panel touch or Stage finger, oldest first.
 * The last finger on a drum takes over until it lifts. Publish rate and
 * velocity together so the audio thread never combines different holds. */
enum { ROLL_SCREEN=11, ROLL_STAGE=12, ROLL_OWNERS=ROLL_STAGE+10 };
typedef struct { uint8_t owner, drum, rate, velocity, strike; } roll_hold;
static roll_hold holds[ROLL_OWNERS];
static unsigned hold_count;
static void rolls_publish(void)
{
    unsigned bits=0;
    for(unsigned i=hold_count;i;){
        roll_hold h=holds[--i];
        unsigned bit=1u<<h.drum;
        if(bits&bit)continue;
        roll_value[h.drum]=(h.rate<<8)|h.velocity;
        bits|=bit;
    }
    rolls=bits;
}
static int roll_remove(unsigned owner)
{
    for(unsigned i=0;i<hold_count;i++)if(holds[i].owner==owner){
        --hold_count;
        for(;i<hold_count;i++)holds[i]=holds[i+1];
        return 1;
    }
    return 0;
}
static int roll_up(unsigned owner)
{
    if(!roll_remove(owner))return 0;
    rolls_publish();
    return 1;
}
static void roll_down(unsigned owner,unsigned drum,unsigned velocity)
{
    if(owner>=ROLL_OWNERS || drum>=11)return;
    roll_remove(owner);
    holds[hold_count++]=(roll_hold){owner,drum,roll_rate,velocity,velocity};
    rolls_publish();
}
/* Aftertouch adds headroom above the pad strike. Zero returns to
 * that strike. Never re-order holds or let a pad alter a Stage finger. */
static int roll_pressure(int pad,unsigned pressure)
{
    int matched=0, changed=0;
    for(unsigned i=0;i<hold_count;i++){
        roll_hold *h=&holds[i];
        if(h->owner>=ROLL_SCREEN || (pad>=0 && (int)h->owner!=pad))continue;
        unsigned v=h->strike+((127u-h->strike)*pressure+63u)/127u;
        matched=1;
        if(h->velocity!=v){h->velocity=(uint8_t)v;changed=1;}
    }
    if(changed)rolls_publish();
    return matched;
}
/* Panel navigation must not release a finger still held on Stage. */
static void panel_rolls_off(void)
{
    unsigned n=0;
    for(unsigned i=0;i<hold_count;i++)
        if(holds[i].owner>=ROLL_STAGE)holds[n++]=holds[i];
    hold_count=n;
    rolls_publish();
}
static void rolls_off(void)
{
    hold_count=0;
    rolls=0;
}
static int in_take;
static int history_index(unsigned slot)
{
    return undo_owner[0]==(int)slot ? 0 : undo_owner[1]==(int)slot ? 1 : -1;
}
static void forget_history(void)
{
    undo_owner[0]=undo_owner[1]=history_slot=-1;
    undo_recent=in_take=redo=cursor_edit=0;
}
static void remember(bb_inst *m)
{
    int i=history_index(m->pat_now);
    if(i<0)i=undo_recent^1;
    undo_recent=i;undo_owner[i]=history_slot=m->pat_now;
    undo_pattern[i]=m->pattern;
    in_take=undo_reversed[i]=redo=notice=0;cursor_edit=0;
}
static void sync_circle(bb_inst *m)
{
    if(m->page!=BB_PAGE_ARP)return;
    const uint8_t *e=m->pattern.euclid[m->selected];
    unsigned n=bb_euclid_steps(&m->pattern,m->selected);
    m->e_steps=n;m->e_hits=e[0]>n?n:e[0];m->e_rotate=e[2]%n;
}
static void undo_edit(bb_inst *m)
{
    int i=history_index(m->pat_now);
    if(i<0){notice=1;return;}
    undo_recent=i;in_take=cursor_edit=0; /* a new turn after Undo must replace the redo snapshot */
    bb_pattern *saved=&undo_pattern[i];
    for(unsigned l=0;l<BB_LANES;l++)saved->lane[l].mute=m->pattern.lane[l].mute;
    /* Swap in small pieces. Never put an entire pattern on the audio stack. */
    unsigned char *a=(unsigned char *)&m->pattern,*b=(unsigned char *)saved,tmp[64];
    for(unsigned at=0;at<sizeof *saved;at+=sizeof tmp){
        unsigned n=sizeof *saved-at<sizeof tmp ? sizeof *saved-at : sizeof tmp;
        memcpy(tmp,a+at,n);memcpy(a+at,b+at,n);memcpy(b+at,tmp,n);
    }
    undo_reversed[i]^=1;redo=undo_reversed[i];
    /* Persist stopped Undo and Redo as promptly as the original hit. */
    if (!m->running) edit_commit++;
    m->held=BB_NONE;m->undo.have=0;bb_inst_steps_edited(m);
}
/* Start history on the first recorded note, never just for arming REC.
 * A manual edit or pattern change starts a new undo group. */
/* ANSWER (SHIFT + F6): the fill that answers what was just played by hand. 1: when a fill is cued. 2: by itself,
 * at the end of any bar with one to eight hits by hand in it, and never two bars running. Not kept with the set. */
static uint8_t answer_mode, auto_cued, answer_cancelled;
static uint32_t answer_cancel_bar;
static void release_auto_cue(bb_inst *m)
{
    if(auto_cued)m->fill_cue=0;
    auto_cued=0;
}
static void studio_note(bb_inst *m,unsigned note,unsigned velocity)
{
    if(m->running && m->recording && velocity && (!in_take || history_slot!=m->pat_now)){
        remember(m);
        in_take=1;
    }
    bb_inst_note(m,note,velocity);
}
/* Eight slices need two source frames each. Check before smp_hit
 * replaces a ringing voice or closes its paired open hat. */
static int slice_ready(unsigned len,unsigned lo,unsigned hi)
{
    return hi>lo && hi<=1024 && (hi-lo)*len>=16u*1024u;
}
static void play_hit(bb_inst *m,unsigned sound,unsigned v,int slice)
{
    unsigned lane=bb_sound_pad(sound);
    bb_hit h={.lane=lane,.velocity=v,.slide_pitch=BB_LOCK_KEEP};
    memset(h.lock,BB_LOCK_KEEP,sizeof h.lock);
    if(slice>=0){
        unsigned lo=trim_lo[sound],hi=trim_hi[sound]?trim_hi[sound]:1024;
        unsigned len=smp_len[sound];
        if(!slice_ready(len,lo,hi) || !smp_hit(m,&h))return;
        smp_v[sound].at=(float)((lo*8+(hi-lo)*slice)*len/8192);
        smp_v[sound].end=(lo*8+(hi-lo)*(slice+1))*len/8192;
    } else {
        bb_inst_heard(m);                                  /* a hold or a roll on the Live page is the player's: Answer hears it */
        extra_hit(m,&h);
        if(!smp_hit(m,&h))bb_pads_hit(&voice,m,&h);
    }
}
/* The panel and Stage share the same copy cue. A turn or groove load
 * before the next bar would edit the source. When stopped we can take
 * the copy immediately, including requests in the same SAVE batch. */
static int copy_ready(bb_inst *m)
{
    unsigned cue = bb_inst_pattern_cued(m);
    if (!cue || (bb_inst_pattern_used(m) & (1u << (cue - 1u)))) return 1;
    if (!m->running) {
        bb_inst_pattern(m, cue - 1u);
        bb_inst_service(m);
        if (m->pat_now == cue - 1u) return 1;
    }
    notice = 7;
    return 0;
}
static void studio_edit(bb_inst *m,int op,unsigned x)
{
    unsigned s=x&15, t=(x>>4)&63, param=(x>>10)&7, value=x>>13;
    if(op==EDIT_LOCK){
        paint_sync(m);
        /* A target change may precede this touch in the same queue.
         * While running, a next-bar cue leaves this pattern editable. */
        if((x>>24)!=(paint_epoch&255u) || s>=BB_SOUNDS ||
           bb_sound_pad(s)!=m->selected || t/16!=m->bar ||
           (!m->running && bb_inst_pattern_cued(m)))return;
    }
    /* Stage addresses the row it drew. Reject a stale edit in the audio
     * queue, including a selection posted earlier in the same turn. */
    if((op==EDIT_CLEAR || op==EDIT_FLAM) && (x & 0x8000u)){
        paint_sync(m);
        if(((x>>8)&31u)!=m->selected || m->held!=BB_NONE || bb_inst_pattern_cued(m))return;
        unsigned epoch=paint_epoch;
        if((x>>16)!=(epoch&65535u)){
            /* A quick flam may still name the old bar after Clear. Follow
             * the reset bar only for that transition, never a slot change. */
            if(op!=EDIT_FLAM || epoch!=clear_epoch || (x>>16)!=((epoch-1u)&65535u))return;
            x=m->bar*16u+(x&15u);
        }
        x&=63u;
    }
    notice=0;
    switch(op){
    case EDIT_UNDO: undo_edit(m);sync_circle(m);break;
    case EDIT_CIRCLE:{
        paint_sync(m);
        if((x>>16)!=(paint_epoch&65535u)||s>=BB_SOUNDS||bb_sound_pad(s)!=m->selected||bb_inst_pattern_cued(m))return;
        unsigned field=(x>>4)&3, v=(x>>6)&31;
        if(field==3){
            for(unsigned j=0;j<BB_SOUNDS;j++)if(m->pattern.euclid[bb_sound_pad(j)][0])return;
            remember(m);
            static const unsigned rows[]={0,1,4,5}, pulses[]={3,5,7,9};
            for(int i=0;i<4;i++){
                uint8_t *e=m->pattern.euclid[bb_sound_pad(rows[i])];
                e[0]=pulses[i];e[1]=16;e[2]=i;
            }
        }else{
            uint8_t *e=m->pattern.euclid[m->selected];
            unsigned n=bb_euclid_steps(&m->pattern,m->selected);
            if(v>16 || (field==1&&!v) || (field==0&&v>n) || (field==2&&v>=n) ||
                (field==1?n:e[field])==v)return;
            remember(m);
            /* Empty lanes imply sixteen in memory. Saved figures require explicit length. */
            e[BB_EUCLID_STEPS]=n;
            e[field]=v;
            if(field==1){if(e[0]>v)e[0]=v;if(e[2]>=v)e[2]=0;}
        }
        sync_circle(m);m->pat_edit++;m->touched++;if(!m->running)edit_commit++;
        break;}
    case EDIT_TURN: {
        if (!copy_ready(m)) break;
        remember(m);bb_lane *l=&m->pattern.lane[m->selected];
        unsigned start=m->bar*16;
        bb_step z=l->step[start+15];uint8_t vel=l->velocity[start+15];
        for(int j=15;j>0;j--){l->step[start+j]=l->step[start+j-1];l->velocity[start+j]=l->velocity[start+j-1];}
        l->step[start]=z;l->velocity[start]=vel;
        m->held=BB_NONE;bb_inst_steps_edited(m);break; }
    case EDIT_CLEAR:   /* the pattern emptied: every step, each hit's own values, every figure. Mutes stay. One Undo brings it back. */
        if (!copy_ready(m)) break;
        remember(m);
        /* x 1: the chosen sound alone (its steps and its figure); the others, the rate and the loop are left as they are */
        if(!(x&1))memset(m->pattern.euclid,0,sizeof m->pattern.euclid);
        else memset(m->pattern.euclid[m->selected],0,sizeof m->pattern.euclid[0]);
        for(unsigned l=0;l<BB_PADS;l++){
            if((x&1)&&l!=m->selected)continue;
            for(unsigned j=0;j<64u;j++){bb_step_unlock(&m->pattern,l,j);m->pattern.lane[l].step[j]=(bb_step){0};m->pattern.lane[l].velocity[j]=0;}
            if(!(x&1))m->pattern.lane[l].rate=BB_RATE_X1;
        }
        /* While it plays the old length lasts until the bar line, and the bar shown would follow the bar heard: a step
         * put in straight after a clear would land in bar 3 of a pattern that is about to be one bar. Show bar 1 until then. */
        if(!(x&1)){
            m->loop=0;m->bar=0;
            if(m->running&&!m->pinned){m->pinned=1;clear_pin=1;}
            clear_epoch=++paint_epoch;
        }
        m->held=BB_NONE;m->undo.have=0;bb_inst_steps_edited(m);break;
    case EDIT_FLAM: {   /* a grace stroke before the hit, on or off: the step held, else the one asked for (a step is put in if there is none) */
        if (!copy_ready(m)) break;
        unsigned at=m->held!=BB_NONE?m->held:(x&63u);
        remember(m);bb_lane *l=&m->pattern.lane[m->selected];bb_step *f=&l->step[at];
        if(!(f->flags&BB_STEP_ON)){bb_step_unlock(&m->pattern,m->selected,at);*f=(bb_step){.flags=BB_STEP_ON|BB_STEP_FLAM};l->velocity[at]=0;}
        else f->flags^=BB_STEP_FLAM;
        m->held_edited=1;bb_inst_steps_edited(m);break; }
    /* Each SHIFT press advances from the preceding queued press. */
    case EDIT_SCALE: bb_inst_tuned(m,(m->tuned+1u)%(BB_TUNED_SCALES+1u),12u);break;
    case EDIT_ANSWER:
        answer_mode=(uint8_t)((answer_mode+1u)%3u);
        if(answer_mode!=2)release_auto_cue(m);
        bb_inst_answer(m,answer_mode?2u:0u);
        break;
    case EDIT_COPY:
        if(bb_inst_pattern_used(m)&(1u<<s)){notice=2;break;}
        chain_on=0;bb_inst_pattern(m,s);break;
    case EDIT_KEEP: fade_to=-1;bb_inst_scene_keep(m,x&1);mix_read(scene_mix_bytes[x&1]);break;
    case EDIT_FADE:
        if(m->scene_have!=3){notice=3;break;}
        /* A manual edit can leave the cursor at the requested endpoint. */
        if(m->scene_at==x){fade_to=-1;mix_blend(m,x);break;}
        fade_to=(int)x;fade_phase=0;break;
    case EDIT_ENGINE:
        if(bb_pad_sound(m->selected)>=0 && !smp_len[bb_pad_sound(m->selected)] && x<m->engines && vibe_listed_kind(x)!=BB_ENGINE_RETIRED){
            bb_pad *p=&m->pad[m->selected];
            if(p->engine!=x){layer_reset(bb_pad_sound(m->selected));bb_pad_more_reset(p);p->engine=(uint16_t)x;}
            if(!m->running)bb_inst_note(m,BB_LOW_NOTE+m->selected,100);
        }break;
    case EDIT_LOCK:{
        if(s>=BB_SOUNDS||t>=m->bars*16u||param>4)break;
        unsigned lane=bb_sound_pad(s);bb_lane *l=&m->pattern.lane[lane];
        if(!(l->step[t].flags&BB_STEP_ON)){notice=4;break;}
        if(history_index(m->pat_now)<0 || !(x&(1u<<23)))remember(m);
        value &= 255;
        if(param==0)bb_lane_set_velocity(l,t,value==255?0:value?value:1);
        else if(!bb_step_lock(&m->pattern,lane,t,param-1,value)){notice=5;break;}
        bb_inst_steps_edited(m);break;}
    case EDIT_SLICE: if(s<BB_SOUNDS)play_hit(m,s,100,(x>>4)&7);break;
    case EDIT_CHAIN:
        if(chain_on)break;
        if(x==16){if(chain_len)chain_len--;}
        else if(chain_len<8 && (bb_inst_pattern_used(m)&(1u<<s)))chain[chain_len++]=s;
        else notice=6;
        break;
    case EDIT_CHAIN_RUN:
        if(chain_on){chain_on=0;bb_inst_pattern(m,m->pat_now);}
        else if(chain_len){chain_on=1;chain_at=0;chain_ready=0;bb_inst_pattern(m,chain[0]);}
        else notice=6;
        break;
    case EDIT_BLEND: fade_to=-1;if(m->scene_have==3)mix_blend(m,x);break;

    }
}
/* Restart only on a fresh Start. Service the first slot while stopped,
 * before tick zero, so the first rendered hit belongs to the right bar. */
static void chain_restart(bb_inst *m)
{
    if(!chain_on || !chain_len)return;
    chain_at=chain_ready=0;
    bb_inst_pattern(m,chain[0]);
    bb_inst_service(m);
}
static void studio_tick(bb_inst *m,unsigned frames,double bpm,unsigned tick,int frame)
{
    if(clear_pin&&(m->bars==m->want_bars||!m->running)){m->pinned=0;clear_pin=0;}
    paint_sync(m);
    if(history_slot!=m->pat_now){
        int i=history_index(m->pat_now);
        history_slot=m->pat_now;in_take=cursor_edit=0;redo=i>=0 && undo_reversed[i];notice=0;
    }
    if(fade_to>=0){
        /* One percent of a beat per step. Count each slice at its own
         * tempo and carry the fractional frame across all 100 steps. */
        double step=rate*0.6;
        fade_phase+=frames*(bpm>=20&&bpm<=999?bpm:120);
        while(fade_phase>=step && step>0 && fade_to>=0){
            fade_phase-=step;
            if(m->scene_at!=fade_to)mix_blend(m,m->scene_at+(m->scene_at<fade_to?1:-1));
            if(m->scene_at==fade_to)fade_to=-1;
        }
    }
    unsigned active=m->running && !cancel_holds ? rolls : 0;
    if(active) for(int j=0;j<11;j++)if(active>>j&1){
        unsigned value=roll_value[j], div=value>>8;if(!div)continue;
        /* Both ticks must use the same subdivision. Lifting a finger
         * between beats is not a new hit on the roll underneath it. */
        unsigned span=BB_STEP_TICKS/div;
        if(!(was_rolling>>j&1)||last_roll_tick/span!=(tick-m->pat_base)/span){
            unsigned lane=bb_sound_pad(j), v=value&127;
            if(!bb_inst_muted(m,lane)){
                play_hit(m,j,v,-1);
                if(lane==m->selected)jack_trigger(v);
                /* The pattern may have struck this drum at this same frame. */
                unsigned i=0;
                while(i<m->out_notes && m->out_note[i]!=bb_key_note(lane))i++;
                if(i==m->out_notes && m->midi_notes_out)jack_note(bb_key_note(lane),v,frame);
            }
        }
    }
    last_roll_tick=tick-m->pat_base;
    was_rolling=active;
    if(!m->running)chain_ready=in_take=0;
    if(chain_on && m->running){
        /* The engine can advance tick to the NEXT block's deadline before
         * taking the cue. Count its actual bar events (also 3/4 and fills). */
        unsigned bar=m->bars_heard;
        if(!chain_ready || bar!=chain_bar){
            chain_bar=bar;
            if(!chain_ready)chain_ready=CHAIN_WAIT;
            /* Matching pattern numbers alone do not prove the next slot
             * started. A fill also keeps the current pattern underneath. */
            if(!m->fill_now && m->pat_now==chain[chain_at]){
                chain_at=(chain_at+1)%chain_len;
                chain_ready=CHAIN_PLAYING;
                bb_inst_pattern(m,chain[chain_at]);
            }
        }
    }
}
