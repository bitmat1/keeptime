/* SPDX-License-Identifier: MPL-2.0 */
/* Keep Time's rules (game.h). Floats are single precision and nothing here multiplies in 64 bits (fm1-base's rule). */
#include "game.h"

#define INF 0x7FFFFFFF

const type_t TYPES[NTYPE] = {          /* price, damage, engine, preset, note, pattern (bit 0 = step 1), job */
    {50, 7, 5, 0, 72, 0xF, "Cheap filler"},     {70, 10, 0, 0, 48, 0xF, "All-rounder"},
    {90, 14, 7, 2, 60, 0xA, "Breaks armour"},   {100, 11, 3, 0, 60, 0xD, "Double vs swarms"},
    {120, 18, 1, 0, 36, 0x5, "Heavy hitter"},    {150, 18, 4, 0, 60, 0x1, "Boosts neighbours"},
    {170, 14, 6, 0, 60, 0x5, "Weakens targets"},  {200, 30, 2, 0, 72, 0x4, "Ignores shields"},
};
const diff_t DIFFS[NDIFF] = {{"Normal", 160, 5, 320}, {"Easy", 100, 4, 320}, {"Hard", 210, 6, 320}};
static const struct { uint8_t n, ng, gap[NGAP]; int16_t hp; uint8_t trick, boss; const char *tip; } WAVES[10] = {
    {32, 1, {4}, 18, 0, 0, ""},                       {32, 1, {4}, 26, T_DODGE, 0, "half-dodges a shot"},
    {32, 1, {4}, 46, T_SHARE, 0, "shares damage"},   {48, 3, {4, 2, 2}, 62, 0, 0, "they gallop"},
    {20, 1, {8}, 44, T_ARMOUR, 0, "armoured"},       {64, 1, {2}, 100, T_SWARM, 0, "a swarm"},
    {42, 3, {3, 3, 2}, 110, T_HEAL, 0, "heals every bar"}, {32, 2, {6, 2}, 105, T_SHIELD, 0, "shielded"},
    {30, 5, {3, 3, 4, 2, 4}, 105, T_ARMOUR | T_SHIELD, 0, "armour and shield"},
    {44, 1, {4}, 85, T_MUTE, 8, "silences towers"}};
static const struct { uint8_t ng, gap[NGAP]; } RHYTHM[12] = {   /* the waves after the tenth */
    {1, {4}}, {3, {2, 2, 4}}, {3, {3, 3, 2}}, {2, {6, 2}}, {5, {3, 3, 4, 2, 4}}, {1, {2}}, {5, {4, 4, 2, 2, 4}}, {2, {5, 3}},
    {3, {2, 4, 2}}, {3, {3, 2, 3}}, {5, {4, 3, 3, 3, 3}}, {4, {8, 2, 2, 4}}};
static const uint8_t TOUGH[10] = {100, 100, 90, 100, 92, 110, 88, 88, 82, 72};   /* health against the curve, % */
const uint8_t PATH_XY[PATH_N][2] = {
    {0, 1}, {1, 1}, {2, 1}, {3, 1}, {4, 1}, {5, 1}, {6, 1}, {7, 1}, {8, 1}, {9, 1}, {10, 1}, {11, 1}, {11, 2},
    {11, 3}, {10, 3}, {9, 3}, {8, 3}, {7, 3}, {6, 3}, {5, 3}, {4, 3}, {3, 3}, {2, 3}, {1, 3}, {1, 4},
    {1, 5}, {2, 5}, {3, 5}, {4, 5}, {5, 5}, {6, 5}, {7, 5}, {8, 5}, {9, 5}, {10, 5}, {11, 5}, {11, 6},
    {11, 7}, {10, 7}, {9, 7}, {8, 7}, {7, 7}, {6, 7}, {5, 7}, {4, 7}, {3, 7}, {2, 7}, {1, 7}};
