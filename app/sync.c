/* SPDX-License-Identifier: MPL-2.0 */
/* MIDI clock. FOLLOW: another device's ticks (24 a beat, USB or the TRS jack) move the game's clock; its Start lines
 * the bars up, Stop pauses. SEND: the game's own ticks, Start and Stop go out over USB. The due-time queue emptied at
 * 10 kHz is FractalScope's way (app/contract.c). Included by app.c after the clock. */
enum { CK_OFF, CK_FOLLOW, CK_SEND };
#define T24_FRAME (24000000.0f / ENG_FS)
#define SQ 32u
static volatile uint32_t rd_f, rd_t;     /* the block being rendered: its first frame, and plat_ticks24 then */
static struct { uint32_t t; uint8_t m; } in_q[SQ], out_q[SQ];
static volatile uint32_t in_w, in_r, out_w, out_r;

static void sync_render(void)            /* the audio interrupt: MIDI in, each clock message with the frame it came at */
{
    uint32_t p; int port;
    rd_f = eng_now(); rd_t = plat_ticks24();
    while (plat_midi_in(&p, &port)) {
        uint32_t st = p >> 8 & 0xFFu, w = in_w;
        if ((st != 0xF8u && st != 0xFAu && st != 0xFBu && st != 0xFCu) || w - in_r >= SQ) continue;
        in_q[w % SQ].t = rd_f - (uint32_t)(int32_t)((float)(int32_t)(rd_t - plat_midi_in_t24()) / T24_FRAME);
        in_q[w % SQ].m = (uint8_t)st; in_w = w + 1u;
    }
}
void app_tick_fast(void)                 /* 10 kHz: a due clock message out */
{
    uint32_t r = out_r;
    if (r == out_w) return;
#ifndef PLAT_HOST                        /* (the simulator sends them as they are queued) */
    if ((int32_t)(plat_ticks24() - out_q[r % SQ].t) < 0) return;
#endif
    if (plat_midi_rt(0x0Fu | (uint32_t)out_q[r % SQ].m << 8)) out_r = r + 1u;
}
static struct { uint32_t f[25], n, ms; int32_t base, tk; uint8_t locked, start; } ck;
static int following(void) { return set.clock == CK_FOLLOW && ck.locked; }

static void sync_in(void)                /* main loop */
{
    while (in_r != in_w) {
        uint32_t f = in_q[in_r % SQ].t - LATE, m = in_q[in_r % SQ].m; int32_t s, err;
        in_r++;
        if (set.clock != CK_FOLLOW) continue;
        if (m == 0xFAu || m == 0xFBu) { if (ui.paused) go(); if (m == 0xFAu) ck.start = 1; continue; }
        if (m == 0xFCu) { if ((G.phase == PH_WAVE || G.jam) && !ui.paused && ui.page != PG_TITLE) go(); continue; }
        ck.ms = plat_ms(); s = clk_step(f);
        if (!ck.locked || ck.start) {    /* the first tick: from here on; after Start: a bar begins here */
            if (!ck.locked) ck.n = 0;
            ck.locked = 1; ck.tk = 0; ck.base = ck.start ? s / (16 * Q) * (16 * Q) : s;
            if (ck.start) s = ck.base;
            ck.start = 0;
        } else ck.tk++;
        ck.f[ck.n % 25u] = f; ck.n++;
        if (ck.n > 6u) { uint32_t k = ck.n - 1u > 24u ? 24u : ck.n - 1u; clk_len = (float)(f - ck.f[(ck.n - 1u - k) % 25u]) / (float)k * 6.0f; }
        if (ck.tk >= 96) { ck.tk -= 96; ck.base += 16 * Q; }
        err = s - (ck.base + ck.tk * Q / 6);
        clk_s = s - (err > Q || err < -Q ? err : err / 6); clk_f = f; clk_fr = 0.0f;
        if (ck.n % 24u == 0u) eng_tempo(ENG_FS * 15.0f / clk_len);
    }
    if (ck.locked && (set.clock != CK_FOLLOW || plat_ms() - ck.ms > 500u)) { ck.locked = 0; retime(); }   /* gone: our own tempo */
}
static void out_push(uint32_t frame, int m)
{
    uint32_t w = out_w, f, t;
    if (w - out_r >= SQ) return;
    do { f = rd_f; t = rd_t; } while (f != rd_f);
    out_q[w % SQ].t = t + (uint32_t)(int32_t)((float)(int32_t)(frame + LATE - f) * T24_FRAME); out_q[w % SQ].m = (uint8_t)m; out_w = w + 1u;
}
static void sync_out(void)
{
    static uint8_t on; static int32_t tk; uint32_t now = eng_now(), f;   /* on: 1 ticks, waiting for a bar; 2 started */
    if (set.clock != CK_SEND || ui.page == PG_TITLE || ui.paused) { if (on == 2) out_push(now, 0xFC); on = 0; return; }
    if (!on) { on = 1; tk = clk_step(now) * 6 / Q + 1; }
    while ((int32_t)((f = clk_frame(tk * Q / 6)) - now) < 2205) {
        if (on == 1 && tk % 96 == 0) { out_push(f, 0xFA); on = 2; }
        out_push(f, 0xF8); tk++;
    }
}
