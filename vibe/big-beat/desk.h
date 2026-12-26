/* SPDX-License-Identifier: GPL-3.0-only */
enum { BROWSE=1, BANK, DUP, ROLL, KITS, GROOVES };
static int desk_last=BROWSE;   /* MENU returns to the page last used; Sound the first time */
static int desk, candidate, focus_slot;
static int menu_drum=-1, candidate_drum;
static uint32_t menu_mark;
static int menu_target(void)
{
    uint32_t left=menu_mark-__atomic_load_n(&answered,__ATOMIC_ACQUIRE);
    return menu_drum>=0 && left && left<=ASKS ? menu_drum : sound_now();
}
static void menu_selection(unsigned what,int a,int b,uint32_t mark)
{
    int from=menu_target(),to=from;
    if(what==Q_SOUND_TURN)to=(from+a+(int)BB_SOUNDS)%(int)BB_SOUNDS;
    else if(what==Q_SELECT)to=a;
    else if(what==Q_PARAM)to=b-1;
    if((unsigned)to>=BB_SOUNDS)return;
    menu_drum=to;menu_mark=mark;
    if(desk==BROWSE && (to!=candidate_drum || what==Q_SELECT || what==Q_KIT)){
        candidate_drum=to;
        candidate=machine.pad[bb_sound_pad(to)].engine;
    }
}
static unsigned strength(float f){return f<=0?127:f>=1?127:(unsigned)(1+126*f);}
/* the factory grooves as a list (the SONGS shelf is not in this version) */
static int groove_at=1;
static int groove_songs(int g){const char *sh=bb_factory_shelf_name(bb_factory_shelf((unsigned)g));return sh[0]=='S'&&sh[1]=='O'&&sh[2]=='N'&&sh[3]=='G';}
static void groove_step(int d,int shelf)
{
    int n=(int)bb_inst_groove_count(),dir=d<0?-1:1;
    for(;n&&d;d-=dir){
        int from=(int)bb_factory_shelf((unsigned)groove_at),g=groove_at;
        for(int i=0;i<n;i++){
            g+=dir;if(g<1||g>n)break;
            if(groove_songs(g))continue;
            if(shelf&&(int)bb_factory_shelf((unsigned)g)==from)continue;
            groove_at=g;break;
        }
        if(shelf&&dir<0)while(groove_at>1&&bb_factory_shelf((unsigned)groove_at-1)==bb_factory_shelf((unsigned)groove_at))groove_at--;   /* back: to that shelf's first */
    }
}
static void desk_open(int mode)
{
    panel_rolls_off();
    desk=mode; notice=0; if(mode)desk_last=mode;
    candidate_drum=menu_target();candidate=machine.pad[bb_sound_pad(candidate_drum)].engine;
    focus_slot=machine.pat_now;
    if(mode==KITS){if(wav_page&&!kit_loading){wav_page=0;kit_at=0;} kits_look();}
    if(mode==GROOVES){groove_at=machine.groove?(int)machine.groove:1;if(groove_songs(groove_at))groove_step(1,0);}
}
static void browse(int delta,int kind)
{
    int count=machine.engines,dir=delta<0?-1:1;
    if(!count)return;
    for(int i=0;i<64 && delta;i++,delta-=dir){
        unsigned old=vibe_listed_kind(candidate);
        for(int k=0;k<count;k++){
            candidate=(candidate+count+dir)%count;
            unsigned next=vibe_listed_kind(candidate);
            if(next!=BB_ENGINE_RETIRED && (!kind||old!=next))break;
        }
    }
}
/* Six keys, six fixed meanings: a page each, and Undo. No key means two things. */
static const uint8_t desk_page[6]={BROWSE,BANK,KITS,GROOVES,0,ROLL};
/* the grooves on the page: the chosen one near the middle, the page always full */
static void groove_rows(int row[KIT_ROWS])
{
    int n=(int)bb_inst_groove_count(),lo=groove_at,hi=groove_at,have=1;
    for(int pass=0;pass<2;pass++){
        for(int k=lo-1,want=pass?KIT_ROWS:4;k>=1&&have<want;k--)if(!groove_songs(k)){lo=k;have++;}
        for(int k=hi+1;k<=n&&have<KIT_ROWS;k++)if(!groove_songs(k)){hi=k;have++;}
    }
    int r=0;for(int k=lo;k<=hi&&r<KIT_ROWS;k++)if(!groove_songs(k))row[r++]=k;
    while(r<KIT_ROWS)row[r++]=0;
}
/* the chosen groove's first bar, read from the factory without loading it: a bit a step for each sound, and its accents */
static uint32_t groove_on[BB_SOUNDS],groove_acc[BB_SOUNDS];static int groove_seen,groove_steps=16;
static void groove_look(void)
{
    static bb_inst look;static int made;
    if(groove_seen==groove_at)return;
    if(!made){bb_inst_init(&look,bb_engine_count(),bb_engine_for_note);made=1;}
    bb_inst_groove(&look,(unsigned)groove_at);
    groove_steps=look.pattern.lane[0].rate==BB_RATE_TRIPLET?24:16;
    for(unsigned s=0;s<BB_SOUNDS;s++){
        const bb_lane *l=&look.pattern.lane[bb_sound_pad(s)];uint32_t on=0,acc=0;
        for(int k=0;k<groove_steps;k++){if(l->step[k].flags&BB_STEP_ON)on|=1u<<k;if(l->step[k].flags&BB_STEP_ACCENT)acc|=1u<<k;}
        groove_on[s]=on;groove_acc[s]=acc;
    }
    groove_seen=groove_at;
}
static void desk_wavs(int on)
{
    if(!kit_loading && wav_page!=on){wav_page=on;kit_at=0;if(on)wav_add=vibe_media_add(0);kits_look();}
}
static void desk_key(int i)
{
    if(i==4)put(Q_STUDIO,shift?EDIT_CLEAR:EDIT_UNDO,0);   /* SHIFT + F5: the pattern emptied (Undo brings it back) */
    else desk_open(desk_page[i]);
}
static void desk_take(int i)
{
    if(desk==KITS)kits_choose(kit_at-1);
    else if(desk==GROOVES){put(Q_GROOVE,2,groove_at);groove_told=90;}
    else if(desk==BROWSE)put(Q_TAKE_ENGINE,candidate_drum,candidate);
    else if(desk==DUP||desk==BANK){
        focus_slot=pick=i;
        if(desk==DUP||shift)put(Q_STUDIO,EDIT_COPY,i);   /* SHIFT and a place: copy the playing pattern there */
        else put(Q_PATTERN,i,0);
    }
}
static int desk_event(const vibe_event *e)
{
    sync_host_stop();
    int id=e->id;
    /* Never start or erase a sample from behind a menu or Help.
     * A take started on Audio In still gets its release on any page. */
    if((desk || help) && e->type==VIBE_EV_BUTTON && id==VB_REC && e->down &&
       fx_in && !start && machine.page==BB_PAGE_FX)return 1;
    if(e->type==VIBE_EV_FADER && id<11){put(Q_LEVEL,id,(int)(127*e->value+.5f));return 1;}
    if(e->type==VIBE_EV_PEDAL && id==VIBE_PEDAL_EXPR){put(Q_STUDIO,EDIT_BLEND,(int)(100*e->value+.5f));return 1;}
    if(e->type==VIBE_EV_MIDI && desk==ROLL && hold_count){
        int type=e->midi[0]&240, note=e->midi[1];
        if(type==0xd0 && roll_pressure(-1,note&127))return 1;
        if(type==0xa0 && note>=36 && note<47 && roll_pressure(note-36,e->midi[2]&127))return 1;
    }
    if(e->type==VIBE_EV_MIDI && live_mask){
        int type=e->midi[0]&240, note=e->midi[1];
        if(type==0xd0 && live_keys){
            for(unsigned i=0;i<16;i++)if(live_keys>>i&1)key_depth[i]=note&127;
            live_publish();return 1;
        }
        if(type==0xa0 && note>=36 && note<52 && (live_keys>>(note-36)&1)){
            key_depth[note-36]=e->midi[2]&127;live_publish();return 1;
        }
    }
    if(e->type==VIBE_EV_PAD && !e->down && id<11 && roll_up(id))return 1;
    if(e->type==VIBE_EV_TOUCH && id==VIBE_TOUCH_UP && roll_up(ROLL_SCREEN))return 1;
    /* Keep the exact list and selection behind help. Releases still reach
       held notes, rolls, steps and REC. A page key can leave directly. */
    if(desk && help){
        if(e->type==VIBE_EV_BUTTON && e->down){
            if(id==VB_HOME || id==VB_RETURN || id==VB_MENU){help=0;return 1;}
            if(id>=VB_K1 && id<=VB_K6){desk_open(0);return 0;}
            if(id!=VB_PLAY && id!=VB_STOP && id!=VB_SHIFT)return 1;
        }
        if(e->type==VIBE_EV_ENCODER || (e->type==VIBE_EV_PAD && e->down))return 1;
    }
    if(help)return 0;
    if(e->type==VIBE_EV_BUTTON && e->down){
        if(id==VB_MENU || id==VB_X1+5){desk_open(desk?0:desk_last);return 1;}
        if(desk){
            if(id==VB_RETURN){desk_open(0);return 1;}
            if(id==VB_HOME){help=1;return 1;}
            if(id>=VB_K1&&id<=VB_K6){desk_open(0);return 0;}
            if(id<=VB_F6){desk_key(id);return 1;}
            if(id==VB_ENTER||id==VB_DATA_PUSH){desk_take(focus_slot);return 1;}
            if(id==VB_LEFT||id==VB_RIGHT){
                int d=id==VB_LEFT?-1:1;
                if(desk==GROOVES)groove_step(d,1);
                else if(desk==KITS)desk_wavs(d>0);
                else if(desk==BROWSE)browse(d,1);
                else if(desk==BANK&&d>0)put(Q_STUDIO,EDIT_TURN,0);   /* RIGHT on Patterns: the chosen drum one step later */
                else focus_slot=(focus_slot+d+16)%16;
                return 1;
            }
        }
    }
    if(e->type==VIBE_EV_TOUCH){
        int x=VIBE_TOUCH_X(e),y=VIBE_TOUCH_Y(e);
        if(id!=VIBE_TOUCH_DOWN)return 0;
        if(desk==KITS&&y<38&&x>=280){desk_wavs(!wav_page);return 1;}
        if(desk&&y<38){desk_open(0);return 1;}
        /* Only the small kit overview draws the kit name and +. Else this
           rectangle belongs to step 9, the live pads or the page below. */
        if(!desk && y>=162 && y<184 && x<150 && kit_grid_visible(&machine) &&
           panel.pads<=16 && pad_mode!=PADS_LIVE && !(groove_told && machine.groove)){
            desk_open(KITS);return 1;
        }
        if(!desk)return 0;
        if(y>=270 && x<480)desk_key(x/80);
        else if(desk==GROOVES){if(x>=236)desk_take(0);else if(y>=50&&y<50+26*KIT_ROWS){int row[KIT_ROWS];groove_rows(row);int k=row[(y-50)/26];if(k==groove_at)desk_take(0);else if(k)groove_at=k;}}
        else if(desk==KITS && x>=236){
            /* Only a list row can load or clear samples. Both tabs share the drum grid. */
            if(!wav_page && !kit_loading && y>=38 && y<80 && x>=240 && x<480 &&
               (x<284 || x>=436))put(Q_KIT,0,x<284?-1:1);
            int first=y<127?0:6, left=first?272:254, sound=first+(x-left)/36;
            if(y>=80&&y<176&&x>=left&&sound<(first?11:6))put(Q_SELECT,sound,0);
        }
        else if(desk==KITS){int r=kits_top()+(y-50)/26;if(y>=50&&y<50+26*KIT_ROWS&&r<=kit_count){if(r==kit_at)desk_take(0);else kit_at=r;}}
        else if(desk==BROWSE){if(y>=170)desk_take(0);else browse(x<240?-1:1,0);}
        else if(y>=54 && y<246 && x<480){
            int i=(y-54)/48*4+x/120;
            if(desk!=ROLL)desk_take(i);
            else if(i<11)roll_down(ROLL_SCREEN,i,100);
            else if(i>=12)roll_rate=1u<<(i-12);
        }
        return 1;
    }
    if(!desk)return 0;
    if(e->type==VIBE_EV_ENCODER && id==VE_A && (desk==BROWSE || (desk==KITS && wav_page))){
        int n=clicks(id,e->value);
        if(n)put(Q_SOUND_TURN,n%(int)BB_SOUNDS,0);
        return 1;
    }
    if(e->type==VIBE_EV_ENCODER && (id==VE_B||id==VE_DATA)){
        int d=clicks(id,e->value);
        if(desk==GROOVES)groove_step(d,shift);
        else if(desk==KITS){kit_at+=shift?d*10:d;kit_at=kit_at<0?0:kit_at>kit_count?kit_count:kit_at;}
        else if(desk==BROWSE)browse(d,shift);
        else focus_slot=(focus_slot+d)&15;
        return 1;
    }
    /* The lit pads are drums here, regardless of the preceding pad mode. */
    if(e->type==VIBE_EV_PAD && (desk==KITS||desk==GROOVES)){
        if(!e->down)return 0;
        if(id<BB_SOUNDS && !step_held[id]){
            int v=e->value>0 ? (int)(e->value*127.f+.5f) : 100;
            put(Q_SELECT,id,0);put(Q_HEAR,id,v<1?100:v>127?127:v);
        }
        return 1;
    }
    if(e->type==VIBE_EV_PAD && e->down){
        if(id>=16)return 1;
        if(desk==ROLL){
            if(id<11)roll_down(id,id,strength(e->value));
            else if(id>=12)roll_rate=1u<<(id-12);
        }else if(desk==BROWSE){
            if(id<11)put(Q_SELECT,id,0);
        }else desk_take(id);
        return 1;
    }
    return 0;
}