const uint8_t SLOT_XYP[NSLOT][3] = {
    {0,0,0}, {1,0,1}, {2,0,2}, {3,0,3}, {4,0,4}, {5,0,5}, {6,0,6}, {7,0,7},
    {8,0,8}, {9,0,9}, {10,0,10}, {11,0,11}, {0,2,0}, {1,2,23}, {2,2,22}, {3,2,21},
    {4,2,20}, {5,2,19}, {6,2,18}, {7,2,17}, {8,2,16}, {9,2,15}, {10,2,14}, {0,3,23},
    {0,4,24}, {2,4,26}, {3,4,27}, {4,4,28}, {5,4,29}, {6,4,30}, {7,4,31}, {8,4,32},
    {9,4,33}, {10,4,34}, {11,4,35}, {0,5,25}, {0,6,47}, {1,6,47}, {2,6,46}, {3,6,45},
    {4,6,44}, {5,6,43}, {6,6,42}, {7,6,41}, {8,6,40}, {9,6,39}, {10,6,38}, {0,8,47},
    {1,8,47}, {2,8,46}, {3,8,45}, {4,8,44}, {5,8,43}, {6,8,42}, {7,8,41}, {8,8,40},
    {9,8,39}, {10,8,38}, {11,8,37}};
static const uint8_t PAR0[NPR] = {60, 50, 75, 50, 0, 0, 50, 0, 30, 0, 0, 10, 15};

static mon_t mon[2][MAXMON];           /* a wave's monsters; the last wave's walk on as notes while the next one starts */
static uint8_t mon_at;

static uint8_t sub_now;                /* the hit being fired, for its events */
static void ev(int type, int32_t step, int slot, int note, const game_t *g, const stream_t *s, int32_t k)
{
    gev_t e;
    e.type = (uint8_t)type; e.slot = (uint8_t)slot; e.note = (uint8_t)note; e.step = step;
    e.k = (int16_t)k; e.si = (int16_t)(s ? s - g->s : -1); e.sub = sub_now;
    game_event(&e);
}
static int32_t iabs(int32_t a) { return a < 0 ? -a : a; }

wave_t game_wave(int32_t w, int diff)
{
    int i = (int)(w % 10), k; int32_t c = w / 10, a = w - 9; wave_t o; const uint8_t *g = WAVES[i].gap;
    o.type = (uint8_t)i; o.trick = WAVES[i].trick; o.boss = WAVES[i].boss; o.tip = WAVES[i].tip; o.ng = WAVES[i].ng; o.n = WAVES[i].n;
    o.shields = (uint8_t)(2 + (c > 200 ? 200 : c)); o.hp = WAVES[i].hp;
    if (c && !o.boss) { k = (int)((i * 5 + c * 3 + 1) % 12); g = RHYTHM[k].gap; o.ng = RHYTHM[k].ng; }
    for (o.tot = 0, k = 0; k < NGAP; k++) { o.gap[k] = k < o.ng ? g[k] : 0; o.tot = (uint8_t)(o.tot + o.gap[k]); }
    if (c) {
        if (!o.boss) { k = 128 * o.ng / o.tot; o.n = (uint8_t)(k > 60 ? 60 : k); }
        k = a > 1000 ? 1000 : (int)a; o.hp = (260 + 52 * k) * (128 + 3 * k) / 200 * TOUGH[i] / 100;   /* (fits 32 bits) */
    }
    /* a wave won whole pays for about two towers: 236 coins at first, 400 (two of the dearest) in the end. Two thirds of
     * it comes with the kills */
    a = w > 40 ? 400 : 236 + 6 * w; if (a > 400) a = 400;
    k = o.n - (o.boss ? FILL : 0); o.pay = (a * 13 + k * 10) / (k * 20); o.bonus = a - o.pay * k;
    o.hp = o.hp * (100 + (DIFFS[diff].hp - 100) * (w < 5 ? w : 5) / 5) / 100;   /* the difficulty comes in over the first six waves */ if (o.hp < 1) o.hp = 1;
    return o;
}
static void lay(stream_t *s, const wave_t *w)   /* a wave's rhythm into a line */
{
    int k, at = 0;
    for (k = 0; k < NGAP; k++) { s->gap[k] = w->gap[k]; s->pre[k] = (uint8_t)at; at += w->gap[k]; }
    s->ng = w->ng; s->tot = w->tot;
}
int32_t spawn_q(const stream_t *s, int32_t k) { int32_t c = k / s->ng; return (c * s->tot + s->pre[k - c * s->ng]) * Q; }
int32_t first_at(const stream_t *s, int32_t d) { int32_t k = d > 0 ? d / (s->tot * Q) * s->ng : 0; while (spawn_q(s, k) < d) k++; return k; }
/* sequencer step j of a line of marchers: when it comes (Q8 after the first marcher), and how many a line of n holds */
static int32_t seq_time(const stream_t *s, const tower_t *t, int32_t j)
{
    int32_t h = j >> 1;
    return t->speed == SP_HALF ? spawn_q(s, j * 2) : t->speed == SP_ONE ? spawn_q(s, j) : j & 1 ? (spawn_q(s, h) + spawn_q(s, h + 1)) / 2 : spawn_q(s, h);
}
static int32_t seq_n(int32_t n, const tower_t *t) { return n == INF ? n : ((n << t->speed) + 1) >> 1; }
int32_t seq_at(const stream_t *s, const tower_t *t, int32_t d)
{
    int32_t j;
    if (d < 0) return -1;
    j = ((first_at(s, d) << t->speed) >> 1) - 2; if (j < 0) j = 0;
    while (seq_time(s, t, j + 1) <= d) j++;
    return j;
}
static int32_t hit_gap(const stream_t *s, const tower_t *t, int32_t j, int h)   /* a step's quick hits: this far apart */
{
    int32_t g = (seq_time(s, t, j + 1) - seq_time(s, t, j)) / h;
    return g > Q / 2 ? Q / 2 : g;
}

