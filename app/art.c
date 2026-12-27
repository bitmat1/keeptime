/* SPDX-License-Identifier: MPL-2.0 */
/* Sprites and maps on fm1-base's canvas (gfx.c: byte-swapped RGB565). art_data.h says how they are packed. */
typedef struct { const uint8_t *d; uint8_t w, h; int8_t x, y; uint8_t pal; } spr_t;
typedef struct {
    const char *name, *home, *boss, *tower[8], *mon[10];
    uint16_t ink, panel, line, hot, col[8], mcol[10];
} theme_t;
#include "art_data.h"

static uint16_t bg[240 * 180] PLAT_POOL;   /* the map, unpacked */

static inline uint16_t mix16(uint16_t under, uint16_t over, uint32_t a)   /* both byte-swapped; a 0..16 */
{
    uint32_t u = swap16(under), o = swap16(over), rb, gg;
    rb = ((u & 0xF81Fu) * (16u - a) + (o & 0xF81Fu) * a) >> 4 & 0xF81Fu;
    gg = ((u & 0x07E0u) * (16u - a) + (o & 0x07E0u) * a) >> 4 & 0x07E0u;
    return swap16(rb | gg);
}
/* a sprite with its anchor at x, y. pal: 0 = its own colours; else 16 (byte-swapped). fade 0..16 */
static void spr(int32_t x, int32_t y, int i, const uint16_t *p, int flip, uint32_t fade)
{
    const spr_t *s = &SPR[i];
    const uint8_t *d = s->d;
    uint32_t n = (uint32_t)s->w * s->h, k = 0, cx = 0;
    int32_t x0 = flip ? x - s->x - s->w : x + s->x, py = y + s->y;
    if (!p) p = SPR_PAL[s->pal];
    while (k < n) {
        uint32_t b = *d++;
        if (b < 16u) {
            k += b + 1u; cx += b + 1u;
            while (cx >= s->w) { cx -= s->w; py++; }
            continue;
        }
        {
            int32_t px = flip ? x0 + s->w - 1 - (int32_t)cx : x0 + (int32_t)cx;
            if ((uint32_t)px < 240u && py >= cv_y0 && py < cv_y1) {
                uint16_t *q = &cv_px[py * 240 + px];
                uint32_t a = ((b >> 4) + 1u) * fade >> 4;
                *q = a >= 16u ? p[b & 15u] : mix16(*q, p[b & 15u], a);
            }
        }
        k++;
        if (++cx >= s->w) { cx = 0; py++; }
    }
}
static void spr_tint(int32_t x, int32_t y, int i, uint16_t c, uint32_t fade)
{
    uint16_t p[16]; int k;
    for (k = 0; k < 16; k++) p[k] = swap16(c);
    spr(x, y, i, p, 0, fade);
}
static void map_load(int t)
{
    const uint8_t *d = MAP[t]; const uint16_t *p = MAP_PAL[t];
    uint32_t i = 0, n, b;
    while (i < 240u * 180u) {
        b = *d++;
        if (b < 128u) { uint16_t c = p[*d++]; for (n = b + 1u; n; n--) bg[i++] = c; }
        else if (b < 192u) for (n = (b & 63u) + 1u; n; n--, i++) bg[i] = bg[i - 240u];
        else for (n = (b & 63u) + 1u; n; n--) bg[i++] = p[*d++];
    }
}
static void map_draw(void)
{
    uint32_t i; uint32_t *a = (uint32_t *)(void *)&cv_px[240 * 20]; const uint32_t *b = (const uint32_t *)(const void *)bg;
    for (i = 0; i < 240u * 90u; i++) a[i] = b[i];
}
static void veil(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c, uint32_t a)   /* a wash of colour */
{
    int32_t i, j; uint16_t s = swap16(c);
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    for (j = y; j < y + h && j < 240; j++)
        for (i = x; i < x + w && i < 240; i++) cv_px[j * 240 + i] = mix16(cv_px[j * 240 + i], s, a);
}
static void rbox(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)   /* filled, corners taken off */
{
    cv_rect(x + 2, y, w - 4, 1, c); cv_rect(x + 1, y + 1, w - 2, 1, c); cv_rect(x, y + 2, w, h - 4, c);
    cv_rect(x + 1, y + h - 2, w - 2, 1, c); cv_rect(x + 2, y + h - 1, w - 4, 1, c);
}
static void ring(int32_t x, int32_t y, int32_t w, int32_t h, int32_t t, uint16_t c)
{
    cv_rect(x + 2, y, w - 4, t, c); cv_rect(x + 2, y + h - t, w - 4, t, c);
    cv_rect(x, y + 2, t, h - 4, c); cv_rect(x + w - t, y + 2, t, h - 4, c);
    cv_rect(x + 1, y + 1, 2, 2, c); cv_rect(x + w - 3, y + 1, 2, 2, c); cv_rect(x + 1, y + h - 3, 2, 2, c); cv_rect(x + w - 3, y + h - 3, 2, 2, c);
}
static void disc(int32_t x, int32_t y, int32_t r, uint16_t c, uint32_t a)
{
    int32_t i, j;
    for (j = -r; j <= r; j++) for (i = -r; i <= r; i++)
        if (i * i + j * j <= r * r + r / 2 && (uint32_t)(x + i) < 240u && y + j >= cv_y0 && y + j < cv_y1) {
            uint16_t *q = &cv_px[(y + j) * 240 + x + i]; *q = mix16(*q, swap16(c), a);
        }
}
/* the rows that differ from the last frame's, by a hash each, sent in as few pieces as they make */
static uint32_t row_h[240];
static void send_rows(void)
{
    uint32_t y, i, from = 240;
    for (y = 0; y <= 240u; y++) {
        int diff = 0;
        if (y < 240u) {
            const uint32_t *p = (const uint32_t *)(const void *)&cv_px[y * 240u];
            uint32_t h = 2166136261u;
            for (i = 0; i < 120u; i++) h = (h ^ p[i]) * 16777619u, h ^= h >> 15;
            diff = h != row_h[y]; row_h[y] = h;
        }
        if (diff && from == 240u) from = y;
        if (!diff && from < 240u) { lcd_blit(0, from, 240, y - from, &cv_px[from * 240u]); from = 240; }
    }
}
