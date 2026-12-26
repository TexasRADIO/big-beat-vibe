/* SPDX-License-Identifier: GPL-3.0-only */
/* One model, two displays. One binding per pointer, retained until release. */
enum { ARRANGE, MIX, WAVE, AUTO, CHAIN, SCENE, REPEAT, COPY_VIEW, LAYER_VIEW, CIRCLE };
static int rings[4], circle_ready, circle_blank;
static unsigned circle_epoch, circle_lane;
static int view, drag[10], drag_lane[10], painted[10];
static unsigned paint_start[10];
static int last_step[10],last_value[10];
/* Bind the page and each held handle separately. A redraw can replace
 * the visible take without granting the old finger a new one. */
static int wave_sound=-1, empty_sound=-1;
static uint32_t empty_take;
static uint32_t wave_take, trim_take[10];
/* Each finger owns one gesture. Ignore the first four pixels of travel. */
static int origin[10], sent_level[10], first_move[10];
static int travel(int d) { return d>4 ? d-4 : d< -4 ? d+4 : 0; }
/* Keep copy destinations and the eight tools in place. A clear needs a
 * second tap at a different location on the same visible pattern and lane. */
static unsigned edit_epoch, edit_lane, edit_bar;
static int clear_pending, clear_shown, edit_drawn;
static int edit_current(void)
{
    return edit_drawn && edit_epoch==paint_epoch && edit_lane==machine.selected;
}
static void stage_edit(int op,unsigned arg)
{
    /* The audio queue distinguishes a fresh Clear from a slot change. */
    if(!edit_drawn || edit_lane!=machine.selected || (op!=EDIT_FLAM && !edit_current()))return;
    put(Q_STUDIO,op,(int)((edit_epoch<<16)|0x8000u|(edit_lane<<8)|arg));
}
/* Only offer the action the player saw. A late cancel cannot queue a second fill. */
static int fill_button; /* 0 hidden, 1 cue, 2 cancel */
static void cancel_paint(void)
{
    for(int i=0;i<10;i++)if(drag[i]==5)drag[i]=0;
}
static uint32_t shown_generation, held_generation[10];
static int layer_shown=-1;
/* A blend has one owner. A newer scene gesture takes over even if
 * the first finger is still resting on the glass. */
static void cancel_blend(void)
{
    for(int i=0;i<10;i++)if(drag[i]==6)drag[i]=0;
}
/* A held edge must not overwrite Reset Range or follow a round trip to
 * another drum, even when both selections arrive before the next block. */
static void cancel_trim(void)
{
    for(int i=0;i<10;i++)if(drag[i]==2 || drag[i]==3)drag[i]=0;
}
static void cancel_drum_gestures(void)
{
    cancel_trim();
    wave_sound=empty_sound=-1;
    for(int i=0;i<10;i++)if(drag[i]==7 && origin[i]>=0)drag[i]=0;
    layer_shown=-1;
}
/* A new absolute grab retires the old finger on that exact control.
 * Relative mixer drags still add together. Keep the opposite cut free. */