static stream_t *stream_new(game_t *g)
{
    int i, best = 0;
    for (i = 0; i < NSTREAM; i++)
        if (!g->s[i].used) { best = i; break; }
        else if (g->s[i].start < g->s[best].start) best = i;
    {
        stream_t *s = &g->s[best];
        for (i = 0; i < NSLOT; i++) { s->next[i] = -1; s->sub[i] = 0; }
        s->used = 1; s->ghost = s->done = s->type = s->trick = 0; s->wave = s->pay = 0; s->arrive = s->heal = 0; s->m = 0; s->head = -1; s->solo = -1;
        return s;
    }
}
void game_ghosts(game_t *g, int32_t start)
{
    wave_t w = game_wave(g->wave, g->diff);
    stream_t *s = stream_new(g);
    s->start = start; lay(s, &w); s->count = INF; s->ghost = 1;
}
void game_new(game_t *g, int32_t step, int diff)
{
    uint8_t *b = (uint8_t *)g;
    uint32_t i;
    for (i = 0; i < sizeof *g; i++) b[i] = 0;
    g->diff = diff; g->rng = 1; g->coins = DIFFS[diff].coins; g->hearts = HEARTS; g->step = step;
    for (i = 0; i < NSLOT; i++) { g->quiet[i] = -INF; g->lastman[i] = -INF / 2; }
}
int type_of(int engine) { int i; for (i = 0; i < NTYPE - 1 && TYPES[i].engine != engine; i++) {} return i; }
int game_towers(const game_t *g) { int i, n = 0; for (i = 0; i < NSLOT; i++) n += g->t[i].on; return n; }

