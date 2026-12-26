/* SPDX-License-Identifier: GPL-3.0-only */
/* SYNC: how The Big Beat keeps time with other machines that do not speak MIDI.
 *
 *   GATE     the GATE jack as a clock: 1, 2, 4, 24 or 48 pulses a quarter note (TRIG: the chosen sound's hits, as before).
 *            2 is a volca's and a Pocket Operator's, 4 a modular's sixteenths, 24 is Sync24 (a TR-808's, a TB-303's DIN
 *            socket), 48 Sync48. The pulses are the sequencer's own ticks, so they are right whatever leads: the
 *            machine's tempo, a DAW, MIDI clock, Link, or what it follows by ear.
 *   DIN      Sync24's second wire: CV OUT is 5 V while the machine plays and 0 V while it is stopped, and CV IN, high,
 *            is what lets CLK IN's pulses count (a Sync24 master's clock runs on while it is stopped).
 *   PULSE    the same clock as sound, on the sample: OUT 3, OUT R (the drums in mono on OUT L), or the headphones'
 *            jack; or CLICK, a metronome that only the headphones hear.
 *   CLK IN   how many pulses a quarter note come in: at the CLK IN jack, and as clicks at the audio input
 *            (LISTEN, FOLLOW: CLICK): IN 2 when the host has it, leaving IN 1 to be sampled and played; else IN 1.
 *
 * The GATE jack is a level the host reads between blocks (256 frames at the most), so a pulse there is held high for
 * one whole block at least and may be a block late; the sound outputs are exact. */
/* Count intended rises against what the host can actually observe.
 * No tempo or buffer-size guess, and no change to the player's routing. */
static unsigned sy_rises, sy_half;
/* Low byte identifies the affected division. Upper bits advise the panel
 * using the actual pulse period, including host tempo changes. */
static _Atomic unsigned sy_missed;
/* The host samples one GATE level per call. Only advise on repeated
 * block lengths while stopped. A single long block proves no loss. */
static _Atomic unsigned sy_preview;
static unsigned sy_frames, sy_stable;
static void sync_preview_reset(void)
{
    sy_preview = sy_frames = sy_stable = 0;
}
enum { SY_IN, SY_GATE, SY_DIN, SY_PULSE };
enum { PULSE_OFF, PULSE_OUT3, PULSE_OUTR, PULSE_PHONES, PULSE_CLICK, PULSE_KINDS };
static const uint8_t SYNC_PPQ[5] = { 1, 2, 4, 24, 48 };
static volatile uint8_t sync_set[4] = { 2, 0, 0, 0 };          /* CLK IN 4 a quarter; GATE the chosen sound; DIN off; PULSE off */
static float sy_buf[VIBE_MAX_BLOCK], sy_beep_at, sy_beep_step;
static uint32_t sy_high, sy_gate, sy_beep, sy_until_edge;
static uint8_t sy_gate_up, sy_flags = 0xFF;

static unsigned sync_ppq_out(void) { unsigned g = sync_set[SY_GATE]; return g ? SYNC_PPQ[g - 1u] : 2u; }
static unsigned sync_ppq_in(void) { return SYNC_PPQ[sync_set[SY_IN] < 5u ? sync_set[SY_IN] : 2u]; }

