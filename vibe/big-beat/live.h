/* SPDX-License-Identifier: GPL-3.0-only */
/* Temporary mix processing. The dry transport runs throughout, even during a slice. */
static const char *const live_label[16] = {
    "1/8","1/16","1/32","1/64","GATE","SKIP","PUSH","GAPS",
    "MONO","LEFT","RIGHT","FLIP","DARK","BRIGHT","CRUSH","CUT"
};
static unsigned live_screen, live_keys, live_touch[10];
static _Atomic unsigned live_mask;
static void live_publish(void)
{
    unsigned m = live_keys | live_screen;
    for (int j = 0; j < 10; j++) m |= live_touch[j];
    VIBE_RELEASE(); live_mask = m;
}
static void live_clear(void)
{
    live_keys = live_screen = 0;
    for (int j = 0; j < 10; j++) live_touch[j] = 0;
    live_publish();
}
enum { HISTORY = 65536 };
static float history[HISTORY][2], wet, low[2], gate_gain = 1;
static unsigned cursor_fx, history_count, slice_len, slice_start, prev_fx;
static double slice_phase;
static void live_audio(float *l, float *r, unsigned n, unsigned tick)
{
    unsigned mask = machine.running ? live_mask : 0;
    VIBE_ACQUIRE();
    if (!machine.running) { history_count = 0; slice_len = 0; }
    if (!machine.running && !wet) return;
    unsigned fx = mask ? mask : prev_fx;
    double advance = 0;
    if (fx & 15) {
        const vibe_transport_info *t = vibe_transport();
        double bpm = t && t->has && t->playing && t->bpm >= 20 && t->bpm <= 999
                     ? t->bpm : machine.tempo ? machine.tempo : 120;
        unsigned div = fx & 8 ? 16 : fx & 4 ? 8 : fx & 2 ? 4 : 2;
        double frames = (double)rate * 60.0 / (bpm * div);
        if ((fx & 15) != (prev_fx & 15) || !slice_len) {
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
    float gate = ((fx & 16 && tick % BB_STEP_TICKS >= BB_STEP_TICKS/2) ||
                  (fx & 32 && beat % 2) || (fx & 64 && !(beat % 4)) ||
                  (fx & 128 && beat % 4 == 3) || (fx & 32768)) ? 0 : 1;
    for (unsigned i = 0; i < n; i++) {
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
            slice_phase += advance;
            if (slice_phase >= slice_len) slice_phase -= slice_len;
        } else if (machine.running) {
            float *to = history[cursor_fx++ & (HISTORY - 1)];
            to[0] = a; to[1] = b;
            if (history_count < HISTORY) history_count++;
        }
        low[0] += .12f * (a-low[0]); low[1] += .12f * (b-low[1]);
        if (!fx) continue;
        if (fx & 256) a = b = .5f*(a+b);
        if (fx & 512) b = 0;
        if (fx & 1024) a = 0;
        if (fx & 2048) { float t = a; a = b; b = t; }
        if (fx & 4096) { a = low[0]; b = low[1]; }
        if (fx & 8192) { a -= low[0]; b -= low[1]; }
        if (fx & 16384) {
            if (a > -2 && a < 2) a = (int)(a*48)/48.f;
            if (b > -2 && b < 2) b = (int)(b*48)/48.f;
        }
        gate_gain += .06f * (gate-gate_gain);
        wet += mask ? 1.f/128 : -1.f/128;
        wet = wet < 0 ? 0 : wet > 1 ? 1 : wet;
        l[i] += wet*(a*gate_gain-l[i]); r[i] += wet*(b*gate_gain-r[i]);
    }
    prev_fx = wet ? fx : 0;
}
