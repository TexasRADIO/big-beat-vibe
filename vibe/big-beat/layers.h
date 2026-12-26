/* SPDX-License-Identifier: GPL-3.0-only
 * Two independent struck voices per sound, after sample selection.  A new strike excites the ringing resonator. */
typedef struct { float x, y, c, s, loss; } mode;
static mode body[BB_SOUNDS],wire[BB_SOUNDS];
/* A wire is not a tone. The partial keeps its place, and its envelope also
 * opens a band of noise above 2.5 kHz. The noise runs on a 16 kHz clock of
 * its own, so the band is the same at every sample rate. It is seeded at a
 * strike from silence: the same strike is the same samples, whatever was
 * played before it. */
typedef struct { uint32_t seed; float phase, now, low; } wire_noise;
static wire_noise rattle[BB_SOUNDS];
static float rattle_step, rattle_low;
/* Byte order for MIX1. Leave worker scheduling out of musical state. */
static uint8_t scene_mix_bytes[2][MIX_VALUES];
static void mix_read(uint8_t *v)
{
    memcpy(v,layer_body,BB_SOUNDS);
    memcpy(v+BB_SOUNDS,layer_wire,BB_SOUNDS);
    v[2*BB_SOUNDS]=space_mix_level;
    v[2*BB_SOUNDS+1]=space_decay;
    v[2*BB_SOUNDS+2]=early_level;
}
static void mix_apply(const uint8_t *v)
{
    memcpy(layer_body,v,BB_SOUNDS);
    memcpy(layer_wire,v+BB_SOUNDS,BB_SOUNDS);
    space_mix_level=v[2*BB_SOUNDS];
    space_decay=v[2*BB_SOUNDS+1];
    early_level=v[2*BB_SOUNDS+2];
}
static void mix_blend(bb_inst *m,unsigned at)
{
    bb_inst_blend(m,at);
    unsigned t=m->scene_at;
    uint8_t v[MIX_VALUES];
    for(unsigned i=0;i<MIX_VALUES;i++)
        v[i]=(uint8_t)(((100-t)*scene_mix_bytes[0][i]+t*scene_mix_bytes[1][i]+50)/100);
    mix_apply(v);
}
/* Layers follow the sound. Invalidate the tail as well as both host controls. */
/* One generation per drum. A touch made against the previous sound
 * must not revive its layers, even if both changes reach one block. */
static uint32_t layer_generation[BB_SOUNDS];
static void layer_reset(unsigned s)
{
    if(s>=BB_SOUNDS)return;
    layer_body[s]=layer_wire[s]=0;
    for(unsigned i=0;i<2;i++)scene_mix_bytes[i][s]=scene_mix_bytes[i][s+BB_SOUNDS]=0;
    body[s]=(mode){0};
    wire[s]=(mode){0};
    rattle[s]=(wire_noise){0};
    __atomic_add_fetch(&layer_generation[s],1,__ATOMIC_RELEASE);
}
static void excite(mode *v,float hz,float seconds,float energy)
{
    float a=6.2831853f*hz/rate;
    /* Three double-angle steps keep the small-angle approximation accurate. */
    a*=0.125f;
    float c=1-a*a*0.5f, s=a*(1-a*a/6);
    for(int i=0;i<3;i++){float both=2*s*c;c=c*c-s*s;s=both;}
    float norm=0.5f*(3-c*c-s*s);
    v->c=c*norm;v->s=s*norm;v->loss=1-6.90776f/(seconds*rate);
    v->y+=energy;
    /* Constrain both quadratures on retrigger, outside the sample loop. */
    float power=v->x*v->x+v->y*v->y;
    if(power>1.f){
        float scale=1.f/__builtin_sqrtf(power);
        v->x*=scale; v->y*=scale;
    }
}
static float ring_tick(mode *v)
{
    float x=v->x;
    v->x=(x*v->c+v->y*v->s)*v->loss;
    v->y=(v->y*v->c-x*v->s)*v->loss;
    return x;
}
static void extra_hit(const bb_inst *m,const bb_hit *h)
{
    int s=h->lane<BB_PADS?bb_pad_sound(h->lane):-1;
    if(s<0 || (!layer_body[s]&&!layer_wire[s]))return;
    unsigned vel=bb_inst_hit_velocity(m,h);
    if(!vel)vel=h->accent?127:100;
    float gain=vel*m->pad[h->lane].volume;
    /* Match the synth kit volume at note-on. Leave ringing tails alone. */
    if(m->volume!=100)gain*=(float)m->volume*(1.0f/100.0f);
    gain/=(127.f*100.f);
    float pitch=bb_inst_hit_pitch(m,h)/127.f,decay=bb_inst_hit_param(m,h,BB_PARAM_DECAY)/127.f;
    if(layer_body[s])excite(&body[s],33+115*pitch*pitch,.09f+.60f*decay,gain*.38f);
    if(layer_wire[s]){
        if(!wire[s].x&&!wire[s].y){
            rattle[s]=(wire_noise){.seed=0x9E3779B9u^((uint32_t)s*2654435761u)};
            rattle_step=16000.f/(float)rate;if(rattle_step>1.f)rattle_step=1.f;
            rattle_low=1.f-fm_expf(-15708.f/(float)rate);
        }
        excite(&wire[s],927+2700*pitch,.018f+.096f*decay,gain*.21f);
    }
}
static float wire_tick(unsigned s)
{
    mode *v=&wire[s];
    wire_noise *r=&rattle[s];
    float tone=ring_tick(v);
    r->phase+=rattle_step;
    if(r->phase>=1.f){
        r->phase-=1.f;
        r->seed=r->seed*1664525u+1013904223u;
        r->now=(float)(int32_t)r->seed*(1.f/2147483648.f);
    }
    r->low+=rattle_low*(r->now-r->low);
    /* .6 of the tone and the noise together carry the power the tone had. */
    return .6f*tone+1.2f*(r->now-r->low)*__builtin_sqrtf(v->x*v->x+v->y*v->y);
}
static void extra_render(const bb_inst *m,unsigned frames)
{
    for(unsigned s=0;s<BB_SOUNDS;s++){
        mode *a=&body[s], *b=&wire[s];
        /* Test the quiet threshold on the audio grid, so subdividing a
         * callback cannot retire a tail earlier or alter its next strike. */
        if(!layer_body[s] || (!(frames_run&63u) && a->x*a->x+a->y*a->y<1e-12f))a->x=a->y=0;
        if(!layer_wire[s] || (!(frames_run&63u) && b->x*b->x+b->y*b->y<1e-12f))b->x=b->y=0;
        if(!a->x&&!a->y&&!b->x&&!b->y)continue;
        unsigned p=bb_sound_pad(s);
        for(unsigned i=0;i<frames;i++){
            float x=(layer_body[s]*ring_tick(a)+layer_wire[s]*wire_tick(s))/127.f;
            bus_dry[i]+=x;
            bus_delay[i]+=x*m->fx[p][BB_FX_DELAY]/127.f;
            bus_spring[i]+=x*m->fx[p][BB_FX_SPRING]/127.f;
            bus_phase[i]+=x*m->fx[p][BB_FX_PHASE]/127.f;
            if(bb_stems_on&&bb_stems_pos+i<BB_STEMS_FRAMES)bb_stems[p][bb_stems_pos+i]+=x;
        }
    }
}
