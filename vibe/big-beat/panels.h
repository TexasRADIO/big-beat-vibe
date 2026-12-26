/* SPDX-License-Identifier: GPL-3.0-only */
#include "../../core/bb_euclid.h"
/* Identity stays at the top. This band explains what the four controls do. */
/* The page's own figure stands where the drum's does, drawn as he draws: a line of three, no frame. */
static void panel_env(const bb_inst *m)
{
    float a=24.0f+50.0f*(float)m->env[0]/127.0f, d=a+50.0f*(float)m->env[1]/127.0f, end=d+52.0f*(float)m->env[3]/127.0f;
    face_line(24,190,a,58,3,PINK); face_line(a,58,d,124,3,PINK); face_line(d,124,end,190,3,PINK);
}
static void panel_lfo(const bb_inst *m)
{
    static const int sample[8]={43,-60,84,-25,13,74,-86,2};
    const bb_pad *p=&m->pad[m->selected];
    int cycles=1+m->lfo_rate*6/127; float last=0,lasta=0;
    for(int i=0;i<=152;i+=2) {
        int phase=i*cycles%152, v;
        if(m->lfo_shape==BB_SHAPE_SQUARE)v=phase<76?100:-100;
        else if(m->lfo_shape==BB_SHAPE_RAMP)v=100-phase*200/152;
        else if(m->lfo_shape==BB_SHAPE_RANDOM)v=sample[i*cycles/152%8];
        else v=phase<76?phase*200/76-100:300-phase*200/76;
        float y=122.0f-(float)v*0.6f, ya=122.0f-(float)v*0.6f*(float)p->lfo_amount/127.0f;
        if(i){face_line(22.0f+(float)i,last,24.0f+(float)i,y,1.6f,FAINT);face_line(22.0f+(float)i,lasta,24.0f+(float)i,ya,3,PINK);}
        last=y;lasta=ya;
    }
}
/* Euclid as he has it: a regular figure with a corner for each hit, turned as the rhythm is turned */
static void panel_euclid(const bb_inst *m,unsigned now)
{
    int n=m->e_steps, hits=m->e_hits, first=-1, last=-1;
    if(n<1||n>16)return;
    if(hits<2)face_ring(100.0f,122.0f,66.0f,1.2f,SHADE);     /* nothing to join yet: the round the steps stand on */
    for(int j=0;j<n;j++){
        float a=6.2831853f*(float)j/(float)n, x=100.0f+66.0f*fm_sinf(a), y=122.0f-66.0f*fm_cosf(a);
        int hit=bb_euclid_hit(hits,n,m->e_rotate,j), here=now!=0xffffu && now%(unsigned)n==(unsigned)j;
        vg_circle(x,y,here?4.0f:hit?3.0f:1.5f,here?INK:hit?SKY:FAINT);
        if(!hit)continue;
        if(last>=0){float b=6.2831853f*(float)last/(float)n;face_line(100.0f+66.0f*fm_sinf(b),122.0f-66.0f*fm_cosf(b),x,y,3,BLUE);}
        if(first<0)first=j;
        last=j;
    }
    if(first>=0&&last!=first){float a=6.2831853f*(float)first/(float)n,b=6.2831853f*(float)last/(float)n;
        face_line(100.0f+66.0f*fm_sinf(b),122.0f-66.0f*fm_cosf(b),100.0f+66.0f*fm_sinf(a),122.0f-66.0f*fm_cosf(a),3,BLUE);}
}
/* how much of each of the eleven sounds goes to this effect: eleven lines, the chosen one in full yellow */
static void panel_sends(const bb_inst *m)
{
    for(int j=0;j<11;j++){
        unsigned pad=bb_sound_pad(j);
        int x=204+24*j,v=m->fx_layer==BB_FX?m->pump_it[pad]:m->fx[pad][m->fx_layer];
        int h=v*46/127,chosen=m->selected==pad;char t[8];
        vg_rect(x+8,146,2,46,SHADE);
        if(h)vg_rect(x+5,192-h,8,h,chosen?YELLOW:vg_mix(PAPER,YELLOW,0.45f));
        (void)t; if(chosen)vg_rect(x+1,197,16,2,INK);   /* the chosen drum: the line it has everywhere; its name is in his lettering above */
    }
}
static void panel_input(unsigned s)
{
    unsigned n=smp_len[s],v=__atomic_exchange_n(&input_peak,0,__ATOMIC_RELAXED);
    static unsigned held;
    held=v>held?v:held*7/8;
    vg_rect(12,154,456,1,0x2A2A2A);
    vg_rect(12,152,held*456/1024,5,held>=1018?RED:INK);
    vg_rect(410,148,2,13,GREY);
    unsigned live=rec_live,frames=rec_frames;
    if(live){
        char target[16]="DRUM ";
        vg_itoa((int)live,target+5);
        vg_text(target,20,177,VG_MED,frames?RED:YELLOW,VG_LEFT);
        vg_text(frames?"RECORDING":"WAITING FOR SOUND",180,177,VG_MED,INK,VG_CENTER);
        vg_rect(16,201,310,2,0x2A2A2A);
        if(frames)vg_rect(16,201,1+309*frames/SMP_MAX,2,RED);
    }else if(!n)vg_text("HOLD REC TO SAMPLE",171,177,VG_MED,GREY,VG_CENTER);
    else {
        for(unsigned x=0;x<310;x++){
            unsigned i=n*x/310, stop=n*(x+1)/310;int top=0;
            for(;i<stop;i+=1+(stop-n*x/310)/12){
                int a=__atomic_load_n(&smp[s][i],__ATOMIC_RELAXED);if(a<0)a=-a;if(a>top)top=a;
            }
            int height=top*12/32768;vg_rect(16+x,178-height,1,height*2+1,INK);
        }
        vg_text("SHIFT + REC   /   RESTORE DRUM",171,194,VG_SMALL,GREY,VG_CENTER);
    }
    panel_live_label=machine.running;
    int phones=panel_live_label && cue_available();
    int available=n&&!live&&(!panel_live_label||phones);
    {int tw=vg_text(phones?"CUE":n&&panel_live_label?"STOP TO HEAR":"AUDITION",402,177,VG_MED,available?INK:0x5A5A5A,VG_CENTER);if(available)vg_rect(402-tw/2,201,tw,2,PINK);}
}