static void sync_block(const bb_inst *m, unsigned frames)                        /* once, before a block's first frame */
{
    if (!m->running && sync_set[SY_GATE]) {
        if (frames != sy_frames) { sy_frames = frames; sy_stable = 0; }
        if (sy_stable < 3) sy_stable++;
        const vibe_transport_info *t = vibe_transport();
        float bpm = t && t->has && t->bpm >= 20 && t->bpm <= 999 ? t->bpm : m->tempo;
        unsigned info = sy_stable == 3 ? (frames << 20) | (unsigned)(bpm * 1000 + .5f) : 0;
        if (sy_preview != info) sy_preview = info;
    } else if (sy_stable) sync_preview_reset();
    /* The next callback can be longer than the one that raised GATE.
     * Before extending high through this block, reserve a full worst-case
     * callback for low. The host samples only at callback boundaries. */
    if (sy_until_edge < frames + VIBE_MAX_BLOCK) sy_gate = 0;
    if (sy_gate_up && !sy_gate) { sy_gate_up = 0; vibe_gate_out(0); }       /* a pulse is lowered only between blocks, so the host has seen it high */
    if (!m->running) sy_high = 0;
}
/* Controls and the host can change transport after the block begins. */
static void sync_transport(const bb_inst *m)
{
    static uint8_t was_din;
    if (sync_set[SY_DIN] || was_din)
        vibe_cv_out(sync_set[SY_DIN] && m->running ? 5.0f : 0.0f);
    was_din = sync_set[SY_DIN];
    if (!m->running) {
        sy_high = sy_beep = sy_gate = 0;
        if (sy_gate_up) { sy_gate_up = 0; vibe_gate_out(0); }
    }
}
/* a slice of the block: `played` when the sequencer's tick `at` (96 a quarter, from the pattern's start) sounded on its first frame */
static void sync_slice(int played, uint32_t at, unsigned from, unsigned n, double bpm)
{
    unsigned ppq = sync_ppq_out(), every = 96u / ppq;
    if (played && at % every == 0u) {
        if (sync_set[SY_GATE]) ++sy_rises;
        uint32_t half = (uint32_t)((double)rate * 30.0 / (bpm * (double)ppq)), most = rate * 15u / 1000u;
        sy_high = half < most ? half : most; if (!sy_high) sy_high = 1;
        if (sync_set[SY_GATE]) {
            vibe_gate_out(1);
            sy_gate_up = 1;
            sy_half = half;
            sy_until_edge = 2u * half;
            sy_gate = ppq < 24u ? sy_high : sy_high / 2u;
        }
    }
    if (played && at % 96u == 0u && sync_set[SY_PULSE] == PULSE_CLICK) {
        sy_beep = rate / 30u; sy_beep_at = 0.0f; sy_beep_step = (at % 384u == 0u ? 1760.0f : 880.0f) / (float)rate;
    }
    for (unsigned i = 0; i < n && from + i < VIBE_MAX_BLOCK; i++) {
        float s = 0.0f;
        if (sync_set[SY_PULSE] == PULSE_CLICK) {
            if (sy_beep) { s = vd_sin(sy_beep_at) * 0.5f * (float)sy_beep * 30.0f / (float)rate; sy_beep_at += sy_beep_step; if (sy_beep_at >= 1.0f) sy_beep_at -= 1.0f; sy_beep--; }
        } else if (sy_high) s = 0.9f;
        if (sy_high) sy_high--;
        sy_buf[from + i] = s;
    }
    sy_until_edge = sy_until_edge > n ? sy_until_edge - n : 0u;
    sy_gate = sy_gate > n ? sy_gate - n : 0u;
}
/* A live audition reads the trimmed recording directly at source speed.
 * It never strikes a drum, occupies a voice or enters a send or MIDI OUT. */
