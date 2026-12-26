/* SPDX-License-Identifier: GPL-3.0-only */
/* The face of The Big Beat on VIBE FM: made for its 480 x 320 display, in Will's hand. Black ground, his three colours,
 * his figures (a pair of one plain shape for each kind of drum, phasing on its own hits), his words and his figures
 * for the numbers. The figures are geometry and are drawn at the size the page wants; his words and numbers are his
 * pixels and are never scaled. */
#include "../../ui/bb_words.inc"
#include "../../ui/bb_type.inc"
#include "../../vendor/x0x/fastmath.h"
static uint16_t *face_fb; static int face_w = 480, face_h = 320;   /* the picture drawn into: the display, or the stage */
static void face_into(uint16_t *fb, int w, int h) { face_fb = fb; face_w = w; face_h = h; }
static void face_px(int x, int y, uint16_t c, float a)
{
    if (a <= 0.02f || x < 0 || x >= face_w || y < 0 || y >= face_h) return;
    if (a > 1.0f) a = 1.0f;
    uint16_t o = face_fb[y * face_w + x];
    unsigned r = (unsigned)((float)(c >> 11) * a + 0.5f), g = (unsigned)((float)(c >> 5 & 63u) * a + 0.5f), b = (unsigned)((float)(c & 31u) * a + 0.5f);
    if ((o >> 11) > r) r = o >> 11;
    if ((o >> 5 & 63u) > g) g = o >> 5 & 63u;
    if ((o & 31u) > b) b = o & 31u;
    face_fb[y * face_w + x] = (uint16_t)(r << 11 | g << 5 | b);
}
static float face_root(float v) { float r = v > 1.0f ? v * 0.5f : 1.0f; for (int i = 0; i < 6; i++) r = 0.5f * (r + v / r); return v <= 0 ? 0.0f : r; }
static void face_ring(float cx, float cy, float r, float line, uint32_t rgb)
{
    uint16_t c = ink565(rgb); float outer = r + line * 0.5f, inner = r - line * 0.5f;
    /* Only the two arcs can put ink on this row. Pad each horizontal
     * span by a pixel, then use the original distance and coverage tests. */
    float hi = (outer + 1.0f) * (outer + 1.0f), lo = (inner - 1.0f) * (inner - 1.0f);
    for (int y = (int)(cy - outer - 2); y <= (int)(cy + outer + 2); y++) {
        float dy = (float)y + 0.5f - cy, yy = dy * dy;
        if (yy > hi) continue;
        float edge = __builtin_sqrtf(hi - yy);
        float hole = yy < lo ? __builtin_sqrtf(lo - yy) : 0.0f;
        int first = (int)(cx - edge - 1.5f), last = (int)(cx + edge + 0.5f);
        int left = (int)(cx - hole + 0.5f), right = (int)(cx + hole - 1.5f);
        for (int x = first; x <= last; x++) {
            if (x > left && x < right) x = right;
            float dx = (float)x + 0.5f - cx, d2 = dx * dx + yy;
            if (d2 > hi || d2 < lo) continue;
            float d = face_root(d2), a = outer - d + 0.5f, b = d - inner + 0.5f;
            face_px(x, y, c, a < b ? a : b);
        }
    }
}
static void face_line(float ax, float ay, float bx, float by, float line, uint32_t rgb)
{
    uint16_t c = ink565(rgb); float r = line * 0.5f;
    float lo_x = ax < bx ? ax : bx, hi_x = ax > bx ? ax : bx, lo_y = ay < by ? ay : by, hi_y = ay > by ? ay : by;
    float vx = bx - ax, vy = by - ay, len = vx * vx + vy * vy;
    /* Only visit the part of each scanline close enough to the stroke.
     * Project the row onto the line, padded by its width and half a pixel. */
    int project = vy > 1.0f || vy < -1.0f;
    float slope = project ? vx / vy : 0.0f;
    float reach = (r + 0.5f) * __builtin_sqrtf(1.0f + slope * slope);
    for (int y = (int)(lo_y - r - 1); y <= (int)(hi_y + r + 1); y++) {
        float left = lo_x - r - 1, right = hi_x + r + 1;
        if (project) {
            float mid = ax + ((float)y + 0.5f - ay) * slope;
            if (mid - reach - 1 > left) left = mid - reach - 1;
            if (mid + reach < right) right = mid + reach;
        }
        if (left > right) continue;
        for (int x = (int)left; x <= (int)right; x++) {
            float qx = (float)x + 0.5f - ax, qy = (float)y + 0.5f - ay, t = len > 0 ? (qx * vx + qy * vy) / len : 0;
            if (t < 0) t = 0; else if (t > 1) t = 1;
            float dx = qx - t * vx, dy = qy - t * vy, d2 = dx * dx + dy * dy;
            if (d2 > (r + 0.5f) * (r + 0.5f)) continue;
            face_px(x, y, c, r - __builtin_sqrtf(d2) + 0.5f);
        }
    }
}
static void face_shape(const float *xy, unsigned n, float ox, float oy, float s, float line, uint32_t rgb)
{
    for (unsigned i = 0; i < n; i++) { unsigned j = (i + 1u) % n; face_line(ox + s * xy[2 * i], oy + s * xy[2 * i + 1], ox + s * xy[2 * j], oy + s * xy[2 * j + 1], line, rgb); }
}
/* One drum: Will's pair for its kind, about (cx, cy), `s` of the size he drew it (his is 1: a circle of radius 58.46
 * with a line of 3). A hit snaps the pair together; it swings out past its place and back and comes to rest as drawn. */