/* GLOBAL and SYNC use the instrument band for the current task.
 * The combs show one quarter note each, not a live clock indicator. */
static void panel_division(int x, unsigned ppq)
{
    vg_rect(x, 162, 96, 2, INK);
    for (unsigned i = 0; i < ppq; i++) {
        int px = x + (int)(96u * i / ppq);
        int w = ppq <= 4 ? 9 : ppq == 24 ? 2 : 1;
        vg_rect(px, 137, w, 25, BLUE);
    }
}
static void panel_global(uint16_t *fb, const bb_inst *m, int sync)
{
    if (!sync) {
        char tempo[8]; vg_itoa(m->tempo, tempo);
        name_draw(fb, "GLOBAL", 16, 82, INK);
        bpm_draw(fb, tempo, 464 - bpm_width(tempo), 78, INK);
        vg_text("DATA   Turn to set tempo", 16, 142, VG_MED, INK, VG_LEFT);
        vg_text("BPM", 464, 142, VG_BOLD, INK, VG_RIGHT);
        vg_rect(16, 174, 448, 1, 0x2A2A2A);
        vg_text("F5   SYNC     Clock in, gate out and audio pulses", 16, 184, VG_MED, GREY, VG_LEFT);
        return;
    }
    name_draw(fb, "SYNC", 16, 78, INK);
    vg_text("PULSES PER QUARTER NOTE", 464, 82, VG_BOLD, INK, VG_RIGHT);
    vg_text("F5   Back to global", 464, 102, VG_SMALL, INK, VG_RIGHT);
    panel_division(19, sync_ppq_in());
    if (sync_set[SY_GATE]) panel_division(134, sync_ppq_out());
    else vg_text("DRUM HIT", 182, 142, VG_BOLD, INK, VG_CENTER);
    vg_text(sync_set[SY_DIN] ? "RUN" : "VELOCITY", 297, 142, VG_BOLD, INK, VG_CENTER);
    unsigned to = sync_set[SY_PULSE];
    int missing = (to == PULSE_OUT3 && vibe_output_count() < 3) ||
                  ((to == PULSE_PHONES || to == PULSE_CLICK) && !vibe_cue_host());
    const char *route = to == PULSE_OFF ? "OFF" : missing ? "NO OUTPUT" :
        to == PULSE_CLICK ? "METRONOME" : "CLOCK";
    vg_text(route, 412, 142, VG_BOLD, missing ? YELLOW : INK, VG_CENTER);
    const char *detail = to == PULSE_OFF ? "Audio clock off. Turn knob 4 to choose an output." :
        to == PULSE_OUT3 ? (missing ? "OUT 3 unavailable. Enable more outputs in the host." : "OUT 3 carries clock. Left and right keep the stereo mix.") :
        to == PULSE_OUTR ? "Left carries the mono mix. Right carries only clock." :
        missing ? "No separate cue. Choose a headphone output in the host." :
        to == PULSE_CLICK ? "Headphones carry the mix plus a metronome." :
        "Headphones carry only clock. Main mix stays stereo.";
    unsigned warning = sy_missed;
    int missed = sync_set[SY_GATE] && (warning & 255u) == sync_set[SY_GATE];
    unsigned info = sy_preview;
    int risk = 0;
    if (info && !m->running && sync_set[SY_GATE] && !missing && !missed) {
        /* Two observations per pulse. Suggest a standard buffer without
         * changing the clock division on either instrument. */
        double limit = rate * 30000.0 / ((info & 0xfffffu) * (double)sync_ppq_out());
        risk = (info >> 20) > limit;
        if (risk) {
            detail = limit >= 128 ? "GATE may skip. Try a 128-frame buffer." :
                     limit >= 64 ? "GATE may skip. Try a 64-frame buffer." :
                     "GATE may skip. Lower the clock rate.";
            vg_rect(134, 162, 96, 2, YELLOW);
        }
    }
    if (missed) {
        vg_rect(134, 162, 96, 2, YELLOW);
        unsigned frames = warning >> 8;
        int alt = vibe_output_count() >= 3 && to != PULSE_OUT3;
        if (frames == 128)
            detail = alt ? "GATE missed. Try 128 frames or OUT 3." : "GATE missed. Try a 128-frame buffer.";
        else if (frames == 64)
            detail = alt ? "GATE missed. Try 64 frames or OUT 3." : "GATE missed. Try a 64-frame buffer.";
        else detail = alt ? "GATE missed. Lower PPQ or use OUT 3." : "GATE missed. Lower the clock rate.";
    }
    /* a warning is white on a red rule; advice is grey. No slab, and not yellow: yellow is the effects' colour. */
    vg_rect(12, 176, 456, missing || missed || risk ? 2 : 1, missing || missed || risk ? RED : 0x2A2A2A);
    vg_text(detail, 240, 186, VG_MED, missing || missed || risk ? INK : GREY, VG_CENTER);
}