static int spend(game_t *g, int32_t price)   /* a jam is free */
{
    if (g->jam) return 1;
    if (g->coins < price) return 0;
    g->coins -= price; return 1;
}
int game_place(game_t *g, int slot, int type, int note, int free_)
{
    const type_t *T = &TYPES[type];
    tower_t *t = &g->t[slot];
    int i;
    if (t->on || g->phase != PH_BUILD || (!free_ && !spend(g, T->price))) return 0;
    t->on = 1; t->type = (uint8_t)type; t->level = 1; t->engine = T->engine; t->preset = T->preset;
    t->note = (uint8_t)(note ? note : T->note); t->len = 4; t->arp = 0; t->speed = SP_ONE; t->fast = t->off = 0;
    for (i = 0; i < MAXPAT / 4; i++) t->hits[i] = 0;
    for (i = 0; i < NPR; i++) t->p[i] = PAR0[i];
    for (i = 0; i < MAXPAT; i++) t->pat[i] = (T->pat >> (i & 3)) & 1 ? t->note : 0;
    g->mute[slot] = 0; g->quiet[slot] = -INF; g->lastman[slot] = -INF / 2;
    for (i = 0; i < NSTREAM; i++) { g->s[i].next[slot] = -1; g->s[i].sub[slot] = 0; }
    return 1;
}
int game_upgrade(game_t *g, int slot)
{
    tower_t *t = &g->t[slot];
    if (g->phase != PH_BUILD || t->level >= MAXLV || !spend(g, TYPES[t->type].price)) return 0;
    t->level++;
    return 1;
}
int game_sell_value(const game_t *g, int slot) { return TYPES[g->t[slot].type].price * (g->t[slot].level + g->t[slot].fast) * 7 / 10; }
int game_sell(game_t *g, int slot)
{
    if (g->phase != PH_BUILD || !g->t[slot].on) return 0;
    if (!g->jam) g->coins += game_sell_value(g, slot);
    g->t[slot].on = 0;
    return 1;
}
int game_move(game_t *g, int from, int to)
{
    int i;
    if (g->phase != PH_BUILD || g->t[to].on || !g->t[from].on) return 0;
    g->t[to] = g->t[from]; g->t[from].on = 0; g->mute[to] = 0; g->quiet[to] = -INF;
    for (i = 0; i < NSTREAM; i++) { g->s[i].next[to] = -1; g->s[i].sub[to] = 0; }
    return 1;
}
void pat_set_hits(tower_t *t, int i, int h) { t->hits[i >> 2] = (uint8_t)((t->hits[i >> 2] & ~(3 << (i & 3) * 2)) | (h - 1) << (i & 3) * 2); }
void pat_len(tower_t *t, int len)
{
    int i, old = t->len;
    for (i = old; i < MAXPAT; i++) { t->pat[i] = t->pat[i % old]; pat_set_hits(t, i, pat_hits(t, i % old)); }
    t->len = (uint8_t)len;
}
void pat_every(tower_t *t, int n, int off)
{
    int i;
    for (i = 0; i < MAXPAT; i++) t->pat[i] = i % n == off % n ? t->note : 0;
}
int pat_charge(const tower_t *t, int32_t k)
{
    int r = 1, L = t->len, at = (int)(k % L), c;   /* r: steps since the note before */
    while (r < 14 && r < L && !t->pat[(at - r + L) % L]) r++;
    c = 2 + (r * 4 >> t->speed);       /* (counted in monsters, so the same rhythm hits alike at any speed) */
    return c < 4 ? 4 : c > 16 ? 16 : c;
}
int game_speed(game_t *g, int slot, int sp)
{
    int i;
    if (sp == SP_TWO && !g->t[slot].fast) return 0;
    g->t[slot].speed = (uint8_t)sp;
    for (i = 0; i < NSTREAM; i++) { g->s[i].next[slot] = -1; g->s[i].sub[slot] = 0; }
    return 1;
}
int game_fast(game_t *g, int slot)
{
    tower_t *t = &g->t[slot];
    if (g->phase != PH_BUILD || !t->on || t->fast || !spend(g, fast_cost(t))) return 0;
    t->fast = 1;
    return game_speed(g, slot, SP_TWO);
}
float game_damage(const game_t *g, int slot, int32_t k)
{
    const tower_t *t = &g->t[slot];
    float d = (float)(TYPES[t->type].dmg * t->level);
    int i;
    if (k >= 0) d *= 0.25f * (float)pat_charge(t, k);
    for (i = 0; i < NSLOT; i++)        /* a choir close by: a quarter more, once */
        if (i != slot && g->t[i].on && g->t[i].type == 5 && !g->mute[i] && !g->t[i].off &&
            iabs(SLOT_XYP[i][0] - SLOT_XYP[slot][0]) <= 2 && iabs(SLOT_XYP[i][1] - SLOT_XYP[slot][1]) <= 2) {
            d *= 1.25f;
            break;
        }
    return d;
}
stream_t *game_fighting(game_t *g)
{
    int i;
    for (i = 0; i < NSTREAM; i++)
        if (g->s[i].used && g->s[i].m && !g->s[i].done) return &g->s[i];
    return 0;
}
static int32_t bar_up(int32_t s) { int32_t b = 16 * Q; return (s + b - 1) / b * b; }   /* (s >= 0) */