static void grab_absolute(int p,int kind,int lane,int target)
{
    for(int i=0;i<10;i++)
        if(drag[i]==kind && drag_lane[i]==lane && (kind!=7 || origin[i]==target))
            drag[i]=0;
    drag[p]=kind;drag_lane[p]=lane;origin[p]=target;
}
static uint8_t *stage_layer_value(int s,int row)
{
    if(row==0)return &layer_body[s];
    if(row==1)return &layer_wire[s];
    return row==2?&early_level:row==3?&space_mix_level:&space_decay;
}
static void stage_tab(int next)
{
    /* Only the side mixer remains visible across tabs. Rolls, steps and
     * performance pads have separate ownership until their own release. */
    circle_ready=0; if(next!=view)empty_sound=-1;
    if(next!=view)for(int i=0;i<10;i++)if(drag[i]!=4)drag[i]=0;
    edit_drawn=clear_pending=clear_shown=0;
    if(next==WAVE && view!=WAVE){
        wave_sound=sound_now();
        wave_take=smp_version[wave_sound];
    }
    layer_shown=-1; view=next;
}
/* Shared hit and label bounds. Retain the old double tap on Mix. */
static const struct { int left,right,page; const char *label; } tabs[]={
    {355,480,ARRANGE,"STEPS"}, {480,594,MIX,"MIX"},
    {594,700,LAYER_VIEW,"LAYERS"}, {700,805,WAVE,"SAMPLE"}
};
static int clamp_x(int v, int max) { return v < 0 ? 0 : v > max ? max : v; }
static void finger_up(int p)
{
    stage_record_end(p);
    step_release(STEP_STAGE+p);
    drag[p] = 0;
    roll_up(ROLL_STAGE+p);
    live_touch[p] = 0; live_publish();
}
static unsigned roll_strength(int y)
{
    return 127-clamp_x(y-100,275)*100/275;
}
static void stage_event(const vibe_event *e)
{
    int x = VIBE_STAGE_X(e), y = VIBE_STAGE_Y(e), p = e->midi[0];
    if (e->id == VIBE_STAGE_HIDDEN) { wheel_target(-1); wave_sound=empty_sound=-1; clear_pending=clear_shown=edit_drawn=0; for (int j=0;j<10;j++) finger_up(j); return; }
    if (p>=10) return;
    if (e->id == VIBE_STAGE_UP) { finger_up(p); return; }
    /* Move the original finger in place. Re-pressing would steal priority
     * from a newer finger, adopt a different subdivision or retrigger. */
    if(view==REPEAT && e->id==VIBE_STAGE_MOVE){
        for(unsigned i=0;i<hold_count;i++)if(holds[i].owner==ROLL_STAGE+p){
            unsigned velocity=roll_strength(y);
            if(holds[i].velocity!=velocity){
                holds[i].velocity=velocity;
                rolls_publish();
            }
            return;
        }
    }
    if (e->id == VIBE_STAGE_WHEEL) {
        /* Web host pixel deltas arrive as fractional notches. Keep the
         * remainder on this fader only. Allow for float input rounding. */
        double value=e->value < -127 ? -127 : e->value > 127 ? 127 : e->value;
        int ticks=(int)value;
        wheel_part+=value-ticks;
        if(wheel_part>=0.999999){ticks++;wheel_part-=1;}
        if(wheel_part<=-0.999999){ticks--;wheel_part+=1;}
        if(wheel_part>-1e-6 && wheel_part<1e-6)wheel_part=0;
        if(ticks)put(Q_LEVEL_DELTA,wheel_lane,ticks);
        return;
    }
    if (e->id == VIBE_STAGE_DOWN) {
        finger_up(p);
        int confirm=clear_pending && clear_shown==clear_pending;
        int target=clear_pending;
        clear_pending=clear_shown=0;
        if (x<0 || x>=1280 || y<0 || y>=720) return;
        if (y<74) {
            if (x>=1100) {int play=!machine.running; if(!play)stop_gestures(); put(Q_RUN,0,play);}
            else if (fill_button && x>=192 && x<342 && y>=12 && y<62) put(Q_FILL,fill_button==2,0);
            else if (x>=355 && x<805) {
                for(unsigned i=0;i<sizeof tabs/sizeof tabs[0];i++)
                    if(x>=tabs[i].left && x<tabs[i].right){
                        int page=tabs[i].page;
                        stage_tab(view==MIX && page==MIX ? LAYER_VIEW : page);
                        break;
                    }
            }
            else if (x>=820 && x<1080) {
                int b=(x-820)/65;
                if (b<machine.bars) put(Q_BAR,b,0);
            }
            return;
        }
        if (y>=616 && x>=16 && x<1264) {
            origin[p]=y;touch_depth[p]=127;live_touch[p]=1u<<((x-16)/78); live_publish(); return;
        }
        if(y>=562 && y<616 && x>=16 && x<1264){
            int i=(x-16)/156;
            if(x>=116 && x<220)stage_tab(CIRCLE);
            else if(x>=220 && x<328)stage_tab(AUTO);
            else if(i<5)stage_tab(i?AUTO+i-1:ARRANGE);
            else if(i==5)stage_tab(COPY_VIEW);
            else put(Q_STUDIO,i==6?EDIT_TURN:EDIT_UNDO,0);
            return;
        }
        if (y<100 || y>=562) return;
        int j=(y-100)/42;
        if(x<188){
            if(y<100+42*j+26){put(Q_SELECT,j,0);return;}
            wheel_target(j);drag[p]=4;drag_lane[p]=j;
        }
        if (x>=1190) {put(Q_MUTE,j,0);return;}
        if(x>=188 && x<1190){
            if(view==CIRCLE){
                if(!circle_ready)return;
                if(x>=204 && x<628 && y>=148 && y<348){
                    put(Q_SELECT,rings[(y-148)/50],0);return;
                }
                int field=-1,v=0;
                if(x>=204 && x<628 && y>=350 && y<398 && circle_blank)field=3;
                if(x>=324 && x<732 && y>=404 && y<548){
                    field=(y-404)/48;
                    int count=field?16:17;
                    v=(x-324)*count/408+(field==1);
                }
                if(field>=0)put(Q_STUDIO,EDIT_CIRCLE,(circle_epoch<<16)|(v<<6)|(field<<4)|circle_lane);
                return;
            }
            if(view==COPY_VIEW){
                if(y<220 && x>=192 && x<1184)put(Q_STUDIO,EDIT_COPY,(x-192)/62);
                else if(x>=192 && x<1184 && y>=278 && y<354)
                    stage_edit(EDIT_FLAM,edit_bar*16+(x-192)/62);
                else if(y>=382 && y<448 && edit_current()){
                    if(x>=192 && x<660)clear_pending=1;
                    if(x>=716 && x<1184)clear_pending=2;
                }else if(confirm && y>=470 && y<548 && x>=716 && x<1184)
                    stage_edit(EDIT_CLEAR,target==1);
                return;
            }
            if(view==CHAIN){
                if(y<220 && x>=192 && x<1184)put(Q_STUDIO,EDIT_CHAIN,(x-192)/62);
                else if(y>=385 && y<490)put(Q_STUDIO,x<688?EDIT_CHAIN:EDIT_CHAIN_RUN,16);
                return;
            }
            if(view==SCENE){
                int button=(x>=192 && x<678) || (x>=688 && x<1174);
                if(button && y<215){
                    if(put(Q_STUDIO,EDIT_KEEP,x>=688))cancel_blend();
                }else if(button && y>=385 && y<500){
                    if(put(Q_STUDIO,EDIT_FADE,x>=688?100:0))cancel_blend();
                }else if(x>=190 && x<=1153 && y>=255 && y<330){
                    cancel_blend();drag[p]=6;
                }
            }
            if(view==REPEAT && x>=192 && x<1182){
                if(y<375){
                    int i=(x-192)/90;
                    roll_down(ROLL_STAGE+p,i,roll_strength(y));
                }else if(y>=385 && y<476 && (x-192)%248<244)roll_rate=1u<<((x-192)/248);
                return;
            }
            if(view==AUTO && x>=192 && x<1184 && y<550){
                /* A new target can be audible before its grid is visible. */
                if(!edit_current() || edit_bar!=machine.bar)return;
                paint_start[p]=edit_epoch;origin[p]=y;
                painted[p]=0;drag[p]=5;drag_lane[p]=sound_now()|((y-100)/90<<4)|(edit_bar<<8);
            }
        }
        if(view==LAYER_VIEW && x>=188){
            int row=(y-100)/92;
            if(row>=5 || x<374 || x>1137 || layer_shown!=sound_now())return;
            int id=row<2 ? row : param_id_at(stage_layer_value(layer_shown,row));
            held_generation[p]=shown_generation;
            if(id<0)return;
            grab_absolute(p,7,id,row<2?layer_shown:-1);
        }
        if (view==ARRANGE && x>=192 && x<1184) {
            int step=machine.bar*16+(x-192)/62;
            int a=j | step<<4;
            step_press(STEP_STAGE+p,a,100);return;
        }
        if (view==MIX && x>=190) {
            drag[p]=1;drag_lane[p]=j;put(Q_SELECT,j,0);
        } else if (view==WAVE && x>=192) {
            int s=sound_now();
            if(s==empty_sound && x>=472 && x<872 && y>=268 && y<380){
                if(!rec_live && stage_rec_owner<0 && !rec_held && !seq_rec_held &&
                   !smp_len[s] && smp_version[s]==empty_take && menu_target()==s &&
                   put(Q_STAGE_RECORD,s,(int32_t)empty_take)){
                    stage_rec_owner=p;
                    empty_sound=-1;
                    if(!in_asked){in_asked=1;vibe_request(VIBE_REQ_AUDIO_INPUT);}
                }
                return;
            }
            if (rec_live==s+1 || s!=wave_sound || wave_take!=smp_version[s] || !smp_len[s]) return;
            if(y<176){
                if(y>=108 && y<164){
                    if(x<432) {
                        int live=machine.running;
                        if (live ? cue_available() : !stage_live_label)
                            put(Q_AUDITION,s|(live<<4),(int)wave_take);
                    }
                    else if(x>=872 && x<1152 && put(Q_TRIM_RESET,s,(int)wave_take))cancel_trim();
                }
                return;
            }
            if(y>=508){
                if(y>=512 && y<555 && x<1152 && (x-192)%120<116)
                    put(Q_SLICE,s|((x-192)/120<<4),(int)wave_take);
                return;
            }
            if(x>=1152)return;
            trim_take[p]=wave_take;
            int lo=trim_lo[s], hi=trim_hi[s]?trim_hi[s]:1024;
            int pos=x-192, edge=pos<(lo+hi)*960/2048?2:3;
            grab_absolute(p,edge,s,0);
            /* Grab any of the three painted pixels without moving the cut.
             * Keep the subpixel remainder per finger until release. */
            int value=edge==2?lo:hi;
            int tab=value*960/1024-(edge==2?0:3);
            origin[p]=0;
            if(pos>=tab && pos<tab+3){
                origin[p]=value*960-pos*1024;
                return;
            }
        }
    }
    if(live_touch[p] && e->id==VIBE_STAGE_MOVE){
        /* A tap always plays at full strength. Pull down to ease off,
         * back up to restore it, independent of where the finger landed. */
        touch_depth[p]=(42-clamp_x(travel(y-origin[p]),42))*127/42;
        live_publish();
    }
    if (drag[p] && (e->id==VIBE_STAGE_DOWN || e->id==VIBE_STAGE_MOVE)) {
        int v=clamp_x(x-192,960);
        if(drag[p]==1 || drag[p]==4){
            if(e->id==VIBE_STAGE_DOWN){origin[p]=x;sent_level[p]=0;first_move[p]=1;return;}
            /* Quantise cumulative distance so slow movements are retained.
             * Apply the difference to the audio thread's actual level. */
            int change=travel(x-origin[p])*127/(drag[p]==1?960:168);
            /* Keep the first-move flag until the audio queue accepts it. */
            if(change!=sent_level[p] &&
               put(Q_LEVEL_DRAG,drag_lane[p]|(p<<4)|(first_move[p]<<8),change)){
                first_move[p]=0;
                sent_level[p]=change;
            }
        }
        else if(drag[p]==7){
            if(origin[p]>=0 && origin[p]!=sound_now()){drag[p]=0;return;}
            int level=(clamp_x(x-376,760)*127+380)/760;
            if(origin[p]<0)put(Q_PARAM,drag_lane[p],level);
            else put(Q_STAGE_LAYER,origin[p]|(drag_lane[p]<<4)|(level<<5),(int32_t)held_generation[p]);
        }
        /* Round to the nearest percent so touching the painted handle
         * returns its exact value, including both ends of the track. */
        else if(drag[p]==6)put(Q_STUDIO,EDIT_BLEND,(v*100+480)/960);
        else if(drag[p]==5){
            if(paint_start[p]!=paint_epoch){drag[p]=0;return;}
            int row=drag_lane[p]>>4&7, step=(drag_lane[p]>>8)*16+clamp_x(x-192,991)/62;
            int value=clamp_x(182+90*row-y,78)*127/78;
            /* A touch starting on the baseline erases along it. Tolerate
             * four pixels of drift before an upward drag starts painting. */
            int baseline=184+90*row;
            if((e->midi[1]&VIBE_STAGE_MOD_RIGHT) ||
               (origin[p]>=baseline && y>=baseline-4))value=255;
            unsigned lane=bb_sound_pad(drag_lane[p]&15);
            /* Hosts may coalesce moves. Connect successive columns of
             * this stroke, never turning rests into hits. Treat a switch
             * between paint and erase as a new segment. */
            int from=step,old=value;
            if(e->id==VIBE_STAGE_MOVE && (last_value[p]==255)==(value==255)){
                from=last_step[p];old=last_value[p];
            }
            last_step[p]=step;last_value[p]=value;
            int direction=step<from?-1:1;
            int span=(step-from)*direction;
            for(int i=span?1:0;i<=span;i++){
                int at=from+i*direction;
                if(!(machine.pattern.lane[lane].step[at].flags&BB_STEP_ON))continue;
                int level=span? (old*(span-i)+value*i)/span:value;
                if(!put(Q_STUDIO,EDIT_LOCK,(drag_lane[p]&15)|(at<<4)|(row<<10)|(level<<13)|(painted[p]<<23)|((paint_start[p]&255u)<<24))){
                    drag[p]=0;break;
                }
                painted[p]=1;
            }
        }
        else {
            int s=drag_lane[p];
            if(s!=sound_now() || trim_take[p]!=smp_version[s]){drag[p]=0;return;}
            int cut=clamp_x(((x-192)*1024+origin[p])/960,1024);
            put(drag[p]==2?Q_TRIM_IN:Q_TRIM_OUT,s|(cut<<4),(int)trim_take[p]);
        }
    }
}
/* Build only 32 columns a draw. A different sound or take abandons stale work. */
static int peak[960], ready, last=-1;
static unsigned generation, prev_len;
static int marktxt(const char *s,int x,int y,unsigned c,int align);
static void waveform(int s)
{
    unsigned gen=smp_version[s], len=smp_len[s];
    wave_sound=empty_sound=-1;
    if(rec_live==s+1){
        unsigned frames=rec_frames;
        char target[24];
        short_name(bb_engine_at(machine.pad[bb_sound_pad(s)].engine)->name,target,20);
        vg_text(target,672,242,VG_MED,frames?RED:YELLOW,VG_CENTER);
        vg_text(frames?"RECORDING":"WAITING FOR SOUND",672,292,VG_BIG,INK,VG_CENTER);
        vg_rect(352,350,640,4,0x262626);
        if(frames)vg_rect(352,350,1+639*frames/SMP_MAX,4,RED);
        const char *hint=stage_rec_owner>=0 ? (frames?"LIFT TO FINISH":"LIFT TO CANCEL") :
            (frames?"RELEASE REC TO FINISH":"RELEASE REC TO CANCEL");
        vg_text(hint,672,387,VG_MED,GREY,VG_CENTER);
        return;
    }
    if (last!=s || generation!=gen || prev_len!=len) { ready=0;last=s;generation=gen;prev_len=len; }
    if(!len && !(gen&1) && gen==smp_version[s]){
        if(rec_live || stage_rec_owner>=0 || rec_held || seq_rec_held){
            vg_text("RELEASE RECORD FIRST",672,312,VG_BIG,GREY,VG_CENTER);
            return;
        }
        empty_sound=s;empty_take=gen;
        vg_text("AUDIO IN",672,218,VG_MED,GREY,VG_CENTER);
        vg_rect(472,268,400,112,0x41202e);
        vg_rect(472,376,400,4,RED);
        face_text("HOLD TO RECORD",672,306,FACE_BOLD|FACE_ASIS,INK,1);
        vg_text("PLAY A SOUND    /    LIFT TO FINISH",672,410,VG_MED,GREY,VG_CENTER);
        return;
    }
    if (!len || (gen & 1) || len > SMP_MAX) return;
    int end=ready+32;
    while (ready<960 && ready<end) {
        unsigned j=ready++, max=0;
        for (unsigned i=len*j/960;i<len*(j+1)/960;i++) {
            int n=__atomic_load_n(&smp[s][i],__ATOMIC_RELAXED);unsigned a=n<0?-n:n;if(a>max)max=a;
        }
        peak[j]=max*146/32768;
    }
    unsigned lo=trim_lo[s], hi=trim_hi[s], hz=smp_rate[s];
    if(!hi)hi=1024;
    if(hi<=lo || hi>1024 || !hz)return;
    if(smp_version[s]!=gen)return;
    wave_sound=s;wave_take=gen;
    int a=lo*960/1024,b=hi*960/1024;
    /* Source time, independent of the host rate and the struck pitch. */
    /* the words in the Stage's capitals, as on the other views (Codex, 26 December) */
    const char *labels[]={"IN MS","RANGE MS","OUT MS"};
    unsigned points[]={lo,hi-lo,hi};
    for(int i=0;i<3;i++){
        char ms[16];int x=504+i*148;
        unsigned t=(unsigned)(((uint64_t)points[i]*len*1000u+hz*512u)/((uint64_t)hz*1024u));
        marktxt(labels[i],x,108,0xa9acb2,1);
        vg_text(vg_itoa(t,ms),x,130,VG_BIG,INK,VG_CENTER);
    }
    stage_live_label=machine.running;
    int blocked=stage_live_label&&!cue_available();
    {int tw=marktxt(blocked?"STOP TO HEAR":stage_live_label?"CUE":"AUDITION",312,126,blocked?0xa9acb2:0xf1efe6,1);
     if(!blocked)vg_rect(312-tw/2,150,tw,2,PINK);}
    marktxt("RESET RANGE",1012,126,0xa9acb2,1);
    vg_rect(192,342,960,1,0x262626);
    for (int j=0;j<ready;j++) vg_rect(192+j,342-peak[j],1,1+peak[j]*2,j>=a&&j<b?PINK:GREY);
    /* The slice buttons divide the selected range, not the whole take. */
    if(b-a>=96)for(int i=1;i<8;i++){
        int x=192+(lo*8+(hi-lo)*i)*960/8192;
        vg_rect(x,176,1,12,INK);vg_rect(x,496,1,12,INK);
    }
    vg_rect(192+a,172,3,340,INK);vg_rect(189+b,172,3,340,INK);
    if(!slice_ready(len,lo,hi)){
        marktxt(len<16?"TAKE TOO SHORT TO SLICE":"WIDEN RANGE TO SLICE",672,525,0xa9acb2,1);
        return;
    }
    for(int i=0;i<8;i++){
        char number[5];vg_rect(196+120*i,553,108,1,0x262626);
        marktxt("SLICE",205+120*i,525,0xa9acb2,0);
        vg_text(vg_itoa(i+1,number),288+120*i,523,VG_MED,INK,VG_RIGHT);
    }
}
/* Stage proposal 01. All drawing stays in the native RGB565 renderer. */
enum {Coal=0x101114, Key=0x2a2c30, Dust=0xa9acb2, Ivory=0xf1efe6, Azure=0x49a5ff, Rose=0xff549c, Acid=0xffdc30};
static void cap(int x,int y,int w,int h,unsigned c){
    vg_rect(x+2,y,w-4,h,c);vg_rect(x,y+2,2,h-4,c);vg_rect(x+w-2,y+2,2,h-4,c);
}
static int track_w(const char *s){
    int n=(int)strlen(s);
    return face_text_w(s,FACE_ASIS|FACE_WORD)+(n>1?(n-1):0);
}
static int marktxt(const char *s,int x,int y,unsigned c,int align){
    int f=FACE_ASIS|FACE_WORD,w=track_w(s);
    x-=align==2?w:align?w/2:0;
    for(;*s;s++){
        char g[2]={*s,0};
        x+=face_text(g,x,y,f,c,0)+1;
    }
    return w;
}
static void tile(int x,int y,int width,int height,const char *text,unsigned color){
    unsigned c=color==SHADE?Key:color==INK?Ivory:color==PINK?Rose:color==SKY?Azure:color;
    cap(x+1,y+1,width-2,height-3,c);
    marktxt(text,x+width/2,y+height/2-9,c==Key?Ivory:Coal,1);
}
/* Will's two round marks, cut square-on so that they can be dark on a lit key: a dot for a hit with its own
 * settings, a ring for a flam's grace hit. */
