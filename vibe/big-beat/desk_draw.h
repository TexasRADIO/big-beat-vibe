/* SPDX-License-Identifier: GPL-3.0-only */
static const char *const tips[]={"","NO STEP EDIT","USE AN EMPTY SLOT","KEEP A AND B FIRST","ADD A HIT FIRST","LOCK MEMORY FULL","PICK A USED SLOT / MAX 8","COPY PENDING / RETRY AFTER BAR"};
static void desk_draw(uint16_t *fb)
{
    char buf[24],hint[48];
    const char *keys[]={"SOUND","PATTERNS","KITS","GROOVES",shift?"CLEAR":redo?"REDO":"UNDO","ROLLS"};
    int copying=desk==DUP||(desk==BANK&&shift);
    unsigned used=bb_inst_pattern_used(&machine);
    face_fb=fb;
    vg_tri(10,17,18,11,18,23,GREY);vg_text("BACK",24,9,VG_MED,GREY,VG_LEFT);
    if(desk==KITS){   /* two lists on one page: the one open in pink with a line under it, the other grey. A touch on the words, or LEFT / RIGHT, changes it. */
        int ww=vg_text("WAV",466,9,VG_MED,wav_page?PINK:GREY,VG_RIGHT),kw=vg_text("KITS",466-ww-18,9,VG_MED,wav_page?GREY:PINK,VG_RIGHT);
        if(wav_page)vg_rect(466-ww,27,ww,2,PINK);else vg_rect(466-ww-18-kw,27,kw,2,PINK);
    }else
    vg_text(desk==GROOVES?"GROOVES":desk==BROWSE?"SOUND":copying?"COPY":desk==BANK?"PATTERNS":"ROLLS",466,9,VG_MED,desk==BROWSE||desk==ROLL?PINK:SKY,VG_RIGHT);   /* pink sound, blue sequencing */
    if(desk==BROWSE){
        /* the drum on offer: its figure, its name in his lettering, and one plain line to take it */
        const bb_engine *en=bb_engine_at(candidate);
        const char *s=en->name;
        int w=name_width(s),held=smp_len[sound_now()]!=0;
        face_figure(en->kind,240.0f,84.0f,0.44f,0xFFFFu,PINK);
        if(w>0 && w<400)name_draw(fb,s,(480-w)/2,132,INK);
        else vg_text(short_name(s,buf,20),240,140,VG_BIG,INK,VG_CENTER);
        vg_tri(14,84,26,74,26,94,GREY);vg_tri(466,84,454,74,454,94,GREY);
        {int tw=vg_text(held?"Sample active":machine.running?"Take":"Take and play",240,196,VG_BIG,held?GREY:INK,VG_CENTER);if(!held)vg_rect(240-tw/2,220,tw,2,PINK);}
    }
    if(desk==KITS){
        /* left: the kits on the card. right: the eleven drums as they are now, pink where a sample plays */
        int top=kits_top(),n=0;
        for(unsigned s2=0;s2<BB_SOUNDS;s2++)n+=smp_len[s2]!=0;
        if(!wav_page){
            vg_text("FACTORY  /  SHIFT + A",360,38,VG_SMALL,GREY,VG_CENTER);
            vg_text(short_name(bb_inst_kit_name(&machine),buf,16),360,55,VG_MED,INK,VG_CENTER);
            vg_tri(254,62,264,54,264,70,kit_loading?FAINT:PINK);
            vg_tri(466,62,456,54,456,70,kit_loading?FAINT:PINK);
        }
        for(int r=0;r<KIT_ROWS&&top+r<=kit_count;r++){
            int i=top+r,y=50+26*r,on=i==kit_at;
            if(wav_page){
                const char *path=i?wav_paths+wav_at[i-1]:0;
                const char *label=i?k_rchr(path,'/')+1:(wav_add>0?"Add folder":"Rescan");
                char plain[40];unsigned n=0;                         /* the name without ".wav": every row is one */
                for(;label[n]&&n<sizeof plain-1;n++)plain[n]=label[n];
                plain[n]=0;
                if(i&&n>4&&plain[n-4]=='.')plain[n-4]=0;
                if(on)vg_rect(10,y+3,3,18,PINK);
                vg_text(short_name(plain,buf,18),24,y+4,VG_MED,on?INK:GREY,VG_LEFT);
                continue;
            }
            const char *name=i?kit_name[i-1]:n?"Clear samples":"Synthesised drums";
            int now=i?kits_name()&&k_eq(kit_loaded,name):!kits_name();
            if(on)vg_rect(10,y+3,3,18,PINK);
            if(now&&!on)vg_rect(11,y+10,2,4,PINK);
            face_text(name,24,y+5,i?FACE_WORD|FACE_ASIS:FACE_WORD,on?INK:now?PINK:GREY,0);
        }
        for(unsigned s2=0;s2<BB_SOUNDS;s2++){
            int cx=s2<6?272+36*(int)s2:290+36*(int)(s2-6),cy=s2<6?104:150,smp=smp_len[s2]!=0;
            face_figure(bb_engine_at(machine.pad[bb_sound_pad(s2)].engine)->kind,(float)cx,(float)cy,0.16f,0xFFFFu,smp?PINK:0x4A4A4A);
            if(s2==(unsigned)sound_now())vg_rect(cx-10,cy+18,20,2,INK);
        }
        {
         k_cpy(buf,vg_itoa(n,buf+12));k_cat(buf," / 11");vg_text(buf,466,186,VG_MED,n?PINK:FAINT,VG_RIGHT);
         vg_text(n?"Samples":"All synthesised",254,186,VG_MED,n?INK:GREY,VG_LEFT);}
        if(wav_page){
            vg_text(KIT_TRACK[sound_now()],254,56,VG_MED,PINK,VG_LEFT);
            if(kit_at>0&&kit_at<=kit_count){
                char path[56];vg_text(short_name(wav_paths+wav_at[kit_at-1],path,54),240,229,VG_SMALL,GREY,VG_CENTER);
            }
        }
        if(kit_count){k_cpy(buf,vg_itoa(kit_at,buf+12));k_cat(buf," / ");k_cat(buf,vg_itoa(kit_count,buf+12));vg_text(buf,wav_page?466:225,wav_page?56:9,VG_MED,FAINT,VG_RIGHT);}
    }
    if(desk==GROOVES){
        /* left: the grooves, a shelf named where it begins. right: the chosen groove's first bar, drawn large before it is loaded */
        int row[KIT_ROWS];groove_rows(row);groove_look();
        for(int r=0;r<KIT_ROWS;r++){
            int k=row[r],y=50+26*r;if(!k)continue;
            int head=r==0||bb_factory_shelf((unsigned)k)!=bb_factory_shelf((unsigned)row[r-1]);
            if(k==groove_at)vg_rect(10,y+3,3,18,PINK);
            if(head)vg_text(bb_factory_shelf_name(bb_factory_shelf((unsigned)k)),24,y+4,VG_SMALL,SKY,VG_LEFT);
            vg_text(bb_factory_name((unsigned)k),104,y+4,VG_MED,k==groove_at?INK:(int)machine.groove==k?SKY:GREY,VG_LEFT);
        }
        {int n=groove_steps,pitch=n==24?9:13,group=n==24?6:4,w=n==24?7:10,x0=466-(n*pitch+(n/group-1)*4)+(pitch-w),loaded=(int)machine.groove==groove_at;
         unsigned at=loaded&&machine.running?(bb_inst_pos(&machine)/machine.pattern.lane[0].rate)%(unsigned)n:0xFFFFu;
         for(unsigned s2=0;s2<BB_SOUNDS;s2++)for(int k=0;k<n;k++){
            int dx=x0+k*pitch+(k/group)*4,dy=56+(int)s2*13,on=groove_on[s2]>>k&1u;
            if(on)vg_rect(dx,dy,w,9,(unsigned)k==at?INK:groove_acc[s2]>>k&1u?INK:loaded?SKY:BLUE);
            else vg_rect(dx+w/2-1,dy+4,2,1,(unsigned)k==at?GREY:0x2E2E2E);
         }
         vg_text(loaded?"Loaded":"Press Data to load",466,206,VG_MED,loaded?SKY:GREY,VG_RIGHT);
         vg_text(n==24?"Triplets":"Sixteenths",x0,206,VG_MED,FAINT,VG_LEFT);}
    }
    unsigned cued=bb_inst_pattern_cued(&machine);
    unsigned step=machine.running?(bb_inst_pos(&machine)/BB_STEP_TICKS)%(machine.bars*16u):0xFFFFu;
    if(desk==BANK||desk==DUP){static unsigned turn;put(Q_THUMB,(int)(turn++&15u),0);}   /* each place's rhythm, a place a draw */
    for(int i=0;i<16;i++){
        int x=i%4*120,y=54+i/4*48,sel=machine.pat_now==i;
        int active=desk==ROLL?(i<11?(rolls>>i&1):i>=12&&roll_rate==(1u<<(i-12))):
                   desk==BROWSE||desk==KITS||desk==GROOVES?i==sound_now():sel;
        int drums=desk==BROWSE||desk==KITS||desk==GROOVES;
        int color=desk==ROLL?(i<11?PINK:YELLOW):drums?PINK:BLUE;
        unsigned strength=desk==ROLL && i<11 && active ? roll_value[i]&127u : 0;
        float lit=strength ? .4f+.6f*strength/127.f : 1.f;
        vibe_led_pad(i,color,drums&&i>=BB_SOUNDS?0:active?lit:desk==BANK||desk==DUP?(used>>i&1)?.4f:.08f:i==11?0:.25f);
        if(desk==BROWSE||desk==KITS||desk==GROOVES)continue;
        if(desk==ROLL){
            /* the eleven drums as their figures, where the pads are; the four rates as his words beneath */
            if(i<11){
                unsigned lane=bb_sound_pad((unsigned)i);
                face_figure(bb_engine_at(machine.pad[lane].engine)->kind,(float)(x+60),(float)(y+21),0.25f,0xFFFFu,active?INK:vg_mix(PAPER,PINK,0.6f));
                if(active)vg_rect(x+38,y+44,1+43*strength/127,2,INK);
            }else if(i>=12){
                static const char *const rate[4]={"1/16","1/32","1/64","1/128"};
                int w=vg_text(rate[i-12],x+60,y+12,VG_BIG,active?INK:GREY,VG_CENTER);
                if(active)vg_rect(x+60-w/2,y+44,w,2,PINK);
            }
            continue;
        }
        /* a place: its number in his figures and its first bar as it lies, eleven drums down, sixteen steps across */
        int has=used>>i&1, bar=sel?(int)machine.bar:0;
        if(!has&&!sel){face_number((unsigned)i+1u,x+60,y+8,cued==(unsigned)i+1u?SKY:0x2E2E2E);if(i==focus_slot)vg_rect(x+38,y+44,44,2,PINK);continue;}   /* an empty place: only its number, large and quiet */
        face_small((unsigned)i+1u,x+24,y+27,sel?INK:GREY);
        for(unsigned s=0;s<BB_SOUNDS;s++){
            unsigned mask=pat_thumb[i][s];
            if(sel){mask=0;const bb_lane *l=&machine.pattern.lane[bb_sound_pad(s)];for(unsigned k=0;k<16;k++)if(l->step[(unsigned)bar*16u+k].flags&BB_STEP_ON)mask|=1u<<k;}
            for(unsigned k=0;k<16;k++){
                int dx=x+30+(int)k*5+(int)(k/4u)*2, dy=y+4+(int)s*3;
                if(mask>>k&1u)vg_rect(dx,dy,4,2,sel?INK:cued==(unsigned)i+1u?SKY:BLUE);
            }
        }
        if(sel&&step!=0xFFFFu&&step/16u==(unsigned)bar){unsigned k=step&15u;vg_rect(x+30+(int)k*5+(int)(k/4u)*2,y+38,4,2,SKY);}   /* where the bar is */
        if(sel)vg_rect(x+30,y+44,86,2,INK);                 /* playing: white, with the line the chosen drum has */
        else if(cued==(unsigned)i+1u)vg_rect(x+30,y+44,86,2,SKY);   /* waiting for the bar: blue, turning white when it takes */
        if(i==focus_slot)vg_rect(x+4,y+6,2,32,PINK);
    }
    for(int i=16;i<panel.pads&&i<VIBE_PADS_MAX;i++)vibe_led_pad(i,0,0);
    vg_text(notice?tips[notice]:desk==GROOVES?"Data   /   Choose      Press Data   /   Load      Shift + B   /   By shelf":desk==KITS?kits_hint(hint):
        desk==BROWSE&&smp_len[sound_now()]?"Shift + Rec on FX / In clears the sample":desk==BROWSE?"Arrows   /   Kind      B   /   Preset      Data   /   Take":
        desk==ROLL?"Hold to roll   /   Pressure builds   /   Rate for next":copying?"Tap an empty place to copy this pattern there":"Data   /   Choose      Press   /   Play      Shift + press   /   Copy",
        240,252,VG_SMALL,notice?INK:GREY,VG_CENTER);
    for(int i=0;i<6;i++){
        vibe_label(VB_F1+i,i==1?"PATTS":keys[i]);   /* a key's own caption holds seven letters (UI guide) */
        int on=i!=4&&desk==(int)desk_page[i];
        {int w=vg_text(keys[i],40+80*i,296,VG_BOLD,on?INK:GREY,VG_CENTER);if(on)vg_rect(40+80*i-w/2,287,w,2,i==1||i==3?SKY:PINK);}
    }
}