int game_start(game_t *g)
{
    wave_t w;
    stream_t *old = 0, *s;
    int32_t st;
    int i, k;
    if (g->phase != PH_BUILD || g->jam) return 0;
    w = game_wave(g->wave, g->diff);
    for (i = 0; i < NSTREAM; i++)
        if (g->s[i].used && g->s[i].ghost && g->s[i].count == INF) old = &g->s[i];
    st = bar_up(g->step + Q);
    if (old) {
        if (old->start > st) st = old->start;
        old->count = first_at(old, st - old->start);
        if (old->count <= 0) old->used = 0;
    }
    mon_at ^= 1u;
    s = stream_new(g);
    s->start = st; lay(s, &w); s->count = w.n; s->wave = (int16_t)g->wave; s->type = w.type; s->trick = w.trick; s->pay = (int16_t)w.pay;
    if (w.boss) { s->head = (int8_t)(w.n - w.boss); s->solo = 0; }
    s->m = mon[mon_at];
    for (k = 0; k < w.n; k++) {
        mon_t *m = &s->m[k];
        int seg = w.boss && k >= w.n - w.boss, gone = w.boss && !seg && k >= w.n - w.boss - FILL;
        m->max = m->hp = (float)((w.hp * (seg ? 5 : 4) + 2) / 4);
        m->alive = !gone; m->in = m->fog = 0; m->armour = (w.trick & T_ARMOUR) != 0; m->shield = w.trick & T_SHIELD ? w.shields : 0;
        m->dodge = (w.trick & T_DODGE) != 0; m->mute = (w.trick & T_MUTE) && !seg && k % 4 == 0; m->seg = (uint8_t)seg;
        m->die = m->hit = -INF;
    }
    game_ghosts(g, bar_up(st + spawn_q(s, w.n)));
    g->phase = PH_WAVE;
    return 1;
}

