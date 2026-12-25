/* SPDX-License-Identifier: GPL-3.0-only */
#include "../../core/bb_euclid.h"
/* Identity stays at the top. This band explains what the four controls do. */
static void panel_env(const bb_inst *m)
{
    int a=12+135*m->env[0]/127, d=a+135*m->env[1]/127, end=d+135*m->env[3]/127;
    vg_rect(12,150,456,60,SHADE);
    vg_line(12,206,a,155,3,INK);
    vg_line(a,155,d,183,3,INK);
    vg_line(d,183,end,206,3,INK);
    vg_circle(a,155,4,PINK); vg_circle(d,183,4,PINK); vg_circle(end,206,4,PINK);
    vg_text("KIT",458,153,VG_MED,INK,VG_RIGHT);
    int n=bb_inst_knob_value(m,2);
    vg_rect(425,191,34,9,PAPER);vg_rect(425,191,n*34/100,9,PINK);
    vg_text("RND",441,172,VG_SMALL,INK,VG_CENTER);
}
static void panel_lfo(const bb_inst *m)
{
    static const int sample[8]={43,-60,84,-25,13,74,-86,2};
    const bb_pad *p=&m->pad[m->selected];
    int cycles=1+m->lfo_rate*6/127, last=180;
    vg_rect(12,150,456,60,SHADE); vg_rect(12,180,456,1,GREY);
    for(int i=0;i<448;i++) {
        int phase=i*cycles%448, v;
        if(m->lfo_shape==BB_SHAPE_SQUARE)v=phase<224?100:-100;
        else if(m->lfo_shape==BB_SHAPE_RAMP)v=100-phase*200/448;
        else if(m->lfo_shape==BB_SHAPE_RANDOM)v=sample[i*cycles/448%8];
        else v=phase<224?phase*200/224-100:300-phase*200/224;
        int y=180-v*25/100, amount=180-v*25*p->lfo_amount/12700;
        if(i)vg_line(15+i,last,16+i,y,2,INK);
        vg_rect(16+i,amount-1,1,3,PINK);last=y;
    }
}
static void panel_euclid(const bb_inst *m,unsigned now)
{
    int n=m->e_steps, hits=m->e_hits;
    if(n<1||n>16)return;
    vg_text("FIGURE",12,154,VG_SMALL,INK,VG_LEFT);
    vg_text("WRITTEN",12,186,VG_SMALL,INK,VG_LEFT);
    for(int j=0;j<16;j++){
        const bb_step *st=&m->pattern.lane[m->selected].step[16*m->bar+j];
        int x=70+j*25;
        if(j<n)vg_round(x,150,21,24,4,bb_euclid_hit(hits,n,m->e_rotate,j)?BLUE:SHADE);
        vg_round(x,182,21,24,4,st->flags&BB_STEP_ON?INK:SHADE);
        if(now!=0xffffu && now%(unsigned)n==(unsigned)j)vg_rect(x,175,21,3,RED);
    }
}
static void panel_sends(const bb_inst *m)
{
    for(int j=0;j<11;j++){
        unsigned pad=bb_sound_pad(j);
        int x=12+42*j,v=m->fx_layer==BB_FX?m->pump_it[pad]:m->fx[pad][m->fx_layer];
        int h=v*33/127;char t[8];
        vg_round(x,150,36,59,5,m->selected==pad?INK:SHADE);
        if(h)vg_rect(x+5,187-h,26,h,m->selected==pad?YELLOW:BLUE);
        vg_text(vg_itoa(j+1,t),x+18,190,VG_SMALL,m->selected==pad?PAPER:INK,VG_CENTER);
    }
}
static void panel_sound(const bb_inst *m)
{
    for(int k=0;k<4;k++){
        unsigned n=bb_inst_knob_max(m,k),v=bb_inst_knob_value(m,k);
        int x=10+k*115;
        vg_round(x,150,112,59,4,SHADE);
        unsigned filled=n?(v*16+n-1)/n:0;
        for(unsigned j=0;j<16;j++){
            int h=10+j*2;
            vg_rect(x+10+j*6,201-h,4,h,j<filled?(m->held==BB_NONE?INK:PINK):0xc6c2b7);
        }
    }
}
static void panel_input(unsigned s)
{
    unsigned n=smp_len[s],v=__atomic_exchange_n(&input_peak,0,__ATOMIC_RELAXED);
    static unsigned held;
    held=v>held?v:held*7/8;
    vg_rect(12,150,456,10,SHADE);
    vg_rect(12,150,held*456/1024,10,held>=1018?RED:BLUE);
    vg_rect(410,150,2,10,INK);
    int live=rec_live==s+1;
    vg_round(12,165,318,45,4,live?RED:SHADE);
    if(live||!n)vg_text(live?"RECORDING":"HOLD REC TO SAMPLE",171,179,VG_MED,live?PAPER:INK,VG_CENTER);
    else {
        for(unsigned x=0;x<310;x++){
            unsigned i=n*x/310, stop=n*(x+1)/310;int top=0;
            for(;i<stop;i+=1+(stop-n*x/310)/12){
                int a=__atomic_load_n(&smp[s][i],__ATOMIC_RELAXED);if(a<0)a=-a;if(a>top)top=a;
            }
            int height=top*12/32768;vg_rect(16+x,178-height,1,height*2+1,INK);
        }
        vg_text("SHIFT + REC   /   RESTORE DRUM",171,192,VG_SMALL,INK,VG_CENTER);
    }
    int available=n&&!live&&!machine.running;
    vg_round(336,165,132,45,4,available?PINK:SHADE);
    vg_text(n&&machine.running?"STOP TO HEAR":"AUDITION",402,179,VG_MED,available?INK:GREY,VG_CENTER);
}
