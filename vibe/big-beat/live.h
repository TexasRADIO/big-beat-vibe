/* SPDX-License-Identifier: GPL-3.0-only */
/* Temporary mix processing. The dry transport runs throughout, even during a slice. */
static const char *const live_label[16] = {
    "1/8","1/16","1/32","1/64","GATE","SKIP","PUSH","GAPS",
    "MONO","LEFT","RIGHT","FLIP","DARK","BRIGHT","CRUSH","CUT"
};
static unsigned live_screen, live_keys, live_touch[10];
static uint8_t key_depth[16], touch_depth[10];
static _Atomic unsigned live_mask, live_depth[16];
static void live_publish(void)
{
    unsigned m = live_keys | live_screen;
    for (int j = 0; j < 10; j++) m |= live_touch[j];
    /* A pad, screen and several fingers can own the same effect. Releasing
     * the strongest exposes the remaining pressure without a new strike. */
    for (unsigned bits=m; bits; bits&=bits-1) {
        unsigned i=__builtin_ctz(bits), bit=1u<<i;
        unsigned v=live_screen&bit ? 127u : live_keys&bit ? key_depth[i] : 0u;
        for(int j=0;j<10;j++)
            if((live_touch[j]&bit) && touch_depth[j]>v)v=touch_depth[j];
        live_depth[i]=v;
    }
    VIBE_RELEASE(); live_mask = m;
}
static void panel_live_clear(void)
{
    live_keys = live_screen = 0;
    live_publish();
}
static void live_clear(void)
{
    for (int j = 0; j < 10; j++) live_touch[j] = 0;
    panel_live_clear();
}
enum { HISTORY = 65536 };
static float history[HISTORY][2], wet[16], low[2], gate_gain[4];
static unsigned cursor_fx, history_count, slice_len, slice_start, prev_fx, slice_div;
static double slice_phase;
static void live_audio(float *l, float *r, unsigned n, unsigned tick, int running)
{
    float target[16];
    unsigned mask = running && !cancel_holds ? live_mask : 0;
    VIBE_ACQUIRE();
    if (!running) { history_count = 0; slice_len = 0; }
    unsigned fx = mask | prev_fx, ramps=0;
    if (!running && !fx) return;
    for(unsigned bits=fx; bits; bits&=bits-1) {
        unsigned k=__builtin_ctz(bits);
        target[k]=(mask>>k&1) ? live_depth[k]/127.f : 0.f;
        /* Keep the physical owner for later pressure, but a silent
         * repeat must release the slice exactly as a lifted pad does. */
        if(k<4 && target[k]==0)mask &= ~(1u<<k);
        if(target[k]!=wet[k]) ramps|=1u<<k;
    }
    fx = mask | prev_fx; /* include the outgoing ramp */
    unsigned repeat = fx&8 ? 3 : fx&4 ? 2 : fx&2 ? 1 : 0;
    double advance = 0;
    if (fx & 15) {
        const vibe_transport_info *t = vibe_transport();
        double bpm = t && t->has && t->playing && t->bpm >= 20 && t->bpm <= 999
                     ? t->bpm : machine.tempo ? machine.tempo : 120;
        unsigned div = fx & 8 ? 16 : fx & 4 ? 8 : fx & 2 ? 4 : 2;
        double frames = (double)rate * 60.0 / (bpm * div);
        if (div != slice_div || !slice_len) {
            slice_div = div;
            unsigned want = frames >= HISTORY ? HISTORY : (unsigned)(frames + 0.5);
            /* With no history yet, collect a little dry audio before freezing. */
            slice_len = history_count < 128 ? 0 : history_count < want ? history_count : want;
            slice_start = cursor_fx - slice_len;
            slice_phase = 0;
        }
        /* Keep the captured material and fractional phase across tempo changes. */
        advance = slice_len / frames;
    } else slice_len = 0;
    unsigned beat = tick / BB_STEP_TICKS;
    unsigned closed = (tick % BB_STEP_TICKS >= BB_STEP_TICKS/2 ? 16u : 0u) |
                      (beat % 2 ? 32u : 0u) | (!(beat % 4) ? 64u : 0u) |
                      (beat % 4 == 3 ? 128u : 0u);
    for (unsigned i = 0; i < n; i++) {
        for(unsigned bits=ramps; bits; bits&=bits-1){
            unsigned k=__builtin_ctz(bits);
            float d=target[k]-wet[k];
            if(d>1.f/128) wet[k]+=1.f/128;
            else if(d< -1.f/128) wet[k]-=1.f/128;
            else {wet[k]=target[k];ramps&=~(1u<<k);}
        }
        float a = l[i], b = r[i];
        if (fx & 15 && slice_len) {
            unsigned index = (unsigned)slice_phase;
            float frac = (float)(slice_phase - index);
            float *old = history[(slice_start + index) & (HISTORY - 1)];
            float *next = history[(slice_start + (index+1 < slice_len ? index+1 : 0)) & (HISTORY - 1)];
            a = old[0] + frac*(next[0]-old[0]); b = old[1] + frac*(next[1]-old[1]);
            /* Briefly blend the splice towards the first frame, without shortening the loop. */
            if (slice_len-index <= 32) {
                float k = (float)(32.0 - (slice_len - slice_phase)) / 32.f;
                float *first = history[slice_start & (HISTORY-1)];
                a += k*(first[0]-a); b += k*(first[1]-b);
            }
            a=l[i]+wet[repeat]*(a-l[i]);
            b=r[i]+wet[repeat]*(b-r[i]);
            slice_phase += advance;
            if (slice_phase >= slice_len) slice_phase -= slice_len;
        } else if (running) {
            float *to = history[cursor_fx++ & (HISTORY - 1)];
            to[0] = a; to[1] = b;
            if (history_count < HISTORY) history_count++;
        }
        low[0] += .12f * (a-low[0]); low[1] += .12f * (b-low[1]);
        if (!fx) continue;
        if (fx & 256) {
            float mid=.5f*(a+b);
            a+=wet[8]*(mid-a); b+=wet[8]*(mid-b);
        }
        if (fx & 512) b*=1.f-wet[9];
        if (fx & 1024) a*=1.f-wet[10];
        if (fx & 2048) { float d=wet[11]*(b-a); a+=d; b-=d; }
        if (fx & 4096) { a+=wet[12]*(low[0]-a); b+=wet[12]*(low[1]-b); }
        if (fx & 8192) { a-=wet[13]*low[0]; b-=wet[13]*low[1]; }
        if (fx & 16384) {
            if (a > -2 && a < 2) a+=wet[14]*((int)(a*48)/48.f-a);
            if (b > -2 && b < 2) b+=wet[14]*((int)(b*48)/48.f-b);
        }
        float gain=1.f-wet[15];
        for(unsigned bits=fx&240; bits; bits&=bits-1){
            unsigned k=__builtin_ctz(bits);
            float *g=&gate_gain[k-4];
            *g+=.06f*((float)((closed>>k)&1u)-*g);
            gain*=1.f-wet[k]*(*g);
        }
        l[i]=a*gain; r[i]=b*gain;
    }
    prev_fx = mask | ramps;
    for(unsigned bits=(fx&240)&~prev_fx;bits;bits&=bits-1)
        gate_gain[__builtin_ctz(bits)-4]=0.f;
}