static int near(stream_t *s, int32_t p, int32_t step, int32_t reach, int32_t *out, int max)   /* the closest living ones */
{
    int n = 0, i;
    int32_t k, d[3];
    for (k = 0; k < s->count; k++) {
        int32_t q, a;
        if (!s->m[k].alive) continue;
        q = pos_q(s, k, step);
        if (q < 0 || q >= PATH_N * Q || (a = iabs(q - p)) > reach) continue;
        for (i = n; i > 0 && a < d[i - 1]; i--)
            if (i < max) { d[i] = d[i - 1]; out[i] = out[i - 1]; }
        if (i < max) { d[i] = a; out[i] = k; if (n < max) n++; }
    }
    return n;
}
static void fell(game_t *g, stream_t *s, int slot, int32_t k, int32_t step)
{
    s->m[k].alive = 0; s->m[k].die = step; g->kills++; g->coins += s->pay;
    ev(EV_KILL, step, slot, 0, g, s, k);
}
static float hurt(game_t *g, stream_t *s, int slot, int32_t k, float d, int32_t step)   /* what is left over */
{
    mon_t *m = &s->m[k];
    const tower_t *t = &g->t[slot];
    int trick = s->trick;
    float left;
    if (m->dodge) { m->dodge = 0; d *= 0.4f; ev(EV_MISS, step, slot, 0, g, s, k); }
    if (m->shield && t->type != 7) { m->shield--; m->hit = step; ev(EV_CLINK, step, slot, 0, g, s, k); return 0.0f; }
    if (m->armour) { if (t->type == 2) m->armour = 0; else d *= 0.6f; }
    if (t->type == 3 && (trick & T_SWARM)) d *= 2.0f;
    if (m->fog) d *= 1.2f;
    if (t->type == 6) m->fog = 1;
    if ((trick & T_SHARE) && k + 1 < s->count) {
        mon_t *b = &s->m[k + 1];
        if (b->alive && b->hp > d * 0.5f) { b->hp -= d * 0.3f; d *= 0.7f; }
    }
    left = d > m->hp ? d - m->hp : 0.0f;
    m->hp -= d; m->hit = step;
    if (m->hp <= 0.01f) {
        fell(g, s, slot, k, step);
    } else if (m->mute && !g->mute[slot]) {
        m->mute = 0; g->mute[slot] = 2;
        ev(EV_MUTE, step, slot, 0, g, s, k);
    }
    return left;
}
static void settle(game_t *g, int32_t step)
{
    stream_t *s = game_fighting(g);
    int32_t k;
    int i;
    if (!s || g->phase != PH_WAVE) return;
    if (g->hearts <= 0) { s->done = 1; g->solo.state = 0; g->phase = PH_OVER; ev(EV_OVER, step, 0, 0, g, 0, 0); return; }
    for (k = 0; k < s->count; k++)
        if (s->m[k].alive) return;
    s->done = 1; g->solo.state = 0;
    for (i = 0; i < NSLOT; i++) g->mute[i] = 0;
    k = game_wave(g->wave, g->diff).bonus;
    g->coins += k; g->wave++; g->phase = PH_BUILD;
    for (i = 0; i < NSTREAM; i++)
        if (g->s[i].used && g->s[i].count == INF && g->s[i].start > step) { wave_t w = game_wave(g->wave, g->diff); lay(&g->s[i], &w); }
    ev(g->wave % 10 ? EV_CLEAR : EV_WIN, step, 0, 0, g, 0, k);
}

/* ------------------------------------------------------------- boss solos --- */
/* Twice the boss plays a phrase, two steps a note, then waits. Playing it back in order on a tower within ten
 * squares of the boss takes half of every segment's health. */
