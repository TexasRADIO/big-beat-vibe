/* SPDX-License-Identifier: GPL-3.0-only */
/* One model, two displays. One binding per pointer, retained until release. */
enum { ARRANGE, MIX, WAVE };
static int view, fingers[10], drag[10], drag_lane[10], wheel_lane;
static const char *const tabs[] = {"STEPS","MIX","SAMPLE"};
static int clamp_x(int v, int max) { return v < 0 ? 0 : v > max ? max : v; }
static void finger_up(int p)
{
    if (fingers[p]) put(Q_PAD, fingers[p]-1, 0);
    fingers[p] = drag[p] = 0;
    live_touch[p] = 0; live_publish();
}
static void stage_event(const vibe_event *e)
{
    int x = VIBE_STAGE_X(e), y = VIBE_STAGE_Y(e), p = e->midi[0];
    if (e->id == VIBE_STAGE_HIDDEN) { for (int j=0;j<10;j++) finger_up(j); return; }
    if (p>=10) return;
    if (e->id == VIBE_STAGE_UP) { finger_up(p); return; }
    if (e->id == VIBE_STAGE_WHEEL) {
        put(Q_LEVEL, wheel_lane, clamp_x(machine.pad[bb_sound_pad(wheel_lane)].volume+(int)e->value,127)); return;
    }
    if (e->id == VIBE_STAGE_DOWN) {
        finger_up(p);
        if (x<0 || x>=1280 || y<0 || y>=720) return;
        if (y<74) {
            if (x>=1100) {live_clear(); put(Q_RUN,0,!machine.running);}
            else if (x>=355 && x<805) view=(x-355)/150;
            else if (x>=820 && x<1080) {
                int b=(x-820)/65;
                if (b<machine.bars) put(Q_BAR,b,0);
            }
            return;
        }
        if (y>=616 && x>=16 && x<1264) {
            live_touch[p]=1u<<((x-16)/78); live_publish(); return;
        }
        if (y<100 || y>=562) return;
        int j=(y-100)/42;
        if (x<188) {put(Q_SELECT,j,0);wheel_lane=j;return;}
        if (x>=1190) {put(Q_MUTE,j,0);return;}
        if (view==ARRANGE && x>=192 && x<1184) {
            int step=machine.bar*16+(x-192)/62;
            int a=j | step<<4;
            fingers[p]=a+1; put(Q_PAD,a,100);return;
        }
        if (view==MIX) {
            drag[p]=1;drag_lane[p]=wheel_lane=j;put(Q_SELECT,j,0);
        } else if (view==WAVE) {
            int s=sound_now();
            if (!smp_len[s]) return;
            if (y<174) {if (x<660) put(Q_HEAR,s,100); else put(Q_TRIM,s,0);return;}
            int split=(trim_lo[s]+(trim_hi[s]?trim_hi[s]:1024))/2;
            drag[p]=x-192<split*960/1024?2:3;drag_lane[p]=s;
        }
    }
    if (drag[p] && (e->id==VIBE_STAGE_DOWN || e->id==VIBE_STAGE_MOVE)) {
        int v=clamp_x(x-192,960);
        if (drag[p]==1) put(Q_LEVEL,drag_lane[p],v*127/960);
        else put(Q_TRIM,drag_lane[p],(drag[p]==2?2048:4096)+v*1024/960);
    }
}
/* Build only 32 columns a draw. A different sound or take abandons stale work. */
static int peak[960], ready, last=-1;
static unsigned generation, prev_len;
static void waveform(int s)
{
    unsigned len=smp_len[s], gen=smp_version[s];
    if (last!=s || generation!=gen || prev_len!=len) { ready=0;last=s;generation=gen;prev_len=len; }
    if (!len || (gen & 1) || len > SMP_MAX) {vg_text("FX   /   IN      HOLD REC TO SAMPLE",672,312,VG_BIG,GREY,VG_CENTER);return;}
    int end=ready+32;
    while (ready<960 && ready<end) {
        unsigned j=ready++, max=0;
        for (unsigned i=len*j/960;i<len*(j+1)/960;i++) {
            int n=__atomic_load_n(&smp[s][i],__ATOMIC_RELAXED);unsigned a=n<0?-n:n;if(a>max)max=a;
        }
        peak[j]=max*146/32768;
    }
    int a=trim_lo[s]*960/1024,b=trim_hi[s]?trim_hi[s]*960/1024:960;
    vg_text("AUDITION",212,122,VG_BIG,BLUE,VG_LEFT);
    vg_text("RESET RANGE",1146,122,VG_BIG,INK,VG_RIGHT);
    vg_rect(192,176,960,332,INK);
    for (int j=0;j<ready;j++) vg_rect(192+j,342-peak[j],1,1+peak[j]*2,j>=a&&j<b?PINK:GREY);
    vg_rect(192+a,172,3,340,YELLOW);vg_rect(189+b,172,3,340,YELLOW);
    vg_text("DRAG EDGES    /    RANGE FOR THIS SESSION",672,529,VG_MED,INK,VG_CENTER);
}
void vibe_on_stage(uint16_t *fb,int w,int h)
{
    (void)fb;(void)w;(void)h;
    bb_inst *m=&machine;char buf[24];
    vg_clear(PAPER);vg_rect(0,0,1280,74,INK);
    vg_text("THE BIG BEAT",20,14,VG_BIG|VG_X2,PAPER,VG_LEFT);
    for(int i=0;i<3;i++){
        vg_round(355+150*i,12,144,50,5,i==view?PINK:0x303030);
        vg_text(tabs[i],427+150*i,23,VG_BIG,i==view?INK:PAPER,VG_CENTER);
    }
    for(int b=0;b<4;b++)
        vg_text(vg_itoa(b+1,buf),852+b*65,23,VG_BIG,b==m->bar?YELLOW:b<m->bars?PAPER:0x494949,VG_CENTER);
    vg_round(1100,12,158,50,5,YELLOW);vg_text(m->running?"STOP":"PLAY",1179,23,VG_BIG,INK,VG_CENTER);
    unsigned now=m->running?(bb_inst_pos(m)/BB_STEP_TICKS)%(m->bars*16u):999;
    for(int j=0;j<11;j++) {
        unsigned lane=bb_sound_pad(j);int y=100+42*j,chosen=m->selected==lane;
        const bb_lane *l=&m->pattern.lane[lane];
        vg_round(16,y,170,39,4,chosen?INK:SHADE);
        vg_text(short_name(bb_engine_at(m->pad[lane].engine)->name,buf,11),27,y+6,VG_BIG,chosen?PAPER:INK,VG_LEFT);
        vg_round(1190,y,74,39,4,l->mute?RED:SHADE);
        vg_text("MUTE",1227,y+10,VG_MED,l->mute?PAPER:INK,VG_CENTER);
        if(view==ARRANGE) for(int i=0;i<16;i++){
            int x=192+62*i;unsigned t=m->bar*16+i;
            unsigned f=l->step[t].flags,v=bb_lane_velocity(l,t);
            vg_round(x,y,i%4==3?55:59,38,4,!(f&BB_STEP_ON)?(i%4?SHADE:0xCEC8BB):l->mute?GREY:f&BB_STEP_ACCENT?INK:BLUE);
            if(v)vg_rect(x+5,y+30,v*45/127,3,PAPER);
            if(m->held==t&&chosen)vg_frame(x,y,55,38,3,PINK);
            if(t==now)vg_rect(x,y+35,55,4,RED);
        } else if(view==MIX) {
            int v=m->pad[lane].volume;
            vg_rect(192,y+4,960,31,SHADE);vg_rect(192,y+4,960*v/127,31,chosen?PINK:BLUE);
            vg_text(vg_itoa(v,buf),1184,y+10,VG_MED,INK,VG_RIGHT);
        }
    }
    if(view==WAVE) waveform(sound_now());
    vg_text("A   SOUND      /      K6   STEP EDIT      /      K5   FX + INPUT",18,577,VG_MED,INK,VG_LEFT);
    vg_text("HOLD TO PLAY     /     RELEASE TO RETURN",1262,577,VG_MED,INK,VG_RIGHT);
    for(int i=0;i<16;i++){
        int down=live_mask>>i&1;
        vg_round(16+78*i,616,74,84,6,down?INK:i<4?PINK:i<8?YELLOW:i<12?SHADE:BLUE);
        vg_text(live_label[i],53+78*i,648,VG_MED,down||i>=12?PAPER:INK,VG_CENTER);
    }
}