static void face_figure(unsigned kind, float cx, float cy, float s, unsigned age_ms, uint32_t rgb)
{
    static const float SIX[12] = {-58.16f, 0, -29.08f, -40, 29.08f, -40, 58.16f, 0, 29.08f, 40, -29.08f, 40};
    static const float EIGHT[16] = {-24.23f, -40, 24.23f, -40, 58.49f, -16.57f, 58.49f, 16.57f, 24.23f, 40, -24.23f, 40, -58.49f, 16.57f, -58.49f, -16.57f};
    static const float BELL[8] = {-19.65f, -48.5f, 19.65f, -48.5f, 38.2f, 48.5f, -38.2f, 48.5f};
    float m = 1.0f, R = 58.46f * s, w = 3.0f * s; if (w < 1.6f) w = 1.6f;
    if (age_ms < 700u) { float t = (float)age_ms * 0.001f; m = 1.0f - fm_cosf(6.2831853f * 4.5f * t) * fm_expf(-t / 0.16f); }
    float h = 0.5f * (m - 1.0f);
    switch (kind) {
    case BB_KIND_KICK: face_ring(cx + s * (-11.5f - 23.0f * h), cy, R, w, rgb); face_ring(cx + s * (11.5f + 23.0f * h), cy, R, w, rgb); break;
    case BB_KIND_SNARE: face_ring(cx, cy + s * (-10.5f - 21.0f * h), R, w, rgb); face_ring(cx, cy + s * (10.5f + 21.0f * h), R, w, rgb); break;
    case BB_KIND_TOM: case BB_KIND_BLOCK: face_ring(cx + s * (-10.0f - 20.0f * h), cy + s * (-10.0f - 20.0f * h), R, w, rgb); face_ring(cx + s * (10.0f + 20.0f * h), cy + s * (10.0f + 20.0f * h), R, w, rgb); break;
    case BB_KIND_RIM: face_ring(cx, cy + s * (-3.0f - 6.0f * h), R, w, rgb); face_ring(cx, cy + s * (3.0f + 6.0f * h), R, w, rgb); break;
    case BB_KIND_CLAP:
        for (int i = 0; i < 6; i++) { float x = 20.0f * (float)(i - 3) + 10.0f + ((i & 1) ? 20.0f : -20.0f) * h; face_line(cx + s * (x - 10.0f), cy + s * 58.0f, cx + s * (x + 10.0f), cy - s * 58.0f, w * 1.5f, rgb); }
        break;
    case BB_KIND_BELL: face_shape(BELL, 4, cx, cy + s * (-10.0f - 20.0f * h), s, w, rgb); face_shape(BELL, 4, cx, cy + s * (10.0f + 20.0f * h), s, w, rgb); break;
    case BB_KIND_CLOSED_HAT: face_shape(SIX, 6, cx, cy + s * (-5.5f - 11.0f * h), s, w, rgb); face_shape(SIX, 6, cx, cy + s * (5.5f + 11.0f * h), s, w, rgb); break;
    case BB_KIND_OPEN_HAT: face_shape(SIX, 6, cx, cy + s * (-8.5f - 17.0f * h), s, w, rgb); face_shape(SIX, 6, cx, cy + s * (8.5f + 17.0f * h), s, w, rgb); break;
    default: face_shape(EIGHT, 8, cx, cy + s * (-5.5f - 11.0f * h), s, w, rgb); face_shape(EIGHT, 8, cx, cy + s * (5.5f + 11.0f * h), s, w, rgb); break;
    }
}
static void face_bits(int x, int y, unsigned w, unsigned h, const uint8_t *b, uint32_t rgb)
{
    uint16_t c = ink565(rgb); unsigned stride = (w + 7u) / 8u;
    for (unsigned r = 0; r < h; r++) for (unsigned i = 0; i < w; i++) if (b[r * stride + i / 8u] & (0x80u >> (i & 7u))) {
        int px = x + (int)i, py = y + (int)r; if (px >= 0 && px < face_w && py >= 0 && py < face_h) face_fb[py * face_w + px] = c; }
}
static const bb_word *face_word_of(const char *name, int head)
{
    for (unsigned i = 0; i < sizeof WORDS / sizeof WORDS[0]; i++) {
        const char *a = WORDS[i].name, *b = name;
        if (WORDS[i].head != head) continue;
        while (*a && (*a == *b || *a == *b - 32)) { a++; b++; }
        if (!*a && !*b) return &WORDS[i];
    }
    return 0;
}
/* a word of his, centred on `mid` (or from `mid` when left is set), its line at `base`; 0 if he has not drawn it */
static int face_word(const char *name, int head, int mid, int base, uint32_t rgb, int left)
{
    const bb_word *w = face_word_of(name, head);
    if (!w) return 0;
    face_bits(left ? mid : mid - w->w / 2, base - WORD_UP, w->w, WORD_ROWS, WORD_BITS + w->at, rgb);
    return w->w;
}
/* a number in his large figures (30 high), centred on `mid`, its top at `y` */
static void face_number(unsigned v, int mid, int y, uint32_t rgb)
{
    static const uint8_t L[10] = {1, 2, 1, 1, 2, 1, 1, 1, 1, 2}, R[10] = {1, 1, 1, 1, 0, 1, 1, 1, 1, 2};
    char t[6]; int w = 0, n = 0; unsigned q = v; do t[n++] = (char)(q % 10u); while (q /= 10u);
    for (int i = 0; i < n; i++) w += L[(int)t[i]] + BIG[(int)t[i]].w + R[(int)t[i]];
    int x = mid - w / 2;
    for (int i = n - 1; i >= 0; i--) { int d = t[i]; x += L[d]; face_bits(x, y, BIG[d].w, BIG_H, WORD_BITS + BIG[d].at, rgb); x += BIG[d].w + R[d]; }
}
/* a number in his small figures, ending at `right`, its line at `base` */
static void face_small(unsigned v, int right, int base, uint32_t rgb)
{
    char t[6]; int n = 0, w = 0; unsigned q = v; do t[n++] = (char)(q % 10u); while (q /= 10u);
    for (int i = 0; i < n; i++) w += SMALL[(int)t[i]].adv;
    int x = right - w;
    for (int i = n - 1; i >= 0; i--) { int d = t[i]; face_bits(x + SMALL[d].left, base - WORD_UP, SMALL[d].w, WORD_ROWS, WORD_BITS + SMALL[d].at, rgb); x += SMALL[d].adv; }
}
/* where each of the eleven sounds stands on the kit page: six over five */
static void face_place(unsigned sound, int *x, int *y) { if (sound < 6) { *x = 40 + 80 * (int)sound; *y = 58; } else { *x = 80 + 80 * (int)(sound - 6); *y = 124; } }