static int solo_len(const game_t *g, const stream_t *s) { int n = DIFFS[g->diff].solo + s->wave / 10; return n > MAXSOLO ? MAXSOLO : n; }
static int32_t solo_time(const game_t *g, const stream_t *s)
{
    int32_t L = solo_len(g, s), r = s->solo / (L + 2), i = s->solo % (L + 2);
    return r > 1 ? INF : s->start + spawn_q(s, s->head) + (-8 + r * 40 + (i < L ? i * 2 : i == L ? L * 2 : 39)) * Q;
}
static uint32_t rnd_(game_t *g, uint32_t n) { g->rng = g->rng * 1103515245u + 12345u; return (g->rng >> 16) % n; }
static void solo_cue(game_t *g, stream_t *s, int32_t e, int32_t step)
{
    int L = solo_len(g, s), i = (int)(e % (L + 2)), k, live = 0;
    for (k = s->head; k < s->count; k++) live |= s->m[k].alive;
    if (s->done || !live) { g->solo.state = 0; return; }
    if (i == 0) {
        g->solo.state = 1; g->solo.len = (uint8_t)L; g->solo.at = 0;
        for (k = 0; k < L; k++) { uint32_t d = rnd_(g, 6); if (k && d == g->solo.notes[k - 1]) d = (d + 1u) % 6u; g->solo.notes[k] = (uint8_t)d; }
    }
    if (!g->solo.state) return;
    if (i < L) ev(EV_SOLO, step, 0, g->solo.notes[i], g, s, i);
    else if (i == L) { g->solo.state = 2; ev(EV_SOLO_GO, step, 0, 0, g, s, 0); }
    else { g->solo.state = 0; ev(EV_SOLO_END, step, 0, 0, g, s, 0); }
}
int game_reach(game_t *g, int slot, int32_t step)
{
    stream_t *s = game_fighting(g); int32_t k;
    if (!s || s->head < 0) return 0;
    for (k = s->head; k < s->count; k++) {
        int32_t q = pos_q(s, k, step);
        if (s->m[k].alive && q >= 0 && q <= PATH_N * Q && iabs(q - SLOT_XYP[slot][2] * Q) <= 10 * Q) return 1;
    }
    return 0;
}
int game_answer(game_t *g, int slot, int32_t step, int right)
{
    stream_t *s = game_fighting(g); int32_t k;
    if (g->solo.state != 2 || !s) return AN_NONE;
    if (!game_reach(g, slot, step)) return AN_FAR;
    if (!right) { g->solo.at = 0; return AN_WRONG; }
    if (++g->solo.at < g->solo.len) return AN_RIGHT;
    g->solo.state = 0; g->coins += 40; ev(EV_SOLO_WIN, step, slot, 0, g, s, 0);
    for (k = s->head; k < s->count; k++) {
        mon_t *m = &s->m[k];
        if (m->alive) { m->hp -= m->max * 0.5f; m->hit = step; if (m->hp <= 0.01f) fell(g, s, slot, k, step); }
    }
    settle(g, step);
    return AN_WON;
}
static int arp_note(const tower_t *t, int32_t k)
{
    static const uint8_t CH[4] = {0, 4, 7, 12};
    int n = t->pat[k % t->len];
    return t->arp == 1 ? n + (k & 1 ? 12 : 0) : t->arp == 2 ? n + CH[k & 3] : n;
}
static void fire(game_t *g, int slot, stream_t *s, int32_t k, int32_t step)
{
    tower_t *t = &g->t[slot];
    int32_t tg[3], p = SLOT_XYP[slot][2] * Q;
    int n, i, note;
    float left;
    if (t->off || !t->pat[k % t->len] || g->quiet[slot] > step) return;
    note = arp_note(t, k);
    i = (int)(k * 2 >> t->speed);      /* the marcher passing (to draw the shot) */
    if (g->mute[slot]) { ev(EV_MUTED, step, slot, note, g, s, i); return; }
    if (s->ghost || !(n = near(s, p, step, 4 * Q + 26, tg, 3))) { ev(EV_GHOST, step, slot, note, g, s, i); return; }
    g->shots++;
    ev(EV_SHOT, step, slot, note, g, s, tg[0]);
    left = game_damage(g, slot, k) / (float)pat_hits(t, (int)(k % t->len));   /* (a step's hits share its damage) */
    for (i = 0; i < n && left > 0.5f; i++) left = hurt(g, s, slot, tg[i], left, step);
}
int game_manual(game_t *g, int slot, int32_t step, int in_time)
{
    stream_t *s;
    int32_t tg[3];
    g->quiet[slot] = step + 4 * Q;
    if (g->mute[slot]) {
        g->mute[slot]--;
        ev(g->mute[slot] ? EV_WAKING : EV_WAKE, step, slot, 0, g, 0, 0);
        return g->mute[slot] ? 0 : 2;
    }
    s = game_fighting(g);
    if (!s || step - g->lastman[slot] < 230) return 0;
    if (!near(s, SLOT_XYP[slot][2] * Q, step, 2 * Q + 154, tg, 1)) return 0;
    g->lastman[slot] = step;
    ev(EV_MANUAL, step, slot, in_time, g, s, tg[0]);
    hurt(g, s, slot, tg[0], game_damage(g, slot, -1) * (in_time ? 0.5f : 0.25f), step);
    settle(g, step);
    return 1;
}
static int32_t due[NSTREAM][NSLOT];
static int32_t due_at(const game_t *g, int i, int j)
{
    const stream_t *s = &g->s[i]; const tower_t *t = &g->t[j]; int32_t k = s->next[j], e;
    if (!s->used || !t->on || k < 0 || k >= seq_n(s->count, t)) return INF;
    e = s->start + SLOT_XYP[j][2] * Q + seq_time(s, t, k);
    if (s->sub[j]) e += s->sub[j] * hit_gap(s, t, k, t->pat[k % t->len] ? pat_hits(t, (int)(k % t->len)) : 1);
    return e;
}
void game_advance(game_t *g, int32_t to)
{
    int32_t from = g->step;
    int i, j;
    if (to <= from) return;
    for (i = 0; i < NSTREAM; i++) {
        stream_t *s = &g->s[i];
        if (!s->used) continue;
        for (j = 0; j < NSLOT; j++) {
            int32_t base = s->start + SLOT_XYP[j][2] * Q, k, n;
            if (!g->t[j].on) { s->next[j] = -1; continue; }
            if (s->next[j] >= 0) continue;
            n = seq_n(s->count, &g->t[j]); k = from >= base ? seq_at(s, &g->t[j], from - base) : 0;
            while (k < n && base + seq_time(s, &g->t[j], k) <= from) k++;
            s->next[j] = k; s->sub[j] = 0;
        }
        if (s->m && !s->done && (s->trick & T_HEAL) && to > s->start) {
            int32_t b = (to - s->start) / (16 * Q), k;
            if (b > s->heal) {
                s->heal = b;
                for (k = 0; k < s->count; k++)
                    if (s->m[k].alive) { mon_t *m = &s->m[k]; m->hp += m->max * 0.06f; if (m->hp > m->max) m->hp = m->max; }
            }
        }
    }
    /* each tower's next shot in each line, worked out once and again only when it has fired */
    for (i = 0; i < NSTREAM; i++) for (j = 0; j < NSLOT; j++) due[i][j] = due_at(g, i, j);
    for (;;) {                         /* the earliest thing left before `to`, again and again: towers, arrivals, cues */
        int32_t best = INF, t, k;
        int bi = -1, bj = 0;
        for (i = 0; i < NSTREAM; i++) {
            stream_t *s = &g->s[i];
            if (!s->used) continue;
            for (j = 0; j < NSLOT; j++) if (due[i][j] <= to && due[i][j] < best) { best = due[i][j]; bi = i; bj = j; }
            if (s->m && s->arrive < s->count && (t = s->start + spawn_q(s, s->arrive) + PATH_N * Q) <= to && t < best) { best = t; bi = i; bj = NSLOT; }
            if (s->solo >= 0 && (t = solo_time(g, s)) <= to && t < best) { best = t; bi = i; bj = NSLOT + 1; }
        }
        if (bi < 0) break;
        if (bj < NSLOT) {
            stream_t *s = &g->s[bi]; tower_t *T = &g->t[bj]; int sub = s->sub[bj];
            k = s->next[bj];
            if (sub + 1 < (T->pat[k % T->len] ? pat_hits(T, (int)(k % T->len)) : 1)) s->sub[bj]++; else { s->sub[bj] = 0; s->next[bj]++; }
            sub_now = (uint8_t)sub; fire(g, bj, s, k, best); sub_now = 0;
            due[bi][bj] = due_at(g, bi, bj);
        } else if (bj == NSLOT) {
            stream_t *s = &g->s[bi];
            mon_t *m = &s->m[k = s->arrive++];
            if (m->alive && !s->done) { m->alive = 0; m->in = 1; m->die = best; g->hearts--; ev(EV_LEAK, best, 0, 0, g, s, k); }
        } else { k = g->s[bi].solo++; solo_cue(g, &g->s[bi], k, best); }
        settle(g, best);
    }
    g->step = to;
    for (i = 0; i < NSTREAM; i++)
        if (g->s[i].used && g->s[i].count != INF && g->s[i].start + spawn_q(&g->s[i], g->s[i].count) + (PATH_N + 2) * Q <= to) g->s[i].used = 0;
}
