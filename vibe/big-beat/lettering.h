/* SPDX-License-Identifier: GPL-3.0-only */
/* Will's lettering, at his size, never scaled: the letters of a name (ui/bb_name.inc) and the figures of the tempo
 * (ui/bb_bpm.inc), cut from his studies of 25 November. Drawn straight into the host's 480 x 320 RGB565 picture. */
#include "../../ui/bb_name.inc"
#include "../../ui/bb_bpm.inc"
static uint16_t ink565(uint32_t c) { return (uint16_t)((c >> 8 & 0xF800u) | (c >> 5 & 0x07E0u) | (c >> 3 & 0x001Fu)); }
static int name_glyph(char ch)
{
    if (ch >= 'A' && ch <= 'Z') return ch - 'A';
    if (ch >= 'a' && ch <= 'z') return 26 + ch - 'a';
    for (int i = 0; bb_name_extra[i]; i++) if (bb_name_extra[i] == ch) return 52 + i;
    return -1;
}
/* how wide a name stands, or -1 if it has a mark he did not draw */
static int name_width(const char *t)
{
    int w = 0;
    for (; *t; t++) { int g = name_glyph(*t); if (*t == ' ') w += BB_NAME_SPACE; else if (g < 0) return -1; else w += bb_name_w[g] + BB_NAME_GAP; }
    return w;
}
static void name_draw_at(uint16_t *fb,int width,int height, const char *t, int x, int y, uint32_t colour)
{
    uint16_t c = ink565(colour);
    for (; *t; t++) {
        int g = name_glyph(*t);
        if (g < 0) { x += BB_NAME_SPACE; continue; }
        unsigned stride = (bb_name_w[g] + 7u) / 8u;
        for (int r = 0; r < BB_NAME_H; r++) for (int b = 0; b < bb_name_w[g]; b++)
            if (bb_name_pixels[bb_name_at[g] + (unsigned)r * stride + (unsigned)b / 8u] & (0x80u >> (b & 7))) {
                int px = x + b, py = y + r;
                if (px >= 0 && px < width && py >= 0 && py < height) fb[py * width + px] = c;
            }
        x += bb_name_w[g] + BB_NAME_GAP;
    }
}
static void name_draw(uint16_t *fb,const char *s,int x,int y,uint32_t c){name_draw_at(fb,480,320,s,x,y,c);}
static int bpm_glyph(char ch) { return ch >= '0' && ch <= '9' ? ch - '0' : ch == 'B' ? 10 : ch == 'P' ? 11 : 12; }
static int bpm_width(const char *t) { int w = 0; for (; *t; t++) w += bb_bpm_w[bpm_glyph(*t)] + BB_BPM_GAP; return w; }
static void bpm_draw(uint16_t *fb, const char *t, int x, int y, uint32_t colour)
{
    uint16_t c = ink565(colour);
    for (; *t; t++) {
        int g = bpm_glyph(*t);
        for (int r = 0; r < BB_BPM_H; r++) for (int b = 0; b < bb_bpm_w[g]; b++)
            if (bb_bpm_rows[g][r][b >> 3] & (0x80u >> (b & 7))) {
                int px = x + b, py = y + r;
                if (px >= 0 && px < 480 && py >= 0 && py < 320) fb[py * 480 + px] = c;
            }
        x += bb_bpm_w[g] + BB_BPM_GAP;
    }
}
