/* SPDX-License-Identifier: GPL-3.0-only */
/* The SDK switches to two narrow columns after eleven rows. */
static void page_help(const bb_inst *m)
{
    const char *title = "THE BIG BEAT";
    const char *rows[] = {
        "PLAY", "Start or stop (SHIFT or pedal: a fill)",
        "F1 - F4", "A touch is a step, sound, pattern, mute",
        "SHIFT + F1 - F6", "Clear, all, undo, flam, scale, answer",
        "A / B", "Choose drum (SHIFT: kit) / preset",
        "PRESS A", "Hear the chosen drum",
        "PRESS B", "Menu: sound, patterns, kits, grooves",
        "B THEN F4", "Browse grooves. DATA, then press it",
        "DATA", "Queue next bar (after any fill)",
        "- / +", "The bar before or after (SHIFT: groove)",
        "K6 THEN F5", "Open SEQ, then LIVE for performance",
        "RETURN", "Close help. Again for the whole kit"
    };
    if (desk) {
        title=desk==KITS?(wav_page?"WAV":"KITS"):desk==BROWSE?"SOUND":desk==ROLL?"ROLLS":desk==GROOVES?"GROOVES":"PATTERNS";
        rows[2]="F1 / F2";rows[3]="Sound / patterns";
        rows[4]="F3 / F4";rows[5]="Kits / grooves";
        rows[6]="F5 / F6";rows[7]="Undo or redo / rolls";
        rows[8]="SHIFT + F5";rows[9]="Clear pattern. F5 brings it back";
        rows[10]="B / DATA";rows[11]="Browse";
        rows[12]="PRESS DATA";rows[13]="Load the selection";
        rows[14]="PADS 1-11";rows[15]="Play and select a drum";
        rows[16]="LEFT / RIGHT";rows[17]="Previous or next shelf";
        rows[18]="SHIFT + B";rows[19]="Browse by shelf";
        rows[20]="RETURN";rows[21]="Close help. Again to leave menu";
        if(desk==KITS){
            if(!wav_page){rows[0]="SHIFT + A";rows[1]="Change kit beneath samples";}
            rows[16]="LEFT / RIGHT";rows[17]="Kits / single WAV files";
            rows[18]=wav_page?"A":"FIRST ROW";
            rows[19]=wav_page?"Choose the drum to replace":"Remove samples and restore drums";
        }else if(desk==BROWSE){
            rows[12]="PRESS DATA";rows[13]="Take this sound";
            rows[14]="A / PADS";rows[15]="Choose the drum to change";
            rows[16]="LEFT / RIGHT";rows[17]="Previous or next kind";
            rows[18]="SHIFT + B";rows[19]="Browse by kind";
        }else if(desk==ROLL){
            rows[10]="PADS 1-11";rows[11]="Hold a drum to repeat it";
            rows[12]="PADS 13-16";rows[13]="Choose a rate for the next hold";
            rows[14]="TOUCH";rows[15]="Hold a drum figure to roll";
            rows[16]="RELEASE";rows[17]="End that roll";
            rows[18]="STOP";rows[19]="End all rolls and stop playback";
        }else if(desk==BANK||desk==DUP){
            rows[12]="PRESS DATA";rows[13]="Choose this pattern";
            rows[14]="SHIFT + PAD";rows[15]="Copy to an empty place";
            rows[16]="RIGHT";rows[17]="Shift this drum one step later";
            rows[18]="PAD";rows[19]="Choose a pattern";
        }
    } else if (start) {
        rows[18]="F5 / F6";rows[19]="Level / global controls";
        if(m->page==BB_PAGE_GLO){
            rows[15]="Change tempo";rows[18]="F5";rows[19]="Sync: clock in, gate clock, DIN, pulse";
            if(sync_layer){title="SYNC";rows[2]="KNOB 1";rows[3]="Pulses a quarter at CLK IN and clicks";
                rows[4]="KNOB 2";rows[5]="GATE: chosen drum, or a clock";
                rows[6]="KNOB 3";rows[7]="DIN: run on CV OUT, CV IN starts it";
                rows[8]="KNOB 4";rows[9]="Choose an audio clock or click";
                rows[10]="OUT 3";rows[11]="Clock on a separate output";
                rows[12]="OUT R";rows[13]="Mono drums left, clock right";
                rows[16]="PHONES";rows[17]="Clock only on the cue output";
                rows[18]="F5";rows[19]="Back to global";}
        }
    } else if (more_page()==1) {
        title="LAYERS";
        rows[10]="KNOB 1";rows[11]="Body: add low resonance";
        rows[12]="KNOB 2";rows[13]="Wire: add a metallic ring";
        rows[14]="BOTH AT 0";rows[15]="Hear the original drum";
        rows[16]="STAGE";rows[17]="Tap MIX twice for Layers and Space";
        rows[18]="K1 AGAIN";rows[19]="Return to Sound";
    } else if (more_page()==2) {
        title="SPACE";
        rows[2]="F1 - F5";rows[3]="Delay, spring, distortion, phaser, pump";
        rows[4]="F6";rows[5]="Open the input meter and sampler";
        rows[10]="KNOB 1";rows[11]="Early: short room reflections";
        rows[12]="KNOB 2";rows[13]="Mix: blend in the long room";
        rows[14]="KNOB 3";rows[15]="Tail: how long it rings";
        rows[16]="STAGE";rows[17]="Tap MIX twice for Layers and Space";
        rows[18]="F2 AGAIN";rows[19]="Return to Spring";
    } else if (m->page==BB_PAGE_FX) {
        title=fx_in?"INPUT":"EFFECTS";
        rows[2]="F1 - F5";rows[3]="Delay, spring, distortion, phaser, pump";
        rows[4]="F6";rows[5]="Open the input meter and sampler";
        if(fx_in){
            rows[10]="HOLD REC";rows[11]="Sample into the selected sound";
            rows[12]="SHIFT + REC";rows[13]="Delete take and restore drum";
            rows[14]="AUDITION";rows[15]="CUE plays the cut in headphones";
            rows[16]="STAGE";rows[17]="Sample edges set the play range";
            rows[18]="F6 AGAIN";rows[19]="Trigger, duck, follow beat or click";
        }else{
            rows[10]="TAP A STRIP";rows[11]="Choose that drum";
            rows[12]="KNOB 4";rows[13]=m->fx_layer==BB_FX?"Adjust GOOD":"Set mix across the kit";
            rows[14]="STOP AGAIN";rows[15]="Let the last echo out once";
            rows[16]="F2 AGAIN";rows[17]="Space: an early room and a long one";
            rows[18]="K6 THEN F5";rows[19]="Open the performance pads";
        }
    } else if(pad_mode==PADS_LIVE){
        title="LIVE";
        rows[2]="HOLD";rows[3]="Apply a pad while the groove plays";
        rows[4]="RELEASE";rows[5]="Return to the beat still running";
        rows[6]="PINK";rows[7]="Repeat a slice of the stereo mix";
        rows[8]="YELLOW";rows[9]="Gate or skip parts of the beat";
        rows[10]="WHITE";rows[11]="Mono, left, right or swap";
        rows[12]="BLUE";rows[13]="Dark, bright, crush or cut";
        rows[14]="STAGE";rows[15]="Drag down to ease off, or use pressure";
        rows[16]="K1 - K6";rows[17]="Leave Live for the chosen page";
        if(m->page==BB_PAGE_SEQ){
            rows[18]="A / B";rows[19]="Select / edit a hit in the top row";
        }
        else {rows[18]="STOP";rows[19]="Release holds and stop playback";}
        rows[20]="F6";rows[21]="Release panel holds and show steps";
    } else if(m->page==BB_PAGE_SEQ){
        title="SEQ";
        rows[6]="A / B";rows[7]="Choose step / change its value";
        rows[8]="TAP";rows[9]="Hit, accent, off. Stop to hear it";
        rows[10]="KNOBS 1-4";rows[11]="This hit: slide, roll, odds, nudge";
        rows[14]="SHIFT + 1-3";rows[15]="Swing, quantize, grid";
        rows[12]="PRESS DATA";rows[13]="Cycle the selected step";
        rows[18]="F5 / F6";rows[19]="Live performance / back to the kit";
    } else {
        rows[18]="F5 / F6";rows[19]="Live performance / back to the kit";
        if(m->page==BB_PAGE_HOME){title="SOUND";rows[10]="HOLD STEP";rows[11]="Change only this hit with knobs 1-4";
            rows[12]="K1 AGAIN";rows[13]="Layers: a body and a wire on this drum";}
        if(m->page==BB_PAGE_ENV){title="ENV";rows[10]="KIT";rows[11]="Envelope controls affect the whole kit";}
        if(m->page==BB_PAGE_LFO){title="LFO";rows[10]="BLACK / PINK";rows[11]="Shape / depth for the chosen sound";}
        if(m->page==BB_PAGE_ARP){title="EUCLID";rows[10]="FIGURE";rows[11]="Set hits, length and rotation";
            rows[12]="WRITTEN";rows[13]="Your original steps stay underneath";}
    }
    /* our own page: the title in his lettering, each control in white with what it does beside it in grey */
    int n=(int)(sizeof rows/sizeof rows[0]/2), w=name_width(title);
    if(w>0&&w<=460)name_draw(face_fb,title,12,8,INK); else face_text(title,12,14,FACE_BOLD,INK,0);
    face_text("RETURN  /  BACK",468,300,FACE_WORD,GREY,2);
    vg_rect(12,66,456,1,FAINT);
    for(int i=0;i<n;i++){
        int y=72+i*20;
        face_text(rows[2*i]?rows[2*i]:"",12,y,FACE_WORD,INK,0);
        face_text(rows[2*i+1]?rows[2*i+1]:"",136,y,FACE_WORD,GREY,0);
    }
}