static void key_dot(int x,int y,unsigned c){vg_rect(x-2,y-4,4,8,c);vg_rect(x-4,y-2,8,4,c);vg_rect(x-3,y-3,6,6,c);}
static void key_ring(int x,int y,unsigned c){
    vg_rect(x-3,y-6,6,2,c);vg_rect(x-3,y+4,6,2,c);vg_rect(x-6,y-3,2,6,c);vg_rect(x+4,y-3,2,6,c);
    vg_rect(x-5,y-5,2,2,c);vg_rect(x+3,y-5,2,2,c);vg_rect(x-5,y+3,2,2,c);vg_rect(x+3,y+3,2,2,c);
}
/* a filled round mark, soft at its edge */
static void disc(float cx,float cy,float r,uint32_t rgb)
{
    uint16_t c=ink565(rgb);
    for(int y=(int)(cy-r-1);y<=(int)(cy+r+1);y++)for(int x=(int)(cx-r-1);x<=(int)(cx+r+1);x++){
        float dx=(float)x+0.5f-cx,dy=(float)y+0.5f-cy,d2=dx*dx+dy*dy;
        if(d2<(r+0.5f)*(r+0.5f))face_px(x,y,c,r-__builtin_sqrtf(d2)+0.5f);
    }
}
static void fx_stamp(int i,int x,int y,unsigned c){
    int type=i%4;
    if(i<4){
        int n=1<<type;
        for(int j=0;j<n;j++)vg_rect(x-20+j*40/n,y-8,40/n-2,16,c);
    }else if(i<8){
        for(int j=0;j<4;j++){
            int h=type==0?15:(type==1?(j==1?3:15):type==2?(4+4*j):((j&1)?3:15));
            vg_rect(x-19+j*10,y+8-h,7,h,c);
        }
    }else if(i<12){
        for(int j=0;j<2;j++){
            int l=x-18+20*j;
            if(!type)vg_rect(x-2,y-9,4,18,c);
            else if(type==3)vg_tri(l+16*j,y-8,l+16*j,y+8,l+16*(1-j),y,c);
            else vg_rect(l,y-8,j==type-1?16:2,16,c);
        }
    }else for(int j=0;j<8;j++){
        int h=type==0?8-j:type==1?j+1:type==2?((j&2)?7:3):(j==3||j==4?1:8);
        vg_rect(x-19+j*5,y-h,3,h*2,c);
    }
}
static void stage_tools(const bb_inst *m,unsigned now)
{
    char b[24];
    if(view==AUTO){
        edit_epoch=paint_epoch;edit_lane=m->selected;edit_bar=m->bar;edit_drawn=1;
        const bb_lane *lane=&m->pattern.lane[edit_lane];
        const char *names[]={"VELOCITY","LEVEL","PITCH","DECAY","TONE"};
        for(int r=0;r<5;r++)for(int i=0;i<16;i++){
            int x=192+62*i,y=100+r*90;unsigned t=edit_bar*16+i;
            const bb_step *a=&lane->step[t];
            int v=r?(a->lock?m->pattern.lock[a->lock-1][r-1]:255):bb_lane_velocity(lane,t);
            if(!r&&!v)v=255;
            /* a hit can be drawn on: a faint column. What is set stands in it as a bar, its value above. */
            cap(x,y+18,58,64,(a->flags&BB_STEP_ON)?0x3c4047:0x1f2126);
            if(v!=255 && (a->flags&BB_STEP_ON)){
                int height=1+v*62/127;
                vg_rect(x,y+82-height,59,height,r?Azure:Rose);
                vg_text(vg_itoa(v,b),x+29,y+(height>40?60:82-height-22),VG_MED,height>40?PAPER:INK,VG_CENTER);
            }
            if(i==0)marktxt(names[r],x+2,y,Dust,0);
            vg_rect(x,y+84,59,2,t==now?INK:a->flags&BB_STEP_ON?GREY:i%4==0?0x4A4A4A:0x262626);
        }
    }else if(view==CHAIN||view==COPY_VIEW){
        unsigned used=bb_inst_pattern_used(m);
        for(int i=0;i<16;i++)tile(192+i*62,100,58,108,vg_itoa(i+1,b),(used>>i&1)?SKY:SHADE);
        if(view==COPY_VIEW){
            if(!edit_current())clear_pending=0;
            edit_epoch=paint_epoch;edit_lane=m->selected;edit_bar=m->bar;edit_drawn=1;
            clear_shown=clear_pending;
            if(!notice)marktxt("COPY TO AN EMPTY SLOT   /   BLUE SLOTS ARE TAKEN",686,76,Dust,1);
            marktxt("FLAM   /   TAP A STEP TO ADD OR REMOVE A GRACE HIT",686,238,Ivory,1);
            for(int i=0;i<16;i++){
                unsigned at=edit_bar*16+i,f=m->pattern.lane[edit_lane].step[at].flags;
                int x=192+62*i;
                tile(x,278,58,76,vg_itoa(i+1,b),f&BB_STEP_FLAM?PINK:f&BB_STEP_ON?SKY:SHADE);
                if(f&BB_STEP_FLAM)vg_rect(x+17,335,24,2,PINK);
                if(at==now)vg_rect(x+4,278,50,2,INK);
            }
            char clear_name[24]="CLEAR ";
            short_name(bb_engine_at(m->pad[edit_lane].engine)->name,clear_name+6,12);
            tile(192,382,468,66,clear_name,clear_pending==1?RED:SHADE);
            tile(716,382,468,66,"CLEAR PATTERN",clear_pending==2?RED:SHADE);
            if(clear_pending){
                tile(192,470,468,78,"CANCEL",INK);
                tile(716,470,468,78,clear_pending==1?"CONFIRM SOUND":"CONFIRM PATTERN",RED);
            }else marktxt("CLEAR REMOVES STEPS ACROSS ALL BARS   /   UNDO RESTORES",686,502,Dust,1);
        }
        else {
            unsigned count=chain_len;
            int on=chain_on && count, active=on && m->running && chain_ready==CHAIN_PLAYING;
            int next=on?(m->running?(int)chain_at:0):-1;
            int current=active?(next+(int)count-1)%(int)count:-1;
            const char *hint=!on?"TAP LIT PATTERNS IN ORDER    /    ONE BAR PER SLOT":
                !m->running?"PRESS PLAY TO START AT SLOT 1":
                m->fill_now?"FILL    /    NEXT SLOT WAITS":"END CHAIN TO EDIT THE ORDER";
            marktxt(hint,686,230,Dust,1);
            for(int i=0;i<8;i++){
                int x=192+i*124, now_slot=i==current, queued=i==next;
                tile(x,266,118,91,i<(int)count?vg_itoa(chain[i]+1,b):"-",
                     now_slot?PINK:queued?SKY:i<(int)count?INK:SHADE);
                if(now_slot || queued)
                    vg_text(now_slot?"NOW":"NEXT",x+59,270,VG_SMALL,Coal,VG_CENTER);
            }
            if(!on && count)tile(192,385,485,105,"REMOVE LAST",INK);
            if(count)tile(688,385,491,105,on?"END CHAIN":"LOOP CHAIN",on?INK:SKY);
        }
    }else if(view==SCENE){
        for(int i=0;i<2;i++){
            tile(192+496*i,100,486,115,i?"KEEP B":"KEEP A",m->scene_have>>i&1?PINK:SHADE);
            tile(192+496*i,385,486,115,i?"FADE TO B":"FADE TO A",m->scene_have>>i&1?PINK:SHADE);
        }
        cap(192,280,960,24,Key);vg_rect(192,280,m->scene_at*960/100,24,Rose);
        vg_rect(190+m->scene_at*960/100,272,4,40,INK);
        unsigned have=m->scene_have;
        if(have==3){
            int at=m->scene_at;
            char a[16]="A  ",bval[16]="B  ";
            vg_itoa(100-at,a+3);vg_itoa(at,bval+3);
            k_cat(a,"%");k_cat(bval,"%");
            vg_text(a,192,239,VG_MED,INK,VG_LEFT);
            vg_text(bval,1152,239,VG_MED,INK,VG_RIGHT);
            marktxt("DRAG OR USE EXPRESSION PEDAL",672,338,Dust,1);
        }else{
            vg_text("A",192,239,VG_MED,GREY,VG_LEFT);
            vg_text("B",1152,239,VG_MED,GREY,VG_RIGHT);
            const char *hint=!have?"TAP KEEP A OR KEEP B TO STORE THIS MIX":
                have==1?"CHANGE THE MIX    /    KEEP B":"CHANGE THE MIX    /    KEEP A";
            marktxt(hint,672,338,Ivory,1);
        }
    }else if(view==REPEAT){
        const char *label[]={"1/16","1/32","1/64","1/128"};
        for(int i=0;i<11;i++){
            /* the drums as their figures, as on the menu's Rolls page: white with a line when held */
            int held=rolls>>i&1;
            int xx=192+i*90;
            cap(xx,104,84,262,held?0x51243d:Key);
            marktxt(vg_itoa(i+1,b),xx+42,123,held?Rose:Ivory,1);
            for(int k=0;k<7;k++)vg_rect(xx+7,154+k*27,5,2,GREY);
            face_figure(bb_engine_at(m->pad[bb_sound_pad(i)].engine)->kind,(float)(192+i*90+43),236.0f,0.56f,0xFFFFu,held?INK:Rose);
            if(held){
                unsigned value=roll_value[i], div=value>>8;
                int x=192+i*90+13;
                vg_rect(x,300,60,3,SHADE);
                vg_rect(x,300,(int)(value&127)*60/127,3,PINK);
                if(div && div<=8)vg_text(label[__builtin_ctz(div)],x+30,318,VG_SMALL,INK,VG_CENTER);
            }
        }
        for(int i=0;i<4;i++)tile(192+i*248,385,244,91,label[i],roll_rate==(1u<<i)?SKY:SHADE);
        marktxt("HOLD WHILE PLAYING   /   SLIDE UP FOR LOUDER   /   RATE SETS NEXT HOLD",686,505,Dust,1);
    }
    if(notice)vg_text(tips[notice],686,76,VG_MED,RED,VG_CENTER);
    else if(view==AUTO)marktxt("DRAG A HIT   /   SWIPE THE BASELINE TO CLEAR",686,76,Dust,1);
    const char *tools[]={"STEPS","AUTOMATE","CHAIN","SCENES","ROLLS","COPY / EDIT","SHIFT +1",redo?"REDO":"UNDO"};
    tile(16,566,96,43,"STEPS",view==ARRANGE?INK:SHADE);
    tile(116,566,100,43,"EUCLID",view==CIRCLE?INK:SHADE);
    if(view==ARRANGE)for(int j=0;j<11;j++){
        if(!m->pattern.euclid[bb_sound_pad(j)][BB_EUCLID_HITS])continue;
        vg_circle(126,586,5,Rose);vg_circle(126,586,3,Key);
        break;
    }
    tile(220,566,103,43,"AUTO",view==AUTO?INK:SHADE);
    for(int i=2;i<8;i++)tile(16+i*156,566,151,43,tools[i],(i==0&&view==ARRANGE)||(i>=1&&i<=5&&view==AUTO+i-1)?INK:SHADE);
}

