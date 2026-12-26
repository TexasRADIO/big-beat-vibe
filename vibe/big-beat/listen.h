/* SPDX-License-Identifier: GPL-3.0-only */
/* The Big Beat listens. What comes in at the input is heard hit by hit: each is sorted by where its weight lies
 * (low: the bass drum, high: the hat, else the snare) and, with TRIGGER on, played on that drum as a pad would
 * play it; so with REC and PLAY it is written into the pattern by the machine's own recording, on the step it
 * fell on. Beatbox, a table top or a microphone on a real kit all do. With DUCK up, each hit also presses the
 * PUMP as a bass drum does. All of it in the audio flow; the panel only reads what was last heard. */
static float ls_low, ls_top, ls_fast, ls_slow, ls_e[3], ls_peak;
static uint32_t ls_wait, ls_win;
static volatile uint8_t ls_last; static volatile uint32_t ls_count;      /* the audio flow's: 1 low, 2 middle, 3 high; how many heard */
static const uint8_t LS_SOUND[3] = { 0, 1, 4 };                           /* bass drum, snare, closed hat */

/* FOLLOW: the tempo and the beat of what is heard. Every hit's time is kept; the tempo is the one whose eighth-note
 * grid the last eight seconds of hits sit on best (75 to 160 a minute), and the machine's own beat is drawn to that
 * grid. The same beat is what CLK IN's pulses move (one pulse a sixteenth). It is handed to the instrument as the
 * clock it already follows. A host's clock (a DAW, MIDI clock, Link) always comes first. */
static double fol_t[32], fol_bpm = 120.0, fol_beat; static unsigned fol_n; static uint8_t fol_lock, fol_src; static uint32_t clk_n, clk_quiet;
static volatile uint16_t fol_shown;                                          /* the tempo heard, x 10, for the panel; 0: none yet */
static float turn_of(float re, float im)                                     /* the angle, in turns, -0.5 .. 0.5 */
{
    float ax = re < 0 ? -re : re, ay = im < 0 ? -im : im, a = ax > ay ? ay / (ax + 1e-20f) : ax / (ay + 1e-20f), q = a * a;
    float r = ((-0.0464964749f * q + 0.15931422f) * q - 0.327622764f) * q * a + a;   /* atan, 0 .. pi/4 */
    if (ay > ax) r = 1.57079637f - r;
    if (re < 0) r = 3.14159274f - r;
    return (im < 0 ? -r : r) * 0.159154943f;
}
static void follow_onset(double t)
{
    fol_t[fol_n++ & 31u] = t;
    unsigned n = fol_n < 32u ? fol_n : 32u; float best = 0.0f, best_bpm = 0.0f, best_turn = 0.0f; unsigned used = 0;
    if (n < 6u) return;
    for (float bpm = 75.0f; bpm <= 160.0f; bpm += 0.5f) {
        float f = bpm * (1.0f / 30.0f), re = 0.0f, im = 0.0f, score; unsigned k = 0;
        for (unsigned i = 0; i < n; i++) {
            float dt = (float)(t - fol_t[i]), ph; if (dt > 8.0f) continue;
            ph = dt * f; ph -= (float)(int)ph; re += vd_sin(0.25f - ph < 0 ? 1.25f - ph : 0.25f - ph); im -= vd_sin(ph); k++;
        }
        score = (re * re + im * im) / (float)(k * k + 1u);
        if (fol_lock && bpm > (float)fol_bpm - 3.0f && bpm < (float)fol_bpm + 3.0f) score *= 1.1f;   /* stay where it is, if that still fits */
        if (score > best) { best = score; best_bpm = bpm; best_turn = turn_of(re, im); used = k; }
    }
    if (used < 6u || best < 0.5f) return;
    {
        double grid = -(double)best_turn; grid -= (double)(long)grid; if (grid < 0) grid += 1.0;      /* where in an eighth this moment is */
        if (!fol_lock || fol_src != 1) { fol_bpm = best_bpm; fol_beat = grid * 0.5 - 0.5; fol_lock = 1; fol_src = 1; }   /* it comes in on the next eighth */
        else {
            double now = fol_beat * 2.0, e; now -= (double)(long)now; e = grid - now; if (e > 0.5) e -= 1.0; else if (e < -0.5) e += 1.0;
            fol_beat += e * 0.25;
            fol_bpm += ((double)best_bpm - fol_bpm) * 0.5;
        }
        fol_shown = (uint16_t)(fol_bpm * 10.0 + 0.5);
    }
}
static double clk_origin;
static unsigned clk_division;
/* A pulse: at CLK IN, or a click at the audio input. `seconds` since the last (0: the first), `late`: the beats that
 * have gone by since it came. The tempo is taken over a sixteenth's worth of pulses, so 24 and 48 a quarter do not
 * shake it; the beat is drawn to the pulse's own place, and never runs past the next pulse before it has come. */