/* Every other word: the face cut after his page study (ui/bb_type.inc), a capital then small letters. Three sizes:
 * 16 high for a caption, 28 for a value or a title, 32 heavy. */
enum { FACE_WORD, FACE_PARAM, FACE_BOLD, FACE_ASIS = 64 };   /* FACE_ASIS added: a name as it is written (a kit folder's) */
static const struct { const uint8_t *w; const uint32_t *rows; uint8_t height, gap; } FACE_OF[3] = {
    {bb_word_w, &bb_word_rows[0][0], BB_WORD_H, 1}, {bb_param_w, &bb_param_rows[0][0], BB_PARAM_H, 1}, {bb_bold_w, &bb_bold_rows[0][0], BB_BOLD_H, 2}};
static unsigned face_glyph(char ch) { unsigned c = (unsigned char)ch; return c >= 32u && c < 128u ? c - 32u : 0u; }
/* a word that stays in capitals: a name of letters, not a word */
static int face_caps(const char *t)
{
    static const char *const CAPS[] = { "FX", "LFO", "DIN", "BPM", "CV", "CLK", "MIDI", "USB", "REC", "OUT", "IN", "A", "B", "F1", "F2", "F3", "F4", "F5", "F6", "K6", "DATA", "SHIFT", "OCT", "PPQ", "BAR" };
    for (unsigned i = 0; i < sizeof CAPS / sizeof CAPS[0]; i++) { const char *a = CAPS[i], *b = t; while (*a && *a == *b) { a++; b++; }
        if (!*a && !((*b >= 'A' && *b <= 'Z') || (*b >= 'a' && *b <= 'z'))) return i < 10 || i == 24 ? 1 : 1; }
    return 0;
}
static int face_text_w(const char *t, int face)
{
    int w = 0, first = 1;
    int keep = 0, asis = face & FACE_ASIS; face &= 63;
    for (; *t; t++) { char c = *t; if (first) keep = face_caps(t); if (c >= 'A' && c <= 'Z' && !first && !keep && !asis) c = (char)(c + 32); first = c == ' ' || c == '.' || c == '/' || c == '+' || (c >= '0' && c <= '9');
        unsigned g = face_glyph(c); w += (c == ' ' ? (face == FACE_WORD ? 4 : 7) : FACE_OF[face].w[g] ? FACE_OF[face].w[g] : 0) + (c == ' ' || FACE_OF[face].w[g] ? FACE_OF[face].gap : 0); }
    return w;
}
/* align: 0 from x, 1 centred on x, 2 ending at x; y is the top of the line; returns the width */
static int face_text(const char *t, int x, int y, int face, uint32_t rgb, int align)
{
    int w = face_text_w(t, face), first = 1; uint16_t c565 = ink565(rgb);
    if (!face_fb) return w;
    x -= align == 1 ? w / 2 : align == 2 ? w : 0;
    int keep = 0, asis = face & FACE_ASIS; face &= 63;
    for (; *t; t++) {
        char c = *t; if (first) keep = face_caps(t); if (c >= 'A' && c <= 'Z' && !first && !keep && !asis) c = (char)(c + 32); first = c == ' ' || c == '.' || c == '/' || c == '+' || (c >= '0' && c <= '9');
        unsigned g = face_glyph(c), gw = FACE_OF[face].w[g];
        if (c == ' ') { x += (face == FACE_WORD ? 4 : 7) + FACE_OF[face].gap; continue; }
        if (!gw) continue;
        const uint32_t *rows = FACE_OF[face].rows + g * FACE_OF[face].height;
        for (unsigned r = 0; r < FACE_OF[face].height; r++) for (unsigned b = 0; b < gw; b++) if (rows[r] & (0x80000000u >> b)) {
            int px = x + (int)b, py = y + (int)r; if (px >= 0 && px < face_w && py >= 0 && py < face_h) face_fb[py * face_w + px] = c565; }
        x += (int)gw + FACE_OF[face].gap;
    }
    return w;
}