/* The host can change its exposed buses during a session. Only advertise
 * separate outputs that outs_send can actually deliver this frame. */
static void stage_routes(int count)
{
    unsigned pulse=sync_set[SY_PULSE];
    int phones=vibe_cue_host();
    marktxt("SOUND",18,76,Dust,0);
    if(count>OUTS_FIRST)marktxt("OUT",184,76,Azure,2);
    if(notice)return;
    vg_text(pulse==PULSE_OUTR?"MONO 1   CLOCK 2":"MIX 1 + 2",204,76,VG_MED,INK,VG_LEFT);
    if(pulse==PULSE_OUT3)
        vg_text(count>=3?"CLOCK 3":"OUT 3 UNAVAILABLE",470,76,VG_MED,count>=3?INK:RED,VG_LEFT);
    const char *label=phones?"PHONES   MIX":"NO SEPARATE CUE";
    if(pulse==PULSE_PHONES)label=phones?"PHONES   CLOCK ONLY":"CLOCK UNAVAILABLE";
    if(pulse==PULSE_CLICK)label=phones?"PHONES   MIX + CLICK":"CLICK UNAVAILABLE";
    int missing=!phones && (pulse==PULSE_PHONES || pulse==PULSE_CLICK);
    vg_text(label,876,76,VG_MED,missing?RED:phones?INK:GREY,VG_CENTER);
    marktxt("LEVEL",1180,76,Dust,2);
}

