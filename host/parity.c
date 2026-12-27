/* SPDX-License-Identifier: MPL-2.0 */
/* The C rules against web/core.js (host/parity.js): the same players, the same results. Prints one line a wave. */
#include <stdio.h>
#include "../app/game.c"
void game_event(const gev_t *e) { (void)e; }
static uint32_t R;
static uint32_t rnd(uint32_t n) { R = R * 1103515245u + 12345u; return (R >> 16) % n; }
int main(void)
{
    static game_t g; const int CHEAT = 900;
    int seed, i, w;
    for (seed = 1; seed <= 40; seed++) {
        R = (uint32_t)seed * 7919u;
        game_new(&g, 0, seed % 3); game_ghosts(&g, 0);
        for (w = 0; g.phase == PH_BUILD && w < 24; w++) {
            int n = 0;
            for (i = 0; i < 90; i++) {
                int s = (int)rnd(59), ty = (int)rnd(8), a = (int)rnd(4), b = (int)rnd(4);
                if (g.t[s].on) { if (a == 0 && g.coins > 140) game_upgrade(&g, s); }
                else if (g.coins > 60 + TYPES[ty].price && game_place(&g, s, ty, 0, 0)) { if (a == 1) { pat_len(&g.t[s], 16); pat_every(&g.t[s], 1 + b, b); } if (a == 2) pat_len(&g.t[s], 8); if (b == 1) game_speed(&g, s, SP_HALF); if (b == 2) game_fast(&g, s); if (b == 3) { pat_set_hits(&g.t[s], 0, 4); pat_set_hits(&g.t[s], 2, 2); } if (ty == 7 && a == 3) g.t[s].off = 1; }
            }
            game_start(&g); g.coins += CHEAT;
            while (g.phase == PH_WAVE && n++ < 9000) {
                game_advance(&g, g.step + Q / 2);
                if (n % 2 == 0) { int s = (int)rnd(59), t = (int)rnd(2); if (g.t[s].on) { game_manual(&g, s, g.step, t); game_answer(&g, s, g.step, rnd(9) > 0); } }
            }
            printf("%d %d %d %d %d %d\n", seed, w, (int)g.phase, (int)g.coins, (int)g.hearts, (int)g.kills);
        }
    }
    return 0;
}
