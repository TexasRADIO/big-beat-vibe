/* SPDX-License-Identifier: GPL-3.0-only */
/* Every drum its own output. A host with more than four outputs (a DAW's multi-output plugin, an audio interface on
 * the Box) is given the eleven sounds one each on OUT 5 to OUT 15, as they are before the effects and the output
 * stage: dry, mono, at the level they have in the mix. OUT L/R stay the whole mix, effects and all, so nothing has to
 * be rebuilt to use them; OUT 3/4 are left for the clock (sync.h). With four outputs or fewer nothing is taken and
 * nothing is spent. A sound that has been sampled is on its output as its take (sampler.h). */
enum { OUTS_FIRST = 4 };
static void outs_block(unsigned n)                              /* before a block's first frame */
{
    int have = vibe_output_count() > OUTS_FIRST;
    bb_stems_on = (unsigned char)have; bb_stems_pos = 0;
    if (have) for (unsigned s = 0; s < BB_SOUNDS; s++) { float *t = bb_stems[bb_sound_pad(s)]; for (unsigned i = 0; i < n && i < BB_STEMS_FRAMES; i++) t[i] = 0.0f; }
}
static void outs_send(unsigned n)                               /* after its last */
{
    if (!bb_stems_on) return;
    for (unsigned s = 0; s < BB_SOUNDS; s++) {
        float *o = vibe_output(OUTS_FIRST + (int)s); const float *t = bb_stems[bb_sound_pad(s)];
        if (o) for (unsigned i = 0; i < n && i < BB_STEMS_FRAMES; i++) {
            float v = t[i] * 0.8f;
            /* Individual outputs bypass the mix limiter. Keep unity slope at
             * 0.95 and approach 0.99 smoothly on overlapping strikes. */
            float a = v < 0 ? -v : v;
            if (a > 0.95f) {
                float peak = 0.99f - 0.0016f / (a - 0.91f);
                v = v < 0 ? -peak : peak;
            }
            o[i] = v == v ? v : 0.0f;
        }
    }
}