static void circle_draw(const bb_inst *m)
{
    static const unsigned colours[]={Rose,Azure,Acid,Ivory};
    static const char *const label[]={"HITS","LENGTH","TURN"};
    char b[24];int count=0,chosen=sound_now(),slot=-1;
    unsigned tick=bb_inst_pos(m);
    circle_ready=0;circle_epoch=paint_epoch;circle_lane=chosen;
    for(int phase=1;phase>=0;phase--){
        for(int j=0;j<11;j++){
            if(!!m->pattern.euclid[bb_sound_pad(j)][0]!=phase)continue;
            if(count<4){if(j==chosen)slot=count;rings[count++]=j;}
        }
        if(phase)circle_blank=!count;
    }
    if(slot<0){slot=3;rings[3]=chosen;}
    face_text("EUCLID",205,102,FACE_BOLD|FACE_ASIS,Ivory,0);
    marktxt("HITS   /   LENGTH",617,115,Dust,2);
    for(int i=0;i<4;i++){
        unsigned lane=bb_sound_pad(rings[i]),n=bb_euclid_steps(&m->pattern,lane);
        const bb_lane *l=&m->pattern.lane[lane];
        unsigned colour=l->mute?Dust:colours[i], at=(tick/(l->rate?l->rate:BB_RATE_X1))%n;
        int y=148+i*50,r=203-i*40;
        cap(204,y,424,45,i==slot?0x30343c:Key);
        vg_rect(204,y,6,45,colour);
        short_name(bb_engine_at(m->pad[lane].engine)->name,b,12);
        marktxt(b,228,y+15,i==slot?Ivory:Dust,0);
        marktxt(vg_itoa(m->pattern.euclid[lane][0],b),527,y+15,colour,1);
        marktxt("/",556,y+15,Dust,1);
        marktxt(vg_itoa(n,b),595,y+15,Ivory,1);
        float xx[16],yy[16];int prev=-1,first=-1;
        for(unsigned k=0;k<n;k++){
            float a=k*6.2831853f/n;
            xx[k]=955+r*fm_sinf(a);yy[k]=323-r*fm_cosf(a);
            if(bb_euclid_over(&m->pattern,lane,k)){
                if(prev>=0)face_line(xx[prev],yy[prev],xx[k],yy[k],i==slot?3:2,colour);
                else first=k;
                prev=k;
            }
        }
        if(first>=0&&first!=prev)face_line(xx[prev],yy[prev],xx[first],yy[first],i==slot?3:2,colour);
        for(unsigned k=0;k<n;k++){
            int hit=bb_euclid_over(&m->pattern,lane,k);
            if(m->running&&k==at){vg_circle(xx[k],yy[k],13,Ivory);vg_circle(xx[k],yy[k],10,Coal);}
            vg_circle(xx[k],yy[k],hit?7:3,hit?colour:0x626672);
        }
    }
    if(circle_blank)tile(204,350,424,44,"TRY FOUR RINGS",Acid);
    else marktxt("SELECT A SOUND   /   TAP A VALUE",205,363,Dust,0);
    unsigned lane=bb_sound_pad(chosen),n=bb_euclid_steps(&m->pattern,lane);
    for(int f=0;f<3;f++){
        int y=404+f*48, cells=f?16:17;
        marktxt(label[f],205,y+13,colours[slot],0);
        for(int k=0;k<cells;k++){
            unsigned v=k+(f==1),active=v==(f==1?n:m->pattern.euclid[lane][f]);
            int valid=f==1||v<n+(f==0),l=324+(k*408+cells-1)/cells,w=324+((k+1)*408+cells-1)/cells-l;
            cap(l,y,w-2,42,active?colours[slot]:valid?Key:Coal);
            if(valid)vg_text(vg_itoa(v,b),l+w/2-1,y+14,VG_SMALL,active?Coal:Ivory,VG_CENTER);
        }
    }
    circle_ready=1;
}