static float clk_sum; static uint8_t clk_k, clk_run, clk_taken; static uint32_t clk_since;
/* Sample the DIN run wire before processing the block's first CLK IN. */
static void listen_run_wire(void)
{
    uint8_t run = sync_set[SY_DIN] && vibe_cv_in() > 1.5f;
    if (run == clk_run) return;
    clk_run = run;
    clk_n = clk_k = 0;
    clk_sum = 0.0f;
    if (fol_src == 2) fol_lock = 0;
}
static void follow_pulse(float seconds, double late)
{
    unsigned ppq = sync_ppq_in(), group = ppq > 4u ? ppq / 4u : 1u;
    if (sync_set[SY_DIN] && !clk_run) return;
    /* Keep the old division through the edge that ends its interval.
     * Never reinterpret an elapsed pulse count at the new rate. */
    if (!clk_n) clk_origin = 0.0;
    else if (ppq != clk_division) {
        clk_origin += (double)clk_n / (double)clk_division;
        clk_n = 0;
    }
    clk_division = ppq;
    double want = clk_origin + (double)clk_n / (double)ppq + late, gain = ppq > 4u ? 2.0 / (double)ppq : 1.0;
    if (clk_n && seconds > 0.002f && seconds < 2.5f) {
        double b = 60.0 / ((double)seconds * (double)ppq);
        clk_sum += seconds;
        if (++clk_k >= group) { b = 60.0 * (double)clk_k / ((double)clk_sum * (double)ppq); clk_sum = 0.0f; clk_k = 0; if (b >= 20.0 && b <= 400.0) fol_bpm = b; }
        else if (clk_n <= group && b >= 20.0 && b <= 400.0) fol_bpm = b;         /* the first few: the best there is yet */
    } else { clk_sum = 0.0f; clk_k = 0; }
    if (!fol_lock || fol_src != 2 || want - fol_beat > 0.2 || fol_beat - want > 0.2) fol_beat = want;
    else if (want > fol_beat && want - fol_beat < 3e-4) fol_beat = want;      /* it was waiting for this pulse: now */
    else fol_beat += (want - fol_beat) * gain;
    clk_n++; clk_quiet = 0; fol_lock = 1; fol_src = 2; fol_shown = (uint16_t)(fol_bpm * 10.0 + 0.5);
}
static void follow_ahead(void)                                               /* after the beat has moved on: not past the pulse that has not come */
{
    if (!clk_n) return;
    double next = clk_origin + (double)clk_n / (double)clk_division - 1e-4;
    if (fol_lock && fol_src == 2 && fol_beat > next) fol_beat = next;
}

/* FOLLOW CLICK: a click at the audio input is a pulse, on its sample. Asked first without moving anything (commit 0):
 * the frame of the first click in what is to come, so the slice can end there and the next begin on the click with
 * the beat already moved; then the frames that were played are gone over for good (commit 1). */