static int cue_available(void)
{
    return vibe_cue_host() && sync_set[SY_PULSE] != PULSE_PHONES && !rec_live;
}
static struct {
    unsigned sound, version, end, elapsed;
    double at, step;
    float last, carry, carry_step;
} preview_take;
static void cue_start(unsigned s)
{
    if (s >= BB_SOUNDS || !cue_available()) return;
    unsigned len = smp_len[s], hz = smp_rate[s], hi = trim_hi[s];
    unsigned lo = trim_lo[s], version = smp_version[s];
    if (!len || len > SMP_MAX || !hz || (version & 1u) || hi > 1024 || lo >= 1024) return;
    /* A second tap replaces the source immediately. Blend from the last
     * cue contribution, never from the master or a stored audio pointer. */
    preview_take.carry = preview_take.end ? preview_take.last : 0.0f;
    preview_take.sound = s;
    preview_take.version = version;
    preview_take.at = len * lo / 1024u;
    preview_take.end = hi ? len * hi / 1024u : len;
    preview_take.step = (double)hz / rate;
    unsigned span = preview_take.end > preview_take.at ?
        (unsigned)((preview_take.end - preview_take.at) / preview_take.step) : 0;
    preview_take.carry_step = span && span < 64 ? 1.0f / span : 1.0f / 64;
    preview_take.elapsed = 0;
}
static void cue_mix(float *l, float *r, int n)
{
    unsigned s = preview_take.sound, end = preview_take.end;
    if (!end) return;
    if (!l || !r || !machine.running || !cue_available() || smp_version[s] != preview_take.version) {
        preview_take.end = 0;
        return;
    }
    double at = preview_take.at, step = preview_take.step;
    for (int i = 0; i < n && at < end; i++, at += step) {
        unsigned k = (unsigned)at;
        float a = smp[s][k], b = k + 1 < end ? smp[s][k+1] : a;
        float gain = preview_take.elapsed < 64 ? preview_take.elapsed / 64.0f : 1.0f;
        if (end - at < 64 * step) gain *= (float)((end - at) / (64 * step));
        float x = (a + (b - a) * (float)(at - k)) * gain * (0.5f / 32768.0f);
        if (preview_take.elapsed < 64) {
            float left = 1.0f - preview_take.elapsed * preview_take.carry_step;
            if (left > 0) x += preview_take.carry * left;
        }
        preview_take.last = x;
        l[i] += x; r[i] += x;
        linked_peak(l + i, r + i, 0.98f, 0.019f);
        preview_take.elapsed++;
    }
    preview_take.at = at;
    if (at >= end) preview_take.end = 0;
}
/* after the block's mix: where the pulse goes. The headphones' own signal is the mix, unless it is the pulse's. */
static void sync_out(float *l, float *r, int n)
{
    static unsigned previous_mode, previous_high, warn_left;
    unsigned mode = sync_set[SY_GATE];
    if (mode != previous_mode || !machine.running) {
        previous_high = warn_left = 0;
        previous_mode = mode;
    }
    if (mode && machine.running) {
        unsigned rise = sy_gate_up && !previous_high;
        if (sy_rises > rise) warn_left = 2u * rate;
        else warn_left = warn_left > (unsigned)n ? warn_left - (unsigned)n : 0;
        previous_high = sy_gate_up;
    }
    sy_rises = 0;
    unsigned advice = sy_half >= 128 ? 128u : sy_half >= 64 ? 64u : 0u;
    unsigned warning = warn_left ? mode | (advice << 8) : 0;
    if (sy_missed != warning) sy_missed = warning;

    unsigned to = sync_set[SY_PULSE]; float *cl = vibe_cue(0), *cr = vibe_cue(1), *o;
    if (n > VIBE_MAX_BLOCK) n = VIBE_MAX_BLOCK;
    if (to == PULSE_OUTR) for (int i = 0; i < n; i++) { l[i] = (l[i] + r[i]) * 0.5f; r[i] = sy_buf[i]; }
    if (to == PULSE_OUT3 && (o = vibe_output(2)) != 0) for (int i = 0; i < n; i++) o[i] = sy_buf[i];
    if (cl && cr) for (int i = 0; i < n; i++) {
        if (to == PULSE_PHONES) cl[i] = cr[i] = sy_buf[i];
        else if (to == PULSE_OUTR) cl[i] = cr[i] = l[i];
        else if (to == PULSE_CLICK && sy_buf[i] != 0.0f) {
            cl[i] = l[i] + sy_buf[i]; cr[i] = r[i] + sy_buf[i];
            linked_peak(cl + i, cr + i, 0.98f, 0.019f);
        } else { cl[i] = l[i]; cr[i] = r[i]; }
    }
    cue_mix(cl, cr, n);
}
/* the panel's flow: what the host is told about the outputs, when it changes */
static void sync_tell(void)
{
    uint8_t want = (uint8_t)(VIBE_OUT_CUE | (sync_set[SY_PULSE] == PULSE_OUTR ? VIBE_OUT_DUAL_MONO : 0));
    if (want == sy_flags) return;
    sy_flags = want; vibe_outputs(want); vibe_output_names("DRUMS", "SYNC");
}
static const char *sync_text(unsigned k)
{
    static const char *const rate_name[6] = { "TRIG", "1", "2", "4", "24", "48" };
    static const char *const to[PULSE_KINDS] = { "OFF", "OUT 3", "OUT R", "PHONES", "CLICK" };
    unsigned v = sync_set[k];
    return k == SY_IN ? rate_name[(v < 5u ? v : 2u) + 1u] : k == SY_GATE ? rate_name[v < 6u ? v : 0u] : k == SY_DIN ? (v ? "ON" : "OFF") : to[v < PULSE_KINDS ? v : 0u];
}
static unsigned sync_top(unsigned k) { return k == SY_IN ? 4u : k == SY_GATE ? 5u : k == SY_DIN ? 1u : PULSE_KINDS - 1u; }