void vibe_on_stage(uint16_t *fb,int w,int h)
{
    sync_host_stop();
    bb_inst *m=&machine;char buf[24];
    face_into(fb,w,h);vg_rect(0,0,w,h,Coal);
    unsigned now=m->running?(bb_inst_pos(m)/BB_STEP_TICKS)%(m->bars*16u):999;
    int outputs=view==MIX?vibe_output_count():0;
    vg_rect(0,0,1280,70,Ivory);
    for(int i=0;i<3;i++){
        int x=16+i*11;
        for(int z=0;z<26;z++)vg_rect(x+(25-z)*8/26,20+z,9,1,Coal);
    }
    marktxt("BIG BEAT",69,14,Coal,0);
    marktxt("PAT",69,38,Coal,0);
    marktxt(vg_itoa(bb_inst_pattern_now(m)+1,buf),115,38,Coal,0);
    unsigned next=bb_inst_pattern_cued(m);
    if(next){vg_tri(144,40,144,52,152,46,Coal);marktxt(vg_itoa(next,buf),156,38,Coal,0);}
    fill_button=!m->running?0:m->fill_cue?2:1;
    if(fill_button){
        unsigned hi=fill_button==2||m->fill_now;
        cap(192,12,150,50,hi?Rose:Key);
        marktxt(fill_button==2?"CANCEL FILL":m->fill_now?"FILL NOW":"FILL",267,17,hi?Coal:Ivory,1);
        vg_itoa(m->tempo,buf);k_cat(buf," BPM");
        marktxt(buf,267,39,hi?Coal:Dust,1);
    }
    else{
        face_text(vg_itoa(m->tempo,buf),263,19,FACE_BOLD,Coal,2);
        marktxt("BPM",274,30,Coal,0);
    }
    for(unsigned i=0;i<4;i++){
        int l=tabs[i].left,r=tabs[i].right, on=view==tabs[i].page || (!i&&view>=AUTO&&view<=COPY_VIEW);
        if(on)cap(l+2,12,r-l-4,46,Coal);
        marktxt(i?tabs[i].label:"SEQ",(l+r)/2,27,on?Ivory:Coal,1);
    }
    for(int b=0;b<4;b++){
        int x=820+b*65;int on=b==m->bar;
        unsigned c=on?Ivory:b<m->bars?Coal:0x9c9c99;
        cap(x,12,61,46,on?Coal:0xd7d6cf);
        marktxt(vg_itoa(b+1,buf),x+8,16,c,0);
        if(now/16==(unsigned)b)cap(x+45,18,10,10,on?Ivory:0x0061ab);
        if(b<m->bars) for(int i=0;i<16;i++){
            int hits=0;
            for(int j=0;j<11;j++)hits+=!!(m->pattern.lane[bb_sound_pad(j)].step[b*16+i].flags&BB_STEP_ON);
            int height=hits>4?14:2+hits*3;
            vg_rect(x+7+i*3,51-height,2,height,on?Azure:c);
        }
    }
    cap(1101,12,163,46,m->running?Coal:Azure);
    if(m->running)vg_rect(1139,27,16,16,Ivory);else vg_tri(1139,24,1139,46,1157,35,Coal);
    marktxt(m->running?"STOP":"PLAY",1170,27,m->running?Ivory:Coal,0);
    if(view==MIX)stage_routes(outputs);
    else marktxt("SOUND",18,76,Dust,0);
    marktxt("MUTE",1228,76,Dust,1);
    if(!notice && view==ARRANGE && m->held<BB_STEPS){
        unsigned t=m->held;
        const bb_lane *lane=&m->pattern.lane[m->selected];
        const bb_step *a=&lane->step[t];
        unsigned v=bb_lane_velocity(lane,t);
        marktxt("STEP",204,76,Rose,0);
        marktxt(vg_itoa(t+1,buf),274,76,Ivory,0);
        marktxt("VELOCITY",358,76,Dust,0);
        marktxt(v?vg_itoa(v,buf):"DEFAULT",474,76,Ivory,0);
        marktxt("HITS",624,76,Dust,0);
        marktxt(vg_itoa(1+((a->flags>>2)&3),buf),687,76,Ivory,0);
        marktxt("NUDGE",784,76,Dust,0);
        marktxt(vg_itoa(a->nudge,buf),878,76,Ivory,0);
        marktxt(a->flags&BB_STEP_ACCENT?"ACCENT":a->flags&BB_STEP_SOFT?(a->flags&BB_STEP_GHOST?"GHOST":"SOFT"):"NORMAL",1146,76,Rose,2);
    }else if(!notice && view==ARRANGE){
        for(int i=0;i<16;i++){
            unsigned t=m->bar*16+i;
            int x=192+i*62+30;
            if(t==now)cap(x-24,74,48,23,m->recording?RED:Ivory);
            marktxt(vg_itoa(t+1,buf),x,77,t==now?Coal:i%4?Dust:Ivory,1);
        }
    }
    if(!notice && (view==LAYER_VIEW || view==WAVE)){
        short_name(bb_engine_at(m->pad[m->selected].engine)->name,buf,12);
        marktxt(buf,204,76,Rose,0);
        if(view==LAYER_VIEW){
            marktxt("BODY + WIRE   /   THIS DRUM",388,76,Rose,0);
            marktxt("SPACE   /   WHOLE KIT",1136,76,Acid,2);
        }
    }
    int capture=rec_live;
    for(int j=0;j<11;j++) {
        unsigned lane=bb_sound_pad(j);int y=100+42*j,chosen=m->selected==lane;
        const bb_lane *l=&m->pattern.lane[lane];
        short_name(bb_engine_at(m->pad[lane].engine)->name,buf,12);
        if(chosen)cap(12,y+2,173,36,0x20364d);
        if(capture==j+1)vg_rect(4,y+2,4,20,rec_frames?RED:YELLOW);
        unsigned c=chosen?Azure:l->mute?GREY:Ivory;
        face_figure(bb_engine_at(m->pad[lane].engine)->kind,31,y+15,0.155f,0xffff,c);
        int len=(int)strlen(buf);
        while(len && track_w(buf)>(outputs>OUTS_FIRST?91:132))buf[--len]=0;
        if(OUTS_FIRST+j<outputs){char bus[8]; marktxt(vg_itoa(OUTS_FIRST+j+1,bus),170,y+7,Azure,1);}
        marktxt(buf,49,y+7,c,0);
        vg_rect(16,y+28,168,5,0x383b40);
        vg_rect(16,y+28,168*m->pad[lane].volume/127,5,chosen?Azure:0x81848a);
        cap(1196,y+3,68,34,l->mute?Rose:Key);
        marktxt("M",1230,y+12,l->mute?Coal:Dust,1);
        /* Steps edits the lane, not the global clock. Project this pass
         * of its independent Euclidean cycle onto that lane only. */
        unsigned cycle=0,length=0;
        if(view==ARRANGE && m->pattern.euclid[lane][BB_EUCLID_HITS]){
            length=l->length && l->length<=BB_STEPS?l->length:16;
            if(m->running)cycle=bb_lane_pass(l,bb_inst_pos(m))*length;
        }
        if(view==ARRANGE) for(int i=0;i<16;i++){
            int x=192+62*i+2+(i%4==0?2:0),width=58-((i%4==3||i%4==0)?3:0);unsigned t=m->bar*16+i;
            unsigned f=l->step[t].flags,v=bb_lane_velocity(l,t);
            unsigned bg=chosen?0x243446:i%4==0?0x34363b:Key;
            if(t==now)bg=0x46474b;
            cap(x,y+3,width,34,bg);
            if(f&BB_STEP_ON){
                /* Will's circles in the keys: the key is the place, the disc is the hit. As large as it is struck,
                 * ivory for an accent, one disc for each repeat; a pink dot for its own settings, a ring for a flam. */
                unsigned col=l->mute?0x62656c:f&BB_STEP_ACCENT?Ivory:Azure;
                unsigned strength=(f&BB_STEP_ACCENT)?127:v?v:(f&BB_STEP_SOFT)?((f&BB_STEP_GHOST)?40:72):100;
                int n=1+((f>>2)&3);
                /* size is strength, for one strike or several: a repeat's discs keep their largest size at full
                 * strength and shrink with it (Codex's check of 26 against 100, 26 December) */
                float cy=(float)y+20.0f,k=0.45f+0.55f*(float)strength/127.0f;
                float r=n>1?(n>2?5.0f:8.0f)*k:6.0f+(float)strength*8.5f/127.0f;
                for(int a=0;a<n;a++)disc((float)x+(float)width*((float)a+0.5f)/(float)n,cy,r,col);
                if(f&BB_STEP_FLAM)face_ring((float)x+8.0f,(float)y+11.0f,3.5f,1.5f,l->mute?0x62656c:Ivory);
                if(l->step[t].lock)disc((float)(x+width)-8.0f,(float)y+11.0f,3.0f,Rose);
            }else if(t<length && bb_euclid_over(&m->pattern,lane,cycle+t)){
                /* a step Euclid supplies: a hollow ring, pink, in the size of a hit */
                vg_circle(x+width/2,y+20,8,l->mute?Dust:Rose);
                vg_circle(x+width/2,y+20,5,bg);
            }else vg_rect(x+width/2-2,y+18,4,4,chosen?0x547293:0x494c51);
            if(t==now)vg_rect(x,y+38,width,3,m->recording?RED:Ivory);
            if(m->held==t&&chosen){vg_rect(x,y+3,width,4,Rose);vg_rect(x,y+33,width,4,Rose);}
        } else if(view==MIX) {
            int v=m->pad[lane].volume,x=192+960*v/127;
            cap(192,y+7,960,27,Key);
            vg_rect(192,y+7,x-192,27,chosen?Azure:0x555d68);
            for(int k=1;k<16;k++)vg_rect(192+k*60,y+7,2,k%4?6:13,Coal);
            cap(x-3,y+4,6,33,Ivory);
            marktxt(vg_itoa(v,buf),1189,y+12,Ivory,2);
        }
    }
    if(view==LAYER_VIEW){
        static const char *const names[]={"BODY","WIRE","EARLY","MIX","TAIL"};
        layer_shown=sound_now(); shown_generation=__atomic_load_n(&layer_generation[layer_shown],__ATOMIC_ACQUIRE);
        for(int row=0;row<5;row++){
            int y=100+row*92,v=*stage_layer_value(layer_shown,row);
            unsigned ink=row<2?Rose:Acid;
            cap(192,y+3,992,82,Key);
            marktxt(row<2?"DRUM":"SPACE",210,y+12,ink,0);
            face_text(names[row],210,y+35,FACE_BOLD|FACE_ASIS,Ivory,0);
            vg_rect(376,y+26,760,36,Coal);
            vg_rect(376,y+26,760*v/127,36,ink);
            for(int a=1;a<32;a++)vg_rect(376+a*760/32,y+26,2,a%4?9:19,Key);
            cap(374+760*v/127,y+19,5,50,Ivory);
            marktxt(vg_itoa(layer_percent(v),buf),1180,y+36,Ivory,2);
        }
    }
    if(view==WAVE)waveform(sound_now());
    if(view==CIRCLE)circle_draw(m);
    stage_tools(m,now);
    for(int i=0;i<16;i++){
        int down=live_mask>>i&1,x=16+78*i;
        unsigned c=i<4?Azure:i<8?Acid:i<12?Ivory:Rose;
        cap(x,622,73,76,down?Ivory:c);
        fx_stamp(i,x+36,644,Coal);
        marktxt(live_label[i],x+36,669,Coal,1);
        if(down){vg_rect(x+3,624,67,5,Coal);vg_rect(x+4,689,66*live_depth[i]/127,6,Coal);}
    }
    if(!retry_set && !sync_retry && !kit_name_wait && !sample_refused){
        const char *groups[]={"REPEAT","RHYTHM","STEREO","TONE"};
        for(int i=0;i<4;i++)marktxt(groups[i],169+i*312,701,Dust,1);
    }
    save_warning(640,699);
}