static const float *click_in; static uint8_t click_own;                     /* this block's click input; 1: IN 2, so IN 1 is still listened to */
static unsigned click_scan(const float *in, unsigned n, int commit)
{
    /* A square clock can be high for half its period. A moving average
     * would eventually classify those pulses as background. Rearm on a
     * low level instead. Keep the drum detector's state independent. */
    static uint8_t click_high;
    static uint32_t click_wait;
    const float floor = 0.02f + (float)(127 - in_set[5]) * (0.30f / 127.0f);
    const uint32_t hold = rate * (sync_ppq_in() > 4u ? 2u : 8u) / 1000u;
    uint32_t wait = click_wait, since = clk_since;
    uint8_t high = click_high;
    for (unsigned i = 0; i < n; i++) {
        float ax = in[i] < 0 ? -in[i] : in[i];
        if (wait) wait--;
        if (ax < floor * 0.5f) high = 0;
        if (!high && ax > floor) {
            high = 1;
            if (!wait) {
                if (!commit) return i;
                if (!clk_taken) follow_pulse((float)since / (float)rate, (double)(n - i) / (double)rate * fol_bpm / 60.0);
                clk_taken = 0; since = 0; wait = hold; ls_last = 3; ls_count = ls_count + 1u;
            }
        }
        since++;
    }
    if (commit) { click_high = high; click_wait = wait; clk_since = since; }
    return n;
}
static unsigned click_ahead(const float *in, unsigned want)                   /* before a slice: how long it may be */
{
    unsigned at = click_scan(in, want, 0);
    if (at == 0u && !clk_taken) { follow_pulse((float)clk_since / (float)rate, 0.0); clk_taken = 1; }
    return at && at < want ? at : want;
}

static void listen_fire(void)
{
    float all = ls_e[0] + ls_e[1] + ls_e[2] + 1e-12f;
    unsigned kind = ls_e[0] > all * 0.5f ? 0u : ls_e[2] > all * 0.35f ? 2u : 1u;
    int v = (int)(ls_peak * 180.0f); v = v < 30 ? 30 : v > 127 ? 127 : v;
    if (in_set[4]) studio_note(&machine, BB_LOW_NOTE + bb_sound_pad(LS_SOUND[kind]), (unsigned)v);
    if (in_set[6]) { float p = ls_peak * 2.0f * (float)in_set[6] * (1.0f / 127.0f); voice.pump = p > 1.0f ? 1.0f : p; voice.pump_at = voice.clock; }
    if (in_set[7] == 1) follow_onset((double)frames_run / (double)rate - 0.012);   /* the hit began the listening window ago */
    ls_last = (uint8_t)(kind + 1u); ls_count = ls_count + 1u;
}
static void listen_audio(const float *in, unsigned n)
{
    if (fol_src == 2 && fol_lock) {                                          /* the pulses stopped: half a second and two of them */
        uint32_t most = rate / 2u + (uint32_t)((double)rate * 120.0 / (fol_bpm * (double)sync_ppq_in()));
        if ((clk_quiet += n) > most) { fol_lock = 0; clk_n = 0; }
    }
    if (fol_src == 1 && fol_lock && in_set[7] != 1) fol_lock = 0;                              /* FOLLOW turned off */
    if (in_set[7] == 2) {                                                    /* an input is the clock: IN 2 if it is there, so IN 1 can still be played */
        if (click_in) { click_scan(click_in, n, 1); click_in += n; }
        if (!click_own) return;
    }
    if (!in || (!in_set[4] && !in_set[6] && !in_set[7])) return;
    const float r = (float)rate, a_low = 6.2832f * 180.0f / r, a_top = 6.2832f * 3500.0f / r > 0.9f ? 0.9f : 6.2832f * 3500.0f / r;
    const float fall = 1.0f - 1.0f / (0.005f * r), a_slow = 1.0f / (0.15f * r);
    const float floor = 0.02f + (float)(127 - in_set[5]) * (0.30f / 127.0f);
    for (unsigned i = 0; i < n; i++) {
        float x = in[i], ax = x < 0 ? -x : x, lo, mid, hi;
        ls_low += a_low * (x - ls_low); ls_top += a_top * (x - ls_top);
        lo = ls_low; mid = ls_top - ls_low; hi = x - ls_top;
        ls_fast = ax > ls_fast ? ax : ls_fast * fall;
        if (ls_win) {
            ls_e[0] += lo * lo; ls_e[1] += mid * mid; ls_e[2] += hi * hi; if (ax > ls_peak) ls_peak = ax;
            if (!--ls_win) listen_fire();
        } else if (ls_wait) ls_wait--;
        else if (ls_fast > floor && ls_fast > ls_slow * 3.0f) { ls_win = rate * 12u / 1000u + 1u; ls_wait = rate * 70u / 1000u; ls_e[0] = ls_e[1] = ls_e[2] = 0.0f; ls_peak = ax; }
        ls_slow += (ax - ls_slow) * a_slow;
    }
}
