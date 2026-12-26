/* SPDX-License-Identifier: GPL-3.0-only */
/* What The Big Beat sends to other drum gear. Sequencer and roll hits use the instrument’s existing key numbers
 * on MIDI channel 10, on the frame it sounds; the GATE jack fires with the chosen sound and the CV jack carries
 * how hard it was hit (0 to 5 V). With no clock to follow, the machine is the clock: MIDI clock, START and STOP. */
/* One pending release per key. Retrigger closes the prior hit first.
 * A rejected release remains due on the next audio slice. */
static uint32_t jk_off[BB_KEYS];
static uint32_t jk_gate; static uint8_t jk_ran; static float jk_tempo;
/* Drop the old pulse before changing the owner of a physical output.
 * A new destination must wait for an actual sequencer edge. */
static void jack_routes(void)
{
    static uint8_t gate, pulse;
    uint8_t next_gate = sync_set[SY_GATE], next_pulse = sync_set[SY_PULSE];
    if (gate != next_gate) {
        jk_gate = sy_gate = sy_gate_up = 0;
        vibe_gate_out(0);
    }
    if (gate != next_gate || pulse != next_pulse) sy_high = sy_beep = 0;
    gate = next_gate;
    pulse = next_pulse;
}
static void jack_note(unsigned note,unsigned velocity,int frame)
{
    unsigned key=note-BB_LOW_NOTE;
    if(key>=BB_KEYS)return;
    if(jk_off[key]){
        if(vibe_midi_send_at(0x89,note,0,frame)<0)return;
        jk_off[key]=0;
    }
    if(vibe_midi_send_at(0x99,note,velocity?velocity:100u,frame)==0)
        jk_off[key]=rate/25u+1u; /* one-based countdown includes frame zero */
}
static void jack_trigger(unsigned v)
{
    if(!sync_set[SY_DIN])vibe_cv_out((float)v*(5.0f/127.0f));
    if(sync_set[SY_GATE])return;                 /* GATE is the clock's (sync.h) */
    vibe_gate_out(1);
    jk_gate=rate/100u+1u;
}
static void jacks_hits(const bb_inst *m, const bb_hit *hits, unsigned count, int frame)
{
    for(unsigned i=0;i<m->out_notes && i<sizeof m->out_note;i++)
        jack_note(m->out_note[i],m->out_velocity[i],frame);
    for(unsigned i=0;i<count;i++)if(hits[i].lane==m->selected){
        unsigned v=bb_inst_hit_velocity(m,&hits[i]);
        jack_trigger(v?v:hits[i].accent?127u:100u);
    }
}
static void jacks_run(const bb_inst *m, unsigned n, int leads, float tempo, int frame)
{
    for(unsigned k=0;k<BB_KEYS;k++)if(jk_off[k]){
        if(jk_off[k]<=n){
            int at=frame+(int)jk_off[k]-1;
            jk_off[k]=vibe_midi_send_at(0x89,bb_key_note(k),0,at)<0?1u:0u;
        }else jk_off[k]-=n;
    }
    if (jk_gate) { if (jk_gate <= n) { jk_gate = 0; if (!sync_set[SY_GATE]) vibe_gate_out(0); } else jk_gate -= n; }
    if (leads) {
        if (tempo != jk_tempo) { jk_tempo = tempo; vibe_tempo_set(tempo); }
        if (!!m->running != jk_ran) { jk_ran = !!m->running; vibe_transport_out(jk_ran); }
    } else jk_ran = !!m->running;
}
