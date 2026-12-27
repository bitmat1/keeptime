/* SPDX-License-Identifier: MPL-2.0 */
/* Keep Time's app: the clock, the controls, the screens. A unity build: fm1-base includes this after the platform, so
 * gfx.c's canvas and announce.c are in scope. The rules are game.c, the sound dsp/engine.c, the pictures art.c. */
#include "dsp/fmath.h"
#include "dsp/engine.h"
#include "game.c"
#include "art.c"

enum { PG_TITLE, PG_HOME, PG_SHOP, PG_EDIT, PG_SEQ, PG_ENV, PG_LFO, PG_FX, PG_GLO, PG_BANK };
static const char *const NN[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
static const struct { const char *n; uint16_t m; } SCALE[6] = {
    {"MINOR PENTA", 0x4A9}, {"MINOR", 0x5AD}, {"MAJOR", 0xAB5}, {"DORIAN", 0x6AD}, {"PHRYGIAN", 0x5AB}, {"ALL NOTES", 0xFFF}};
static const uint8_t WK[16] = PLAT_WHITE_KEYS;
static const uint8_t LENS[4] = {4, 8, 16, 32};
static const char *const SPN[3] = {"HALF", "NORMAL", "DOUBLE"};

static int16_t dly_mem[ENG_DLY_N] PLAT_POOL;
static int16_t rv_mem[ENG_RV_N] PLAT_POOL;
static float str_mem_[ENG_NV * ENG_STR_N] PLAT_POOL;

#define SET_MAGIC 0x3154544Bu            /* "KTT1" */
#define GAME_MAGIC 0x3347544Bu           /* "KTG3" */
#define GAME_MAGIC2 0x3247544Bu          /* "KTG2": 0.2 and 0.3's, 24 squares, towers of 55 bytes */
#define GAME_MAGIC1 0x3147544Bu          /* "KTG1": 0.1's, towers of 53 */
#define NSONG 20
static struct { uint32_t magic; uint8_t theme, key, scale, hits; int16_t tempo; uint8_t diff, clock; } set;
typedef struct {                         /* a game and its tune: the saved game, a song in the bank, a wave's start */
    uint32_t magic; int32_t coins, hearts, wave, kills;
    int16_t tempo; uint8_t theme, scale, key, diff, towers, jam;
    tower_t t[NSLOT];
} save_t;
#define HEAD_N (sizeof(save_t) - sizeof(tower_t) * NSLOT)
_Static_assert(sizeof(tower_t) == 64 && sizeof(save_t) <= 3840, "one store object");
static save_t snap, disk;                /* the wave's start (for a retry), or a song on its way; the saved game */
static struct { uint8_t used, towers, theme, jam; uint16_t wave; } song[NSONG];   /* the bank, as its page lists it */
static game_t G;

static struct {
    uint8_t page, cur, shop, row, step0, bank, arm, rec, booted, moving, confirm, paused, has_disk, title;
    int8_t oct, preset, note_k;
    uint8_t load, song, sure, mbank, card;   /* the bank page: loading, the place, asked once; the towers the keys switch; the win's card */
    int8_t solo_k, solo_i; uint32_t solo_until;  /* the key the boss plays, lit until then */
    uint8_t note;                        /* the shop's note, 0 = the tower's own */
    uint32_t keys, btn, offer_until, msg_until, hit_led_until, pause_frame;
    char msg[72];
    uint8_t led_note;
} ui;
#define TH (&THEMES[set.theme])
#define CUR (&G.t[ui.cur])

/* ------------------------------------------------------------ small things --- */
static int32_t clampi(int32_t v, int32_t a, int32_t b) { return v < a ? a : v > b ? b : v; }
static char *cat(char *d, const char *s) { while (*d) d++; while (*s) *d++ = *s++; *d = 0; return d; }
static char *catn(char *d, int32_t v)
{
    char t[12]; int n = 0; uint32_t u = (uint32_t)(v < 0 ? -v : v);
    while (*d) d++;
    if (v < 0) *d++ = '-';
    do t[n++] = (char)('0' + u % 10u); while ((u /= 10u) && n < 11);
    while (n) *d++ = t[--n];
    *d = 0; return d;
}
static void note_name(int n, char *b) { b[0] = 0; cat(b, NN[n % 12]); catn(b, n / 12 - 1); }
static void say(const char *s, uint32_t ms)
{
    uint32_t i;
    for (i = 0; i < sizeof ui.msg - 1u && s[i]; i++) ui.msg[i] = s[i];
    ui.msg[i] = 0; ui.msg_until = plat_ms() + ms;
    if (ann_on()) ann_say(ui.msg, 0, ANN_NOW);
}
void app_say(const char *a, const char *b) { char t[96]; t[0] = 0; if (a) cat(t, a); if (b && b[0]) { cat(t, " "); cat(t, b); } say(t, 1500); }
static int in_scale(int n) { return SCALE[set.scale].m >> ((n + 120 - set.key) % 12) & 1; }
static int snap_to(int n, int engine)
{
    int d;
    if (engine == 0) return n;
    for (d = 0; d < 7; d++) { if (in_scale(n - d)) return n - d; if (in_scale(n + d)) return n + d; }
    return n;
}

/* ------------------------------------------------------------------ clock --- */
/* steps (Q8) against the engine's frames: step clk_s falls on frame clk_f + clk_fr */
static uint32_t clk_f; static int32_t clk_s; static float clk_fr, clk_len = 6890.6f;   /* frames a step */
static int32_t clk_seen;                 /* the step last shown: never backwards, even when a followed clock starts a bar again */
static int32_t bpm(void) { int32_t up = G.wave / 10 * 5; return clampi(100 + (up > 100 ? 100 : up) + set.tempo, 50, 200); }   /* 5 faster every ten waves */
static int following(void);
static void clk_roll(uint32_t f)         /* the reference kept near now, so floats stay exact */
{
    while ((float)(int32_t)(f - clk_f) >= clk_len + 1.0f) {
        float a = clk_fr + clk_len; uint32_t n = (uint32_t)a;
        clk_f += n; clk_fr = a - (float)n; clk_s += Q;
    }
}
static int32_t clk_step(uint32_t f)      /* the step at frame f */
{
    float x = ((float)(int32_t)(f - clk_f) - clk_fr) / clk_len * (float)Q;
    return clk_s + (int32_t)f_floor(x);
}
static uint32_t clk_frame(int32_t s) { return clk_f + (uint32_t)(int32_t)(clk_fr + (float)(s - clk_s) * clk_len / (float)Q); }
static void retime(void)                 /* a new tempo, from this very moment on */
{
    uint32_t f = eng_now(); int32_t s = clk_step(f);
    if (following()) return;
    clk_len = ENG_FS * 15.0f / (float)bpm(); clk_s = s; clk_f = f; clk_fr = 0.0f; eng_tempo((float)bpm());
}
#define AHEAD 3528u                      /* the rules run 80 ms ahead of the sound, so every shot starts on its frame */
#define LATE 512u                        /* what is heard now was rendered about two blocks ago */
static int32_t step_seen(void) { int32_t s = clk_step((ui.paused ? ui.pause_frame : eng_now()) - LATE); if (s > clk_seen) clk_seen = s; return clk_seen; }

/* ------------------------------------------------------------------ sound --- */
static void play(const tower_t *t, int note, uint32_t frame, int vel, int slot)
{
    eng_note_t e; int i;
    e.frame = frame; e.engine = t->engine; e.preset = t->preset; e.note = (uint8_t)clampi(note, 12, 108); e.vel = (uint8_t)vel; e.slot = (uint8_t)slot;
    for (i = 0; i < NPR; i++) e.p[i] = t->p[i];
    eng_play(&e);
}
static void blip(int note, uint32_t after_ms, int vel, int engine, int preset)
{
    static const uint8_t P[NPR] = {60, 26, 60, 50, 0, 0, 20, 0, 0, 0, 0, 0, 16};
    tower_t t; int i;
    t.engine = (uint8_t)engine; t.preset = (uint8_t)preset;
    for (i = 0; i < NPR; i++) t.p[i] = P[i];
    play(&t, note, eng_now() + after_ms * 44u, vel, 0xFF);
}

/* -------------------------------------------------- what happens, shown when it is heard --- */
#define NFX 48
static gev_t fx[NFX]; static uint8_t fx_n;
static struct { int16_t x, y, vx, vy; uint8_t life, kind; uint16_t c; int16_t x2, y2; char s[8]; } bit[56];   /* kind 1 dot, 2 beam, 3 words */
static uint32_t kick[NSLOT]; static uint8_t shake;

/* Each wave has a chord: the towers' notes move to it (drums stay), at the first bar line after the wave before is won */
static int chord_of(int32_t w)
{
    static const int8_t MIN[8] = {0, -4, 3, -2, 5, 0, -4, -5}, MAJ[8] = {0, -3, 5, -5, 2, 0, -3, -5};
    return (set.scale == 2 ? MAJ : MIN)[w & 7];
}
static int32_t ch_wave, ch_want, ch_from;
static int chord_shift(int32_t step)
{
    if (G.wave != ch_want) { ch_want = G.wave; ch_from = bar_up(step); }
    if (step >= ch_from) ch_wave = ch_want;
    return chord_of(ch_wave);
}
static const char *chord_name(int32_t w) { return NN[(set.key + chord_of(w) + 12) % 12]; }
static int solo_note(int deg) { int n = 60; for (;; n++) if (in_scale(n) && deg-- == 0) return n; }   /* a boss's note: up the scale from C4 */

/* SOUNDS: HITS ONLY (set.hits): a tower is heard, and seen to fire, only when it shoots at a living monster. The
 * victory lap always plays */
static int unheard(int type) { return set.hits && !ui.card && !G.jam && type == EV_GHOST; }

void game_event(const gev_t *e)
{
    if (unheard(e->type)) return;
    if (e->type == EV_SHOT || e->type == EV_GHOST) {
        const tower_t *t = &G.t[e->slot]; int n = e->note;
        if (t->engine) n = snap_to(n + chord_shift(e->step), t->engine);
        play(t, n, clk_frame(e->step), (e->type == EV_SHOT || G.jam ? 118 : 92) * (e->sub ? 3 : 4) / 4, e->slot);
    }
    if (e->type == EV_SOLO) {
        static const uint8_t P[NPR] = {80, 48, 88, 50, 0, 10, 40, 18, 40, 12, 0, 22, 34}; tower_t b; int i;
        b.engine = 4; b.preset = 3; for (i = 0; i < NPR; i++) b.p[i] = P[i];
        play(&b, solo_note(e->note), clk_frame(e->step), 127, 0xFF);
    }
    if (fx_n < NFX) fx[fx_n++] = *e;
}
static int add_bit(int kind, int x, int y, uint16_t c, int life)
{
    uint32_t i, best = 0;
    for (i = 0; i < 56u; i++) { if (!bit[i].life) { best = i; break; } if (bit[i].life < bit[best].life) best = i; }
    bit[best].kind = (uint8_t)kind; bit[best].x = (int16_t)(x * 16); bit[best].y = (int16_t)(y * 16); bit[best].vx = bit[best].vy = 0; bit[best].c = c; bit[best].life = (uint8_t)life;
    return (int)best;
}
static void burst(int x, int y, uint16_t c, int n)
{
    static uint32_t r = 9;
    while (n--) { int i = add_bit(1, x, y, c, 16); r = r * 1103515245u + 12345u; bit[i].vx = (int16_t)((int32_t)(r >> 16 & 63u) - 32); bit[i].vy = (int16_t)((int32_t)(r >> 23 & 63u) - 44); }
}
static void words(int x, int y, const char *s, uint16_t c) { int i = add_bit(3, clampi(x, 18, 222), y, c, 26); bit[i].s[0] = 0; cat(bit[i].s, s); bit[i].vy = -8; }

static int PX(int c) { return c * 20 + 10; }
static int PY(int r) { return r * 20 + 30; }
static void path_at(int32_t q, int *x, int *y, int *dir)   /* a place on the path (Q8 squares) in pixels */
{
    int32_t i = q >= 0 ? q / Q : -1, f = q - i * Q; int ax, ay, bx, by;
    *dir = 1;
    if (q < 0) { *x = PX(0) + (int)(q * 20 / Q); *y = PY(1); return; }
    if (i >= PATH_N) { *x = PX(0); *y = PY(7); return; }
    ax = PX(PATH_XY[i][0]); ay = PY(PATH_XY[i][1]);
    if (i + 1 < PATH_N) { bx = PX(PATH_XY[i + 1][0]); by = PY(PATH_XY[i + 1][1]); } else { bx = PX(0); by = PY(7); }
    f = (f * 7 + f * f / Q * (3 * Q - 2 * f) / Q * 9) / 16;   /* a little step in each stride */
    *x = ax + (int)((bx - ax) * f / Q); *y = ay + (int)((by - ay) * f / Q);
    if (bx < ax) *dir = -1;
}

/* ------------------------------------------------------------------ games --- */
static void pack(save_t *s)
{
    int i;
    s->magic = GAME_MAGIC; s->coins = G.coins; s->hearts = G.hearts; s->wave = G.wave; s->kills = G.kills;
    s->tempo = set.tempo; s->theme = set.theme; s->scale = set.scale; s->key = set.key; s->diff = set.diff; s->towers = (uint8_t)game_towers(&G); s->jam = (uint8_t)G.jam;
    for (i = 0; i < NSLOT; i++) s->t[i] = G.t[i];
}
static void fresh(int32_t st) { game_new(&G, st, set.diff); G.rng = plat_ticks24() | 1u; fx_n = 0; ui.card = 0; ui.paused = 0; }
static void unpack(const save_t *s, int hearts_min)
{
    int i; int32_t st = clk_step(eng_now()), b = 16 * Q;
    if (st < G.step) st = G.step;
    fresh(st);
    G.coins = s->coins; G.hearts = s->hearts < hearts_min ? hearts_min : s->hearts; G.wave = s->wave; G.kills = s->kills; G.jam = s->jam;
    for (i = 0; i < NSLOT; i++) { G.t[i] = s->t[i]; if (G.t[i].on) G.t[i].type = (uint8_t)type_of(G.t[i].engine); }   /* (songs from before 0.7 mixed towers and engines: the sound stays, the tower follows it) */
    game_ghosts(&G, (st / b - 2) * b); ch_wave = ch_want = G.wave;
}
static int save_ok(const save_t *s)
{
    int i, k;
    if (s->magic != GAME_MAGIC || s->wave < 0 || s->wave > 9999 || s->hearts < 1 || s->hearts > HEARTS || s->coins < 0 ||
        s->tempo < -50 || s->tempo > 100 || s->theme > 3 || s->scale > 5 || s->key > 11 || s->diff >= NDIFF || s->jam > 1) return 0;
    for (i = 0; i < NSLOT; i++) {
        const tower_t *t = &s->t[i];
        if (!t->on) continue;
        if (t->type >= NTYPE || t->level < 1 || t->level > MAXLV || t->engine >= ENG_N || t->preset >= ENG_NP[t->engine] || t->arp > 2 || t->off > 1 || t->speed > (t->fast ? SP_TWO : SP_ONE) || t->fast > 1 || (t->len != 4 && t->len != 8 && t->len != 16 && t->len != 32)) return 0;
        for (k = 0; k < NPR; k++) if (t->p[k] > 100) return 0;
        for (k = 0; k < MAXPAT; k++) if (t->pat[k] > 108) return 0;
    }
    return 1;
}
/* games saved before 0.4: 24 build squares, here with their columns and rows, and shorter towers. snap is the scratch */
static void save_old(int n)
{
    static const uint8_t XY[24][2] = {{0, 0}, {2, 0}, {4, 0}, {6, 0}, {7, 0}, {8, 0}, {10, 0}, {10, 2}, {10, 4}, {7, 2}, {5, 2}, {4, 2},
        {2, 2}, {2, 4}, {3, 4}, {5, 4}, {8, 4}, {11, 4}, {10, 6}, {11, 8}, {9, 6}, {7, 6}, {6, 6}, {1, 8}};
    int len = disk.magic == GAME_MAGIC1 ? 53 : 55, i, j, k; const uint8_t *a; uint8_t *z = (uint8_t *)&snap;
    if ((disk.magic != GAME_MAGIC1 && disk.magic != GAME_MAGIC2) || n < 20 + 24 * len || n > 20 + 24 * len + 3) return;
    for (i = 0; i < (int)sizeof snap; i++) z[i] = 0;
    snap.magic = GAME_MAGIC; snap.coins = disk.coins; snap.hearts = disk.hearts; snap.wave = disk.wave; snap.kills = disk.kills; snap.theme = set.theme;
    for (i = 0; i < 24; i++) for (j = 0; j < NSLOT; j++) if (SLOT_XYP[j][0] == XY[i][0] && SLOT_XYP[j][1] == XY[i][1]) {
        a = (const uint8_t *)&disk + 20 + i * len; z = (uint8_t *)&snap.t[j];
        for (k = 0; k < len; k++) z[k] = a[k];
        if (len == 53) { snap.t[j].speed = SP_ONE; snap.t[j].fast = 0; }
    }
    disk = snap;
}
static void save_load(void)
{
    int n = plat_store_load(OBJ_GAME, &disk, sizeof disk);
    if (n > 20 && disk.magic != GAME_MAGIC) save_old(n);
    ui.has_disk = n > 0 && save_ok(&disk);
}
static void song_list(int i)             /* place i as the bank's page shows it, read from its first bytes */
{
    static struct { uint32_t magic; int32_t coins, hearts, wave, kills; int16_t tempo; uint8_t theme, scale, key, diff, towers, jam; } h;
    _Static_assert(sizeof h == HEAD_N, "a save's first bytes");
    song[i].used = plat_store_head(OBJ_SONG0 + (uint32_t)i, &h, sizeof h) == (int)sizeof h && h.magic == GAME_MAGIC;
    if (song[i].used) { song[i].wave = (uint16_t)h.wave; song[i].theme = h.theme & 3; song[i].towers = h.towers; song[i].jam = h.jam; }
}
static int set_dirty;
static void save_settings(void) { set.magic = SET_MAGIC; plat_store_save(OBJ_SETTINGS, &set, sizeof set); set_dirty = 0; }
static void save_game(void)              /* the game itself, for CONTINUE: after each wave */
{
    pack(&disk);
    ui.has_disk = plat_store_save(OBJ_GAME, &disk, sizeof disk) == 0;
    if (set_dirty) save_settings();
}
static void song_save(int i)             /* the towers as they are now; in a wave, with the money and hearts it began with */
{
    char m[80]; int32_t h[4];
    if (!game_towers(&G)) { say("Nothing to save yet", 1800); return; }
    if (song[i].used && !ui.sure) { ui.sure = 1; m[0] = 0; cat(m, "Song "); catn(m, i + 1); cat(m, " is taken. Again to replace"); say(m, 3500); return; }
    ui.sure = 0; h[0] = snap.coins; h[1] = snap.hearts; h[2] = snap.wave; h[3] = snap.kills; pack(&snap);   /* (never into disk: that is Continue's) */
    if (G.phase != PH_BUILD) { snap.coins = h[0]; snap.hearts = h[1]; snap.wave = h[2]; snap.kills = h[3]; }
    if (plat_store_save(OBJ_SONG0 + (uint32_t)i, &snap, sizeof snap) != 0) { say("SAVE FAILED", 2500); return; }
    song_list(i); if (set_dirty) save_settings();
    ui.page = PG_HOME; m[0] = 0; cat(m, "Saved as song "); catn(m, i + 1); say(m, 2200);
}
static void song_load(int i)
{
    char m[80]; static save_t in;
    if (!song[i].used) { say("Nothing saved here", 1800); return; }
    if (!ui.sure && game_towers(&G) && ui.page == PG_BANK) { ui.sure = 1; say("Leaves this game. SEL again to load", 3500); return; }
    ui.sure = 0;
    if (plat_store_load(OBJ_SONG0 + (uint32_t)i, &in, sizeof in) != (int)sizeof in || !save_ok(&in)) { say("LOAD FAILED", 2500); return; }
    set.tempo = in.tempo; set.scale = in.scale; set.key = in.key; set.diff = in.diff; set_dirty = 1;
    if (in.theme != set.theme) { set.theme = in.theme; map_load(set.theme); eng_room(set.theme); }
    unpack(&in, 0); ui.page = PG_HOME; retime(); m[0] = 0; cat(m, "Song "); catn(m, i + 1); cat(m, " loaded"); say(m, 2200);
}
static void open_bank(int load)
{
    int i;
    for (i = 0; i < NSONG; i++) song_list(i);
    ui.load = (uint8_t)load; ui.sure = 0; ui.page = PG_BANK;
    for (i = 0; i < NSONG - 1 && song[i].used != load; i++) {}
    ui.song = (uint8_t)(song[i].used == load ? i : 0);
}
static int rich(int32_t price) { return G.jam || G.coins >= price; }
static void begin(int kind)              /* 0 the saved game, 1 with a beat, 2 an empty map, 3 a jam */
{
    int32_t st = clk_step(eng_now()), b = 16 * Q;
    if (kind == 0) { unpack(&disk, 0); }
    else {
        if (st < G.step) st = G.step;
        fresh(st); G.jam = kind == 3; game_ghosts(&G, (st / b - 2) * b); ch_wave = ch_want = 0;
        if (kind != 2) { game_place(&G, 8, 1, 48, 1); game_place(&G, 10, 1, 72, 1); G.t[10].preset = 2; game_place(&G, 4, 1, 60, 1); G.t[4].preset = 1; pat_every(&G.t[4], 2, 1); G.coins -= 210; }   /* kick, hi-hat, snare */
        ui.cur = kind == 2 ? 6 : 8;
    }
    ui.page = PG_HOME; ui.paused = 0; retime();
    say(G.jam ? "Jam: no monsters, everything is free" : kind == 2 ? "SEL builds here" : "PLAY when you like the groove", 5000);
}
static void set_theme(int d)
{
    set.theme = (uint8_t)((set.theme + d + 4) & 3); set_dirty = 1; map_load(set.theme); eng_room(set.theme);
    { static const uint8_t N[4] = {60, 72, 48, 67}, E[4] = {3, 7, 6, 3}, P[4] = {2, 3, 2, 1}; blip(N[set.theme], 0, 90, E[set.theme], P[set.theme]); }
}
static void draft(tower_t *t)            /* what the shop would build */
{
    const type_t *T = &TYPES[ui.shop]; int i;
    for (i = 0; i < NPR; i++) t->p[i] = PAR0[i];
    t->engine = T->engine; t->preset = (uint8_t)ui.preset; t->note = ui.note ? ui.note : T->engine ? T->note : DRUM_NOTE[t->preset];
}
static void try_out(void) { tower_t t; draft(&t); play(&t, t.note, eng_now(), 100, 0xFF); }
static void open_shop(int note) { ui.page = PG_SHOP; ui.note = (uint8_t)note; ui.preset = (int8_t)TYPES[ui.shop].preset; try_out(); }
static void pick(int d) { ui.shop = (uint8_t)((ui.shop + d + NTYPE) % NTYPE); ui.preset = (int8_t)TYPES[ui.shop].preset; try_out(); }
static void sound(tower_t *t, int p)     /* another preset; a drum's notes move to where that drum is tuned */
{
    int d = t->engine ? 0 : DRUM_NOTE[p] - DRUM_NOTE[t->preset], i;
    t->preset = (uint8_t)p; if (!d) return;
    t->note = (uint8_t)clampi(t->note + d, 12, 108);
    for (i = 0; i < MAXPAT; i++) if (t->pat[i]) t->pat[i] = (uint8_t)clampi(t->pat[i] + d, 12, 108);
}
static void buy(void)
{
    tower_t d; char m[80];
    if (G.phase != PH_BUILD) { say("Build between waves", 1800); return; }
    if (!rich(TYPES[ui.shop].price)) { blip(41, 0, 80, 5, 1); say("Not enough coins", 1800); return; }
    draft(&d);
    if (!game_place(&G, ui.cur, ui.shop, d.note, 0)) return;
    CUR->preset = d.preset;
    ui.page = PG_HOME; kick[ui.cur] = plat_ms();
    burst(PX(SLOT_XYP[ui.cur][0]), PY(SLOT_XYP[ui.cur][1]), TH->hot, 12); play(CUR, CUR->note, eng_now(), 120, ui.cur);
    m[0] = 0; cat(m, TH->tower[ui.shop]); cat(m, ". SEQ sets its beat"); say(m, 2600);
}
static void go(void)
{
    if (G.phase == PH_BUILD && !G.jam) {
        char m[80]; const wave_t wv = game_wave(G.wave, set.diff), *w = &wv;
        if (!game_towers(&G)) { say("Build a tower first", 1800); return; }
        pack(&snap); G.diff = set.diff; ui.card = 0; game_start(&G); ui.page = PG_HOME; ui.moving = 0xFF; m[0] = 0;
        cat(m, w->boss ? TH->boss : TH->mon[w->type]); cat(m, ": "); if (w->tip[0]) { cat(m, w->tip); cat(m, ", "); } cat(m, "chord "); cat(m, chord_name(G.wave));
        say(m, 3600); retime();
    } else if (G.phase == PH_WAVE || G.jam) {
        if (!ui.paused) { ui.paused = 1; ui.pause_frame = eng_now(); }
        else { clk_f += eng_now() - ui.pause_frame; ui.paused = 0; }
    }
}
static void again(void)                  /* PLAY on a card: the lost wave once more, or on to the next */
{
    if (G.phase == PH_OVER) { unpack(&snap, 5); ui.page = PG_HOME; retime(); say("Same wave, at least five hearts", 3500); }
    else { ui.card = 0; say("On to the next ten: harder, and faster", 3500); }
}
/* the sequencer's speed: half and normal are free, double is bought (SEL answers the offer) */
static int offered(void) { return ui.offer_until && plat_ms() < ui.offer_until; }
static void buy_fast(void)
{
    ui.offer_until = 0;
    if (!CUR->on) return;
    if (G.phase != PH_BUILD) { say("Only between waves", 1800); return; }
    if (CUR->fast) { game_speed(&G, ui.cur, CUR->speed == SP_TWO ? SP_ONE : SP_TWO); say(CUR->speed == SP_TWO ? "Double speed on" : "Normal speed", 1500); return; }
    if (!game_fast(&G, ui.cur)) { blip(41, 0, 80, 5, 1); say("Not enough coins", 1800); return; }
    kick[ui.cur] = plat_ms(); burst(PX(SLOT_XYP[ui.cur][0]), PY(SLOT_XYP[ui.cur][1]), TH->hot, 16);
    play(CUR, CUR->note, eng_now(), 120, ui.cur); blip(84, 80, 80, 3, 1); blip(91, 160, 80, 3, 1); say("Double speed is on", 2000);
}
static void speed(int sp)
{
    char m[80];
    if (sp < SP_HALF || sp > SP_TWO || (sp == SP_TWO && offered())) return;
    if (sp == SP_TWO && !CUR->fast) {
        if (G.jam) { buy_fast(); return; }
        if (G.phase != PH_BUILD) { say("Double speed: buy it between waves", 2200); return; }
        ui.offer_until = plat_ms() + 4000u; m[0] = 0; cat(m, "Double speed costs "); catn(m, fast_cost(CUR)); cat(m, ": SEL to buy"); say(m, 4000); return;
    }
    ui.offer_until = 0; game_speed(&G, ui.cur, sp);
}
static void edit(int i)
{
    if (!CUR->on) return;
    if (G.phase != PH_BUILD) { say("Only between waves", 1800); return; }
    if (i == 0) {
        if (CUR->level >= MAXLV) say("Already at top level", 1800);
        else if (game_upgrade(&G, ui.cur)) { kick[ui.cur] = plat_ms(); burst(PX(SLOT_XYP[ui.cur][0]), PY(SLOT_XYP[ui.cur][1]), TH->hot, 16); play(CUR, CUR->note, eng_now(), 120, ui.cur); blip(84, 80, 80, 3, 1); say("Upgraded", 1500); }
        else { blip(41, 0, 80, 5, 1); say("Not enough coins", 1800); }
    }
    if (i == 1) buy_fast();
    if (i == 2) { ui.moving = ui.cur; ui.page = PG_HOME; say("SELECT a free square, then SEL", 4000); }
    if (i == 3) { game_sell(&G, ui.cur); ui.page = PG_HOME; blip(79, 0, 90, 3, 1); say(G.jam ? "Removed" : "Sold", 1500); }
}
static void flip(int i)
{
    if (!CUR->on || i >= CUR->len) return;
    ui.step0 = (uint8_t)i; CUR->pat[i] = CUR->pat[i] ? 0 : CUR->note;
    if (CUR->pat[i]) play(CUR, CUR->pat[i], eng_now(), 80, 0xFF);
}

/* --------------------------------------------------------------- controls --- */
enum { GL_THEME, GL_TEMPO, GL_SCALE, GL_KEY, GL_SOUNDS, GL_DIFF, GL_CLOCK, GL_LOAD, GL_LEAVE, NGLO };
static void glo(int row, int d, int enter)
{
    static const uint8_t ORDER[NDIFF] = {DF_EASY, DF_NORMAL, DF_HARD}; int i;
    set_dirty = 1;
    switch (row) {
    case GL_THEME: set_theme(d); break;
    case GL_TEMPO: set.tempo = (int16_t)clampi(set.tempo + d, -50, 100); retime(); if (following()) say("The tempo follows MIDI clock", 1800); break;
    case GL_SCALE: set.scale = (uint8_t)((set.scale + d + 6) % 6); break;
    case GL_KEY: set.key = (uint8_t)((set.key + d + 12) % 12); break;
    case GL_SOUNDS: set.hits ^= 1; say(set.hits ? "Towers sound only on a hit" : "The tune always plays", 2200); break;
    case GL_DIFF:
        for (i = 0; ORDER[i] != set.diff; i++) {}
        set.diff = ORDER[(i + d + NDIFF) % NDIFF]; if (G.phase == PH_BUILD) G.diff = set.diff;
        say("Counts from the next wave", 1800); break;
    case GL_CLOCK: {
        static const char *const M[3] = {"The FM-1 keeps its own time", "Follows MIDI clock, start and stop", "Sends MIDI clock over USB"};
        set.clock = (uint8_t)((set.clock + d + 3) % 3); say(M[set.clock], 2600); break; }
    case GL_LOAD: if (enter) open_bank(1); break;
    default: if (enter) { if (ui.confirm) { ui.confirm = 0; ui.page = PG_TITLE; ui.title = 0; } else { ui.confirm = 1; say("SEL again to leave this game", 3500); } }
    }
}
/* no tower under the cursor: the keys switch the towers on and off, in reading order, 27 at a time (OCT for more) */
static int nth_tower(int n) { int i; for (i = 0; i < NSLOT; i++) if (G.t[i].on && n-- == 0) return i; return -1; }
static void toggle(int k)
{
    int i = nth_tower(ui.mbank * NKEYS + k); char m[80];
    if (i < 0) return;
    G.t[i].off ^= 1; m[0] = 0; cat(m, TH->tower[G.t[i].type]); cat(m, G.t[i].off ? " off" : " on"); say(m, 1200);
    kick[i] = plat_ms();
}
static void piano(int k, int vel)
{
    int n = 53 + k + 12 * ui.oct, slot = ui.cur, i, r, in_time; int32_t s, off;
    if (ui.page == PG_TITLE) { blip(n, 0, vel, 3, 1); return; }
    if (ui.page == PG_SHOP) { ui.note = (uint8_t)snap_to(clampi(n, 12, 108), TYPES[ui.shop].engine); try_out(); return; }
    if (ui.page == PG_SEQ && !ui.rec) { for (i = 0; i < 16; i++) if (WK[i] == k) flip(ui.bank * 16 + i); return; }
    if (!CUR->on || ui.moving != 0xFF) { toggle(k); return; }
    n = snap_to(n, CUR->engine);
    if (ui.arm) {
        char m[80]; int d = n - CUR->note;
        for (i = 0; i < MAXPAT; i++) if (CUR->pat[i]) CUR->pat[i] = (uint8_t)clampi(CUR->pat[i] + d, 12, 108);
        CUR->note = (uint8_t)n; ui.arm = 0; m[0] = 0; cat(m, "Auto-fire note "); note_name(n, cat(m, "")); say(m, 1800);
    }
    if (ui.rec && ui.page == PG_SEQ) { CUR->pat[ui.step0] = (uint8_t)n; ui.step0 = (uint8_t)((ui.step0 + 1) % CUR->len); ui.bank = ui.step0 >> 4; }
    play(CUR, n, eng_now(), 70 + vel * 57 / 127, slot); kick[slot] = plat_ms();
    if (ui.paused) return;
    s = step_seen(); off = s & (Q - 1); if (off > Q / 2) off = Q - off;
    in_time = (float)off * clk_len < 0.05f * ENG_FS * (float)Q;   /* within 50 ms of a sixteenth */
    if (G.solo.state == 2) {
        r = game_answer(&G, slot, s, (n - solo_note(G.solo.notes[G.solo.at]) + 120) % 12 == 0);
        if (r == AN_FAR) say("Too far: use a tower near the boss", 2000);
        if (r == AN_WRONG) { blip(41, 60, 90, 5, 1); say("Not that one: from the start", 1500); }
    }
    r = game_manual(&G, slot, s, in_time);
    if (r == 2) say("Awake again", 1500);
    if (r == 1 && in_time) words(PX(SLOT_XYP[slot][0]), PY(SLOT_XYP[slot][1]) - 14, "In time", TH->hot);
}
static void button(int b)
{
    static const int8_t TAB[NB] = {PG_FX, 0, PG_ENV, PG_LFO, PG_EDIT, 0, 0, 0, 0, PG_SEQ, 0, 0, 0, 0};
    if (b != B_SEL && b != B_SAVE) ui.sure = 0;
    if (b != B_SEL) { ui.confirm = 0; ui.offer_until = 0; }
    if (ui.page == PG_TITLE) { if (b == B_PLAY || b == B_SEL) begin(ui.has_disk ? ui.title : ui.title + 1); return; }
    if (G.phase == PH_OVER || ui.card) { if (b == B_PLAY || b == B_SEL) again(); return; }
    if (b != B_SEL) ui.arm = 0;
    if (b != B_REC && b != B_OCTDN && b != B_OCTUP && b != B_PLAY && b != B_SEL) ui.rec = 0;
    if (TAB[b]) { if (!CUR->on) { say("Choose a tower first", 1800); return; } ui.page = ui.page == TAB[b] ? PG_HOME : (uint8_t)TAB[b]; ui.row = ui.step0 = ui.bank = 0; return; }
    if (b == B_GLO) { ui.page = ui.page == PG_GLO ? PG_HOME : PG_GLO; ui.row = 0; }
    if (b == B_HOME) { ui.page = PG_HOME; ui.moving = 0xFF; }
    if (b == B_SAVE) { if (ui.page == PG_BANK && !ui.load) song_save(ui.song); else open_bank(0); }
    if (b == B_PLAY) go();
    if (b == B_ARP) { static const char *const A[3] = {"Arpeggio off", "Arpeggio: octaves", "Arpeggio: chord"}; if (!CUR->on) { say("Choose a tower first", 1800); return; } CUR->arp = (uint8_t)((CUR->arp + 1) % 3); say(A[CUR->arp], 1500); }
    if (b == B_REC) { if (!CUR->on) { say("Choose a tower first", 1800); return; } ui.rec ^= 1; if (ui.rec) ui.page = PG_SEQ; say(ui.rec ? "Play notes to fill the steps" : "Recording off", 2500); }
    if (b == B_OCTDN || b == B_OCTUP) {
        int d = b == B_OCTUP ? 1 : -1;
        if (ui.page == PG_SEQ && !ui.rec) ui.bank = (uint8_t)clampi(ui.bank + d, 0, (CUR->len - 1) >> 4);
        else if (!CUR->on && ui.page != PG_SHOP) { char m[80]; ui.mbank = (uint8_t)clampi(ui.mbank + d, 0, (NSLOT - 1) / NKEYS); m[0] = 0; cat(m, "Keys: towers "); catn(m, ui.mbank * NKEYS + 1); cat(m, " up"); say(m, 1300); }
        else { char m[80]; ui.oct = (int8_t)clampi(ui.oct + d, -3, 3); m[0] = 0; cat(m, "Octave "); catn(m, ui.oct); say(m, 1000); }
    }
    if (b == B_SEL) {
        if (ui.moving != 0xFF) { if (game_move(&G, ui.moving, ui.cur)) { ui.moving = 0xFF; say("Moved for free", 1500); } else say("That square is taken", 1800); return; }
        if (ui.page == PG_SHOP) buy();
        else if (ui.page == PG_GLO) glo(ui.row, 1, 1);
        else if (ui.page == PG_BANK) { if (ui.load) song_load(ui.song); else song_save(ui.song); }
        else if (ui.page == PG_EDIT) edit(ui.row);
        else if (ui.page == PG_SEQ) { if (offered()) buy_fast(); else flip(ui.step0); }
        else if (!CUR->on) { if (G.phase == PH_BUILD) open_shop(0); else say("Build between waves", 1800); }
        else { ui.arm ^= 1; if (ui.arm) say("Press a key: the auto-fire note", 3500); }
    }
}
static const struct { const char *n; int8_t p; } KN[4][4] = {
    {{"TONE", PR_TONE}, {"DECAY", PR_DECAY}, {"LEVEL", PR_LEVEL}, {"PAN", PR_PAN}}, {{"ATTACK", PR_ATTACK}, {"DECAY", PR_DECAY}, {"HOLD", PR_HOLD}, {"PUNCH", PR_PUNCH}},
    {{"RATE", PR_RATE}, {"VIBRATO", PR_VIB}, {"WOBBLE", PR_WOB}, {"", -1}}, {{"DRIVE", PR_DRIVE}, {"ECHO", PR_ECHO}, {"REVERB", PR_VERB}, {"PAN", PR_PAN}}};
static int kn_page(void) { return ui.page == PG_ENV ? 1 : ui.page == PG_LFO ? 2 : ui.page == PG_FX ? 3 : 0; }
static void encoder(int e, int d)
{
    int u = d > 0 ? 1 : -1, i;
    if (ui.page == PG_TITLE) { if (e == EN_SELECT) ui.title = (uint8_t)((ui.title + u + (ui.has_disk ? 4 : 3)) % (ui.has_disk ? 4 : 3)); else set_theme(u); if (!ui.has_disk) ui.title %= 3; return; }
    if (e == EN_SELECT) {
        if (ui.page == PG_GLO) ui.row = (uint8_t)((ui.row + u + NGLO) % NGLO);
        else if (ui.page == PG_SHOP) pick(u);
        else if (ui.page == PG_BANK) { ui.song = (uint8_t)((ui.song + d + 100) % NSONG); ui.sure = 0; }
        else if (ui.page == PG_EDIT) ui.row = (uint8_t)((ui.row + u + 4) % 4);
        else if (ui.page == PG_SEQ) { ui.step0 = (uint8_t)((ui.step0 + d + 64) % CUR->len); ui.bank = ui.step0 >> 4; }
        else { ui.cur = (uint8_t)((ui.cur + d + 4 * NSLOT) % NSLOT); ui.arm = 0; if (!CUR->on) ui.page = PG_HOME; }
        return;
    }
    if (ui.page == PG_GLO && e <= EN_PRESET) { glo(ui.row, u, 0); return; }
    if (ui.page == PG_BANK) { ui.song = (uint8_t)((ui.song + (e == EN_PRESET ? 5 * u : u) + NSONG) % NSONG); ui.sure = 0; return; }
    if (e == EN_PRESET || e == EN_ALGO) {
        if (ui.page == PG_SHOP) {
            if (e == EN_PRESET) { int np = ENG_NP[TYPES[ui.shop].engine]; ui.preset = (int8_t)((ui.preset + u + np) % np); try_out(); } else pick(u);
            return;
        }
        if (!CUR->on) { if (G.phase == PH_BUILD) open_shop(0); return; }
        { int np = ENG_NP[CUR->engine]; if (e == EN_ALGO) { say("PRESET changes this tower's sound", 1800); return; } sound(CUR, (CUR->preset + u + np) % np); }
        play(CUR, CUR->note, eng_now(), 100, 0xFF); return;
    }
    i = e - EN_K1;
    if (ui.page == PG_GLO) { glo(i, i == 1 ? d : u, 0); return; }
    if (!CUR->on) return;
    if (ui.page == PG_SEQ) {
        int j;
        if (i == 0) { for (j = 0; j < 3 && LENS[j] != CUR->len; j++) {} pat_len(CUR, LENS[clampi(j + u, 0, 3)]); ui.step0 %= CUR->len; if (ui.bank > (CUR->len - 1) >> 4) ui.bank = (uint8_t)((CUR->len - 1) >> 4); }
        if (i == 1) speed(CUR->speed + u);
        if (i == 2) { if (!CUR->pat[ui.step0]) CUR->pat[ui.step0] = CUR->note; pat_set_hits(CUR, ui.step0, clampi(pat_hits(CUR, ui.step0) + u, 1, 4)); play(CUR, CUR->pat[ui.step0], eng_now(), 90, 0xFF); for (j = 1; j < pat_hits(CUR, ui.step0); j++) play(CUR, CUR->pat[ui.step0], eng_now() + (uint32_t)((float)j * clk_len * 0.5f), 70, 0xFF); }
        if (i == 3) { int n = CUR->pat[ui.step0] ? CUR->pat[ui.step0] : CUR->note; do n += u; while (CUR->engine && !in_scale(n)); CUR->pat[ui.step0] = (uint8_t)clampi(n, 12, 108); play(CUR, CUR->pat[ui.step0], eng_now(), 90, 0xFF); }
        return;
    }
    i = KN[kn_page()][i].p;
    if (i >= 0) CUR->p[i] = (uint8_t)clampi(CUR->p[i] + d * 2, 0, 100);
}
static void lights(void)
{
    uint32_t b = 1u << B_PLAY, k = 0, dk = 0, mk = 0, now = plat_ms(); int i;
    static const uint8_t PB[10] = {0, 0, B_SEL, B_EDIT, B_SEQ, B_ENV, B_LFO, B_FX, B_GLO, B_SAVE};
    if (PB[ui.page]) b |= 1u << PB[ui.page];
    if (ui.arm || ui.moving != 0xFF) b |= 1u << B_SEL;
    if (ui.rec) b |= 1u << B_REC;
    if (ui.page != PG_TITLE && G.solo.state) {   /* the boss's phrase; on EASY the next key glows while it listens */
        if (now < ui.solo_until) k |= 1u << ui.solo_k;
        else if (G.solo.state == 2 && G.diff == DF_EASY) mk |= 1u << ((solo_note(G.solo.notes[G.solo.at]) - 53) % NKEYS);
    } else if (ui.page != PG_TITLE && ui.page != PG_SHOP && !CUR->on) {   /* the towers: half lit on, dark off, bright as they fire */
        for (i = 0; i < NKEYS; i++) { int t = nth_tower(ui.mbank * NKEYS + i); if (t < 0) break; if (G.t[t].off) continue; if (now - kick[t] < 100u) k |= 1u << i; else mk |= 1u << i; }
    } else if (ui.page != PG_TITLE && CUR->on) {
        if (CUR->arp) b |= 1u << B_ARP;
        if (ui.page == PG_SEQ && !ui.rec) { for (i = 0; i < 16; i++) { int n = ui.bank * 16 + i; if (n < CUR->len) { if (CUR->pat[n]) k |= 1u << WK[i]; else dk |= 1u << WK[i]; } } }
        else {
            i = CUR->note - 53 - 12 * ui.oct; if (i >= 0 && i < NKEYS) dk |= 1u << i;
            if (plat_ms() < ui.hit_led_until) { i = ui.led_note - 53 - 12 * ui.oct; if (i >= 0 && i < NKEYS) k |= 1u << i; }
        }
    }
    plat_play_red(ui.page != PG_TITLE && (G.phase == PH_WAVE || G.jam));
    plat_lights(b | ui.btn | (G.phase == PH_BUILD && !G.jam && ui.page != PG_TITLE ? LED_PLAY_GREEN : 0u), k | ui.keys, ((1u << NB) - 1u) & ~b, dk, 1);
    plat_lights_mid(0, mk);
}
static void input(void)
{
    uint32_t keys, btn = plat_buttons(), k; int32_t e;
    touch_poll(); keys = touch_keys();
    for (k = 0; k < NB; k++) if ((btn >> k & 1u) && !(ui.btn >> k & 1u)) button((int)k);
    for (k = 0; k < NKEYS; k++) if ((keys >> k & 1u) && !(ui.keys >> k & 1u)) piano((int)k, touch_vel(k));
    for (k = 0; k < NE; k++) if ((e = plat_enc((int)k)) != 0) encoder((int)k, e);
    ui.keys = keys; ui.btn = btn; lights();
}
#include "sync.c"
static void run_rules(void)
{
    uint32_t f; int32_t to;
    sync_in(); f = eng_now(); sync_out();
    if (ui.paused) return;
    if (!following()) clk_roll(f - LATE - 4096u);
    if (ui.page == PG_TITLE) return;
    to = clk_step(f + AHEAD);
    if (to - G.step > 64 * Q) G.step = to - Q;   /* (a very long stall: do not play it all at once) */
    game_advance(&G, to);
}

/* ---------------------------------------------------------------- drawing --- */
#define TX(x, y, f, s, c) cv_text(x, y, &FONT_##f, s, c)
static void txc(int x, int y, const felucca_font_t *f, const char *s, uint16_t c) { cv_text(x - text_w(f, s) / 2, y, f, s, c); }
static void txr(int x, int y, const felucca_font_t *f, const char *s, uint16_t c) { cv_text(x - text_w(f, s), y, f, s, c); }
static uint16_t soft(uint16_t c, uint32_t a) { return swap16(mix16(swap16(TH->panel), swap16(c), a)); }
#define INK (TH->ink)
#define HOT (TH->hot)
#define DARK RGB(36, 26, 18)

static void effects_(int32_t st)
{
    int i, n = 0, x, y, dir; char m[80];
    for (i = 0; i < fx_n; i++) {
        gev_t *e = &fx[i]; stream_t *s = e->si >= 0 ? &G.s[e->si] : 0; int sx = PX(SLOT_XYP[e->slot][0]), sy = PY(SLOT_XYP[e->slot][1]);
        if (e->step > st) { fx[n++] = *e; continue; }
        if (e->type <= EV_GHOST || e->type == EV_MANUAL) {
            if (e->type != EV_MANUAL) { if (!G.t[e->slot].on) continue; kick[e->slot] = plat_ms(); if (e->slot == ui.cur) { ui.led_note = e->note; ui.hit_led_until = plat_ms() + 90u; } }
            if (s && (e->type != EV_GHOST || G.jam)) { int32_t q = clampi(pos_q(s, e->k, st), 0, PATH_N * Q); int b; path_at(q, &x, &y, &dir); b = add_bit(2, sx, sy - 5, TH->col[G.t[e->slot].type], e->type == EV_GHOST ? 3 : 7); bit[b].x2 = (int16_t)x; bit[b].y2 = (int16_t)(y - 2); bit[b].vx = e->type == EV_GHOST; }
        }
        if (s && e->type >= EV_MISS && e->type <= EV_LEAK) {
            path_at(clampi(pos_q(s, e->k, e->step), 0, PATH_N * Q), &x, &y, &dir);
            if (e->type == EV_KILL) { burst(x, y, TH->mcol[s->type], s->m && s->m[e->k].seg ? 16 : 6); m[0] = 0; cat(m, "+"); catn(m, s->pay); words(x, y - 12, m, HOT); }
            if (e->type == EV_MISS) words(x, y - 12, "Dodge", C_WHITE);
            if (e->type == EV_CLINK) burst(x, y, RGB(191, 243, 255), 3);
            if (e->type == EV_MUTE) { m[0] = 0; cat(m, TH->tower[G.t[e->slot].type]); cat(m, " silenced: play it twice"); say(m, 3500); }
            if (e->type == EV_LEAK) { shake = 10; burst(PX(0), PY(7), RGB(255, 106, 90), 12); blip(36, 0, 120, 0, 3); }
        }
        if (e->type == EV_CLEAR) { static const uint8_t N[4] = {60, 67, 72, 79}; for (x = 0; x < 4; x++) blip(snap_to(N[x] + set.key, 1), (uint32_t)x * 90u, 80, 3, 1); m[0] = 0; cat(m, "Wave cleared, bonus "); catn(m, e->k); cat(m, ". Chord "); cat(m, chord_name(G.wave)); say(m, 3200); save_game(); retime(); }
        if (e->type == EV_SOLO) { ui.solo_k = (int8_t)((solo_note(e->note) - 53) % NKEYS); ui.solo_i = (int8_t)e->k; ui.solo_until = plat_ms() + 230u; if (ui.page != PG_TITLE) ui.page = PG_HOME; if (e->k == 0) say("The boss plays: watch the keys", 3000); }
        if (e->type == EV_SOLO_GO) say("Your turn, from a tower near it", 4000);
        if (e->type == EV_SOLO_END) say("Too late: it plays again", 2000);
        if (e->type == EV_SOLO_WIN) { shake = 8; say("Solo won! +40 coins", 2500); for (x = 0; x < 6; x++) blip(solo_note(x) + 12, (uint32_t)x * 60u, 90, 2, 0); if (s && s->m) for (x = s->head; x < s->count; x++) if (s->m[x].alive || s->m[x].die == e->step) { int bx, by; path_at(clampi(pos_q(s, x, st), 0, PATH_N * Q), &bx, &by, &dir); burst(bx, by, HOT, 6); } }
        if (e->type == EV_OVER) { static const uint8_t N[4] = {55, 51, 48, 43}; ui.page = PG_HOME; for (x = 0; x < 4; x++) blip(N[x], (uint32_t)x * 160u, 90, 4, 1); }
        if (e->type == EV_WIN) { static const uint8_t N[7] = {60, 64, 67, 72, 76, 79, 84}; ui.page = PG_HOME; ui.card = 1; save_game(); retime(); for (x = 0; x < 7; x++) blip(N[x], (uint32_t)x * 100u, 90, 2, 0); }
    }
    fx_n = (uint8_t)n;
}
static void march(int32_t st)
{
    int i, x, y, dir; int32_t k, lo, hi;
    for (i = 0; i < NSTREAM; i++) {
        stream_t *s = &G.s[i];
        if (!s->used || (!s->m && !G.jam) || st - s->start + Q < 0) continue;   /* the notes march only in a jam */
        hi = first_at(s, st - s->start + Q); lo = first_at(s, st - s->start - 49 * Q);
        if (hi >= s->count) hi = s->count - 1;
        for (k = hi; k >= lo; k--) {
            int32_t q = pos_q(s, k, st), f = q >= 0 ? q & (2 * Q - 1) : 0; mon_t *m = s->m ? &s->m[k] : 0; int hop, dead = m && !m->alive && m->die <= st;
            if (q < -Q || q >= PATH_N * Q || dead) continue;
            path_at(q, &x, &y, &dir); hop = (f & (Q - 1)) * (Q - (f & (Q - 1))) / (Q * Q / 8);
            if (!m) { spr_tint(x, y, SP_NOTE + (int)(f / (Q / 2)), C_WHITE, 14); continue; }
            veil(x - 6, y + 7, 12, 2, C_BLACK, 5);
            if (m->seg) spr(x, y - 2 - hop, k == s->head ? SP_HEAD + set.theme * 2 + (int)(f / Q) : SP_SEG + (int)(f / Q), 0, dir < 0, 16);
            else {
                spr(x, y - 2 - hop, SP_MON + (set.theme * 10 + s->type) * 4 + (int)(f / (Q / 2)), 0, dir < 0, 16);
                if (m->armour) spr(x, y - 2 - hop, SP_ARMOUR, 0, 0, 16);
                if (m->shield) spr(x, y - 2 - hop, SP_SHIELD, 0, 0, 16);
            }
            if (st >= m->hit && st - m->hit < 100) disc(x, y - 2 - hop, 8, C_WHITE, 9);
            if (m->hp < m->max && m->hp > 0.0f) { int w = (int)(14.0f * m->hp / m->max) + 1; cv_rect(x - 8, y - 17, 16, 4, C_BLACK); cv_rect(x - 7, y - 16, w > 14 ? 14 : w, 2, m->hp > m->max * 0.4f ? RGB(143, 227, 106) : RGB(255, 138, 90)); }
        }
    }
}
static void field(int32_t st)
{
    int i, x, y; uint32_t now = plat_ms(); int32_t beat = 4 * Q - (st & (4 * Q - 1)); int32_t p = SLOT_XYP[ui.cur][2];
    map_draw();
    for (i = 0; ui.moving != 0xFF && i < NSLOT; i++) if (!G.t[i].on) spr(PX(SLOT_XYP[i][0]), PY(SLOT_XYP[i][1]), SP_SLOT + set.theme, 0, 0, 16);
    disc(PX(PATH_XY[p][0]), PY(PATH_XY[p][1]), 7 + (int)(beat / (2 * Q)), HOT, 6);
    spr(PX(0), PY(7) - 2, SP_CASTLE + set.theme, 0, 0, 16);
    march(st);
    for (i = 0; i < NSLOT; i++) if (G.t[i].on) {
        int up = now - kick[i] < 110u && !G.t[i].off, L; const tower_t *t = &G.t[i];
        x = PX(SLOT_XYP[i][0]); y = PY(SLOT_XYP[i][1]);
        if (up) disc(x, y - 4, 10, TH->col[t->type], 5);
        spr(x, y + (up ? 1 : -1), SP_TOWER + set.theme * 8 + t->type, 0, 0, t->off ? 6 : G.mute[i] ? 7 : i == ui.moving ? 8 : 16);
        for (L = 1; L < t->level; L++) cv_rect(x - 9 + L * 4, y + 7, 3, 3, HOT);
        if (G.mute[i]) txc(x, y - 9, &FONT_XS, "Shh", C_WHITE);
    }
    x = PX(SLOT_XYP[ui.cur][0]); y = PY(SLOT_XYP[ui.cur][1]); i = 11 + (beat > 3 * Q);
    ring(x - i - 1, y - i - 1, i * 2 + 2, i * 2 + 2, 1, C_BLACK); ring(x - i, y - i, i * 2, i * 2, 2, HOT);
    for (i = 0; i < 56; i++) if (bit[i].life) {
        int bx = bit[i].x / 16, by = bit[i].y / 16; bit[i].life--;
        if (bit[i].kind == 2) { cv_line(bx, by, bit[i].x2, bit[i].y2, bit[i].c); if (!bit[i].vx) { cv_line(bx + 1, by, bit[i].x2 + 1, bit[i].y2, bit[i].c); cv_line(bx, by + 1, bit[i].x2, bit[i].y2 + 1, C_WHITE); disc(bit[i].x2, bit[i].y2, bit[i].life / 2 + 1, C_WHITE, 12); } continue; }
        bit[i].x = (int16_t)(bit[i].x + bit[i].vx); bit[i].y = (int16_t)(bit[i].y + bit[i].vy);
        if (bit[i].kind == 1) { bit[i].vy = (int16_t)(bit[i].vy + 3); cv_rect(bx - 1, by - 1, bit[i].life > 6 ? 3 : 2, bit[i].life > 6 ? 3 : 2, bit[i].c); }
        else { txc(bx + 1, by - 6, &FONT_XS, bit[i].s, C_BLACK); txc(bx, by - 7, &FONT_XS, bit[i].s, bit[i].c); }
    }
}
static void hud(int32_t st)
{
    char m[80], v[16]; int i, w = (int)(G.wave % 10); const tower_t *t = CUR; static const char *const GN[4] = {"THEME", "TEMPO", "SCALE", "KEY"};
    cv_rect(0, 0, 240, 20, TH->panel); cv_rect(0, 200, 240, 40, TH->panel); cv_rect(0, 19, 240, 1, TH->line); cv_rect(0, 200, 240, 1, TH->line);
    m[0] = 0; if (G.jam) cat(m, "Jam"); else { cat(m, "Wave "); catn(m, G.wave + 1); } TX(5, 2, B, m, INK);
    for (i = 0; i < 4; i++) disc(65 + i * 6, 10, (int)((st >> 10) & 3) == i ? 2 : 1, (int)((st >> 10) & 3) == i ? HOT : TH->line, 16);
    if (G.jam) { m[0] = 0; catn(m, bpm()); cat(m, " BPM   "); cat(m, NN[set.key]); cat(m, " "); cat(m, SCALE[set.scale].n); txr(235, 3, &FONT_XS, m, INK); }
    else {
    spr(98, 10, SP_COIN, 0, 0, 16); m[0] = 0; catn(m, G.coins); TX(106, 2, B, m, G.coins < 15 ? RGB(255, 138, 122) : INK);
    for (i = 0; i < 10; i++) spr_tint(146 + i * 10, 10, SP_HEART, i < G.hearts ? RGB(255, 95, 109) : TH->line, 16);
    }
    if (plat_ms() < ui.msg_until) txc(120, 200, text_w(&FONT_S, ui.msg) > 234 ? &FONT_XS : &FONT_S, ui.msg, HOT);
    else if (t->on) {
        m[0] = 0; cat(m, TH->tower[t->type]); cat(m, " "); catn(m, t->level); TX(5, 200, S, m, INK);
        m[0] = 0; cat(m, ENG_NAME[t->engine]); cat(m, " "); cat(m, ENG_PRESET[t->engine][t->preset]); cat(m, " "); note_name(t->note, v); cat(m, v); txr(235, 200, &FONT_XS, m, HOT);
    } else txc(120, 201, &FONT_S, ui.page == PG_SHOP ? "SELECT: tower   PRESET: sound" : G.phase == PH_BUILD ? "SEL builds here" : "The keys switch towers", INK);
    if (ui.page == PG_GLO || t->on) for (i = 0; i < 4; i++) {
        int x = 30 + i * 60; const char *n; int val = -1; v[0] = 0;
        if (ui.page == PG_GLO) { n = GN[i]; if (i == 0) cat(v, TH->name); if (i == 1) catn(v, bpm()); if (i == 2) cat(v, SCALE[set.scale].n); if (i == 3) cat(v, NN[set.key]); }
        else if (ui.page == PG_SEQ) { static const char *const SN[4] = {"LENGTH", "SPEED", "HITS", "NOTE"}; n = SN[i]; if (i == 0) catn(v, t->len); if (i == 1) cat(v, SPN[t->speed]); if (i == 2) catn(v, t->pat[ui.step0] ? pat_hits(t, ui.step0) : 0); if (i == 3) note_name(t->pat[ui.step0] ? t->pat[ui.step0] : t->note, v); }
        else { n = KN[kn_page()][i].n; if (KN[kn_page()][i].p >= 0) val = t->p[KN[kn_page()][i].p]; }
        txc(x, 215, &FONT_XS, n, soft(INK, 11));
        if (val >= 0) { rbox(x - 23, 231, 46, 6, soft(INK, 3)); if (val > 6) rbox(x - 23, 231, 46 * val / 100, 6, HOT); }
        else if (v[0]) txc(x, 226, text_w(&FONT_B, v) > 58 ? &FONT_XS : &FONT_B, v, INK);
    } else {
        m[0] = 0;
        if (G.jam) txc(120, 219, &FONT_S, "Keys switch towers, PLAY pauses", soft(INK, 12));
        else if (G.phase == PH_BUILD) { cat(m, TH->mon[w]); cat(m, " next, chord "); cat(m, chord_name(G.wave)); txc(120, 219, text_w(&FONT_S, m) > 234 ? &FONT_XS : &FONT_S, m, soft(INK, 12)); }
        else { stream_t *s = game_fighting(&G); int32_t k, n = 0; if (s) for (k = 0; k < s->count; k++) n += s->m[k].alive; cat(m, TH->mon[w]); cat(m, ": "); catn(m, n); cat(m, " left"); txc(120, 219, &FONT_S, m, soft(INK, 12)); }
    }
}
static void pane(int y, int h, const char *title) { ring(4, y - 1, 232, h + 2, 2, TH->line); rbox(6, y, 228, h, TH->panel); TX(13, y + 4, B, title, INK); }
static void chip(int x, int y, int w, int h, const char *s, int on) { rbox(x, y, w, h, on ? HOT : soft(INK, 3)); txc(x + w / 2, y + (h - 15) / 2, &FONT_XS, s, on ? DARK : INK); }
static void page_shop(void)
{
    int y = SLOT_XYP[ui.cur][1] < 4 ? 98 : 24, i, x; const type_t *T = &TYPES[ui.shop]; char m[80], v[8]; tower_t d;
    draft(&d); pane(y, 98, TH->tower[ui.shop]); m[0] = 0; if (G.jam) cat(m, "Free"); else { catn(m, T->price); cat(m, " coins"); } txr(226, y + 4, &FONT_B, m, rich(T->price) ? HOT : RGB(255, 138, 122));
    for (i = 0; i < 8; i++) { x = 10 + i * 28; rbox(x, y + 23, 26, 30, soft(i == ui.shop ? HOT : INK, i == ui.shop ? 6 : 2)); if (i == ui.shop) ring(x, y + 23, 26, 30, 1, HOT); spr(x + 13, y + 41, SP_TOWER + set.theme * 8 + i, 0, 0, rich(TYPES[i].price) ? 16 : 7); }
    TX(13, y + 56, S, T->job, INK); m[0] = 0; cat(m, "Damage "); catn(m, T->dmg); TX(13, y + 70, XS, m, soft(INK, 12));
    m[0] = 0; cat(m, ENG_NAME[d.engine]); cat(m, " "); cat(m, ENG_PRESET[d.engine][d.preset]); cat(m, "  "); note_name(d.note, v); cat(m, v); cat(m, "   "); catn(m, d.preset + 1); cat(m, " of "); catn(m, ENG_NP[d.engine]); TX(13, y + 82, XS, m, HOT);
    chip(170, y + 62, 56, 24, G.jam ? "SEL: add" : "SEL: buy", rich(T->price));
}
static void page_edit(void)
{
    int y = SLOT_XYP[ui.cur][1] < 4 ? 106 : 24, i; char m[80]; static const char *const N[4] = {"Upgrade", "2x speed", "Move", "Sell"};
    m[0] = 0; cat(m, TH->tower[CUR->type]); cat(m, ", level "); catn(m, CUR->level); pane(y, 90, m);
    m[0] = 0; cat(m, "Damage "); catn(m, (int32_t)(game_damage(&G, ui.cur, -1) + 0.5f)); cat(m, ". "); cat(m, TYPES[CUR->type].job); TX(13, y + 22, XS, m, soft(INK, 12));
    for (i = 0; i < 4; i++) {
        int x = 10 + i * 56, on = ui.row == i; rbox(x, y + 40, 53, 42, on ? HOT : soft(INK, 3)); txc(x + 26, y + 45, &FONT_XS, i == 0 && CUR->level >= MAXLV ? "Top level" : i == 3 && G.jam ? "Remove" : N[i], on ? DARK : INK);
        m[0] = 0; if (i == 0 && CUR->level < MAXLV) { catn(m, TYPES[CUR->type].price); cat(m, " coins"); } if (i == 1 && !CUR->fast) { catn(m, fast_cost(CUR)); cat(m, " coins"); } if (i == 1 && CUR->fast) cat(m, CUR->speed == SP_TWO ? "On" : "Off"); if (i == 2) cat(m, "Free"); if (i == 3) { cat(m, "+"); catn(m, game_sell_value(&G, ui.cur)); }
        if (G.jam && m[0] >= '0' && m[0] <= '9') { m[0] = 0; cat(m, "Free"); }
        if (G.jam && i == 3) m[0] = 0;
        txc(x + 26, y + 61, &FONT_XS, m, on ? DARK : INK);
    }
}
static void page_seq(int32_t st)
{
    const tower_t *t = CUR; int L = t->len, cols = L < 8 ? L : 8, rows = L / cols, cw = 220 / cols, h = rows < 2 ? 34 : rows < 4 ? 26 : 21, i, c = 0, rest = 4, at = -1; char m[80]; stream_t *s = game_fighting(&G);
    m[0] = 0; cat(m, TH->tower[t->type]); cat(m, " sequencer"); pane(24, 172, m); m[0] = 0; catn(m, L); cat(m, " steps"); txr(226, 28, &FONT_B, m, HOT);
    for (i = 0; !s && i < NSTREAM; i++) if (G.s[i].used && G.s[i].ghost && st >= G.s[i].start + SLOT_XYP[ui.cur][2] * Q) s = &G.s[i];
    if (s) { int32_t q = st - s->start - SLOT_XYP[ui.cur][2] * Q; if (q >= 0) at = (int)(seq_at(s, t, q) % L); }
    TX(13, 46, XS, t->speed == SP_HALF ? "One step every second monster" : t->speed == SP_TWO ? "Two steps for each monster" : "One step for each monster", soft(INK, 11));
    for (i = 0; i < L; i++) {
        int x = 10 + i % cols * cw, y = 63 + i / cols * (h + 3), on = t->pat[i]; char v[8];
        rbox(x, y, cw - 3, h, on ? HOT : soft(INK, i % 4 ? 2 : 4));
        if (i == at) ring(x, y, cw - 3, h, 2, C_WHITE); else if (i == ui.step0) ring(x, y, cw - 3, h, 1, INK);
        if (on) note_name(on, v); else { v[0] = 0; catn(v, i + 1); }
        txc(x + (cw - 3) / 2, y + (h - 15) / 2, &FONT_XS, v, on ? DARK : soft(INK, 8));
        if (on) { int q = pat_charge(t, i), z, nh = pat_hits(t, i); c++; if (q > rest) rest = q; for (z = 0; nh > 1 && z < nh; z++) cv_rect(x + (cw - 3) / 2 - nh * 2 + z * 4 + 1, y + h - 5, 3, 3, DARK); }
    }
    m[0] = 0;
    if (ui.rec) cat(m, "Recording: play the keys"); else if (!c) cat(m, "No steps on: silent");
    else if (G.jam || rest <= 4) { catn(m, c); cat(m, " of "); catn(m, L); cat(m, " steps on"); }
    else { cat(m, "After a rest it hits x"); catn(m, rest / 4); if (rest & 2) cat(m, ".5"); }
    TX(13, 178, XS, m, ui.rec ? RGB(255, 138, 122) : INK);
}
static void page_glo(void)
{
    static const char *const N[NGLO] = {"Theme", "Tempo", "Scale", "Key", "Sounds", "Difficulty", "MIDI clock", "Load song", "Leave game"}; int i; char v[24];
    static const char *const CK[3] = {"Off", "Follow", "Send"};
    pane(24, 172, "Global"); v[0] = 0; catn(v, (int32_t)plat_cpu_pct()); cat(v, "% CPU"); txr(226, 28, &FONT_XS, v, soft(INK, 8));
    for (i = 0; i < NGLO; i++) {
        int y = 43 + i * 17, on = ui.row == i;
        v[0] = 0; rbox(11, y, 218, 16, on ? HOT : soft(INK, 2)); TX(19, y, S, N[i], on ? DARK : INK);
        switch (i) {
        case GL_THEME: cat(v, TH->name); break;
        case GL_TEMPO: catn(v, following() ? (int32_t)(ENG_FS * 15.0f / clk_len + 0.5f) : bpm()); cat(v, following() ? " MIDI" : " BPM"); break;
        case GL_SCALE: cat(v, SCALE[set.scale].n); break;
        case GL_KEY: cat(v, NN[set.key]); break;
        case GL_SOUNDS: cat(v, set.hits ? "Hits only" : "Always"); break;
        case GL_DIFF: cat(v, DIFFS[set.diff].name); break;
        case GL_CLOCK: cat(v, CK[set.clock]); if (set.clock == CK_FOLLOW && !following()) cat(v, ": waiting"); break;
        case GL_LOAD: cat(v, "SEL"); break;
        default: cat(v, ui.confirm ? "Sure? SEL" : "SEL");
        }
        txr(220, y, &FONT_B, v, on ? DARK : HOT);
    }
}
static void page_bank(void)              /* the 20 songs, five a row */
{
    int i; char m[80];
    pane(24, 172, ui.load ? "Load a song" : "Save this song");
    txr(226, 28, &FONT_XS, ui.load ? "SEL: load" : "SEL: save", soft(INK, 11));
    for (i = 0; i < NSONG; i++) {
        int x = 10 + i % 5 * 44, y = 46 + i / 5 * 37, on = ui.song == i, u = song[i].used; uint16_t c = on ? DARK : u ? INK : soft(INK, 7);
        rbox(x, y, 42, 34, on ? HOT : soft(INK, u ? 4 : 1)); m[0] = 0; catn(m, i + 1); txc(x + 21, y + 1, &FONT_B, m, c);
        if (u) { m[0] = 0; if (song[i].jam) cat(m, "Jam"); else { cat(m, "Wave "); catn(m, song[i].wave + 1); } txc(x + 21, y + 17, &FONT_XS, m, c); cv_rect(x + 4, y + 4, 5, 5, THEMES[song[i].theme].hot); }
        else txc(x + 21, y + 17, &FONT_XS, "empty", c);
    }
}
static void solo_band(void)              /* the boss's phrase: its notes as they are played, and as they are answered */
{
    int i, L = G.solo.len, x0 = 120 - L * 13, ans = G.solo.state == 2; uint32_t now = plat_ms(); char v[8];
    ring(2, 174, 236, 25, 2, ans ? HOT : TH->line); rbox(4, 175, 232, 23, TH->panel);
    TX(9, 179, XS, ans ? "YOU" : "BOSS", ans ? HOT : INK);
    for (i = 0; i < L; i++) {
        int done = ans && i < G.solo.at, now_ = !ans && now < ui.solo_until && ui.solo_i == i;
        rbox(x0 + i * 26, 177, 24, 19, done || now_ ? HOT : soft(INK, 3));
        if (done) { note_name(solo_note(G.solo.notes[i]), v); v[1] = v[1] == '#' ? '#' : 0; v[2] = 0; txc(x0 + i * 26 + 12, 179, &FONT_B, v, DARK); }
        else if (!now_) disc(x0 + i * 26 + 12, 186, 2, soft(INK, 9), 16);
    }
    if (ans) txr(232, 179, &FONT_XS, game_reach(&G, ui.cur, step_seen()) && CUR->on ? "in reach" : "too far", soft(INK, 11));
}
static void title(void)
{
    static const char *const N[4] = {"Continue", "Start with a beat", "Empty map", "Jam: no monsters"}; int i, n = ui.has_disk ? 4 : 3; uint32_t ms = plat_ms(); uint16_t p[16];
    cv_rect(0, 0, 240, 20, TH->panel); cv_rect(0, 200, 240, 40, TH->panel); map_draw(); veil(0, 20, 240, 180, TH->panel, 9);
    { const spr_t *L = &SPR[SP_LOGO]; for (i = 0; i < 16; i++) { uint32_t c = swap16(SPR_PAL[L->pal][i]), a = (c >> 5 & 63u) / 4u; p[i] = mix16(swap16(TH->panel), swap16(HOT), a > 14u ? 16u : a); } spr(120, 38, SP_LOGO, p, 0, 16); }
    txc(120, 64, &FONT_S, "Your defence is the song", INK);
    { static const uint8_t CX[4] = {8, 65, 115, 183}, CW[4] = {54, 47, 65, 49}; for (i = 0; i < 4; i++) chip(CX[i], 86, CW[i], 22, THEMES[i].name, i == set.theme); }
    for (i = 0; i < n; i++) { rbox(50, 113 + i * 21, 140, 19, ui.title == i ? HOT : soft(INK, 4)); txc(120, 114 + i * 21, &FONT_B, N[i + 4 - n], ui.title == i ? DARK : INK); }
    for (i = 0; i < 10; i++) { int x = (int)((i * 27u + 5400u - (ms / 22u) % 270u) % 270u) - 14, f = (int)(ms / 130u + (uint32_t)i) & 3, hop = (f & 1) * 2; spr(x, 210 - hop, SP_MON + (set.theme * 10 + i) * 4 + f, 0, 1, 16); }
    txc(120, 224, &FONT_XS, "PRESET: theme   SELECT: choose   PLAY: start", soft(INK, 12));
}
static void endcard(void)
{
    char m[80]; int win = ui.card;
    veil(0, 20, 240, 180, TH->panel, 12); m[0] = 0;
    if (win) cat(m, "You kept time"); else { cat(m, "The "); cat(m, TH->home); cat(m, " fell"); }
    txc(120, 66, &FONT_L, m, HOT); m[0] = 0;
    if (win) { cat(m, "Wave "); catn(m, G.wave); cat(m, " beaten. The whole band is back"); } else { cat(m, "Wave "); catn(m, G.wave + 1); cat(m, ", "); catn(m, G.kills); cat(m, " monsters beaten"); }
    txc(120, 102, &FONT_S, m, INK); chip(50, 128, 140, 28, win ? "PLAY: keep going" : "PLAY: retry this wave", 1);
}
static void draw(void)
{
    int32_t st = step_seen();
    cv_begin(240, 240, TH->panel);
    if (ui.page == PG_TITLE) title();
    else {
        effects_(st); field(st);
        if (shake) shake--;
        if (ui.page == PG_SHOP) page_shop();
        if (ui.page == PG_EDIT) page_edit();
        if (ui.page == PG_SEQ) page_seq(st);
        if (ui.page == PG_GLO) page_glo();
        if (ui.page == PG_BANK) page_bank();
        if (G.solo.state && ui.page == PG_HOME) solo_band();
        hud(st);
        if (shake & 2) ring(0, 20, 240, 180, 3, RGB(255, 80, 70));
        if (G.phase == PH_OVER || ui.card) endcard();
        if (ui.paused) { veil(0, 20, 240, 180, TH->panel, 10); txc(120, 84, &FONT_L, "Paused", HOT); txc(120, 120, &FONT_S, "PLAY to carry on", INK); }
    }
    send_rows();
}

/* --------------------------------------------------------------- contract --- */
void app_init(void)
{
    eng_init(dly_mem, rv_mem, str_mem_);
    if (plat_store_load(OBJ_SETTINGS, &set, sizeof set) != (int)sizeof set || set.magic != SET_MAGIC || set.theme > 3 || set.key > 11 || set.hits > 1 || set.diff >= NDIFF || set.clock > CK_SEND || set.scale > 5 || set.tempo < -50 || set.tempo > 100) {
        set.magic = SET_MAGIC; set.theme = 0; set.key = 0; set.scale = 0; set.hits = 0; set.diff = DF_NORMAL; set.clock = 0; set.tempo = 0;
    }
    save_load();
    ui.moving = 0xFF; ui.shop = 1; ui.cur = 8; ui.page = PG_TITLE;
    game_new(&G, 0, set.diff);
}
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12) { sync_render(); eng_render(lr, n, master_q12); }
void app_panic(void) { eng_quiet(); }
void app_ui_init(void)
{
    uint32_t i;
    touch_on(1); map_load(set.theme); eng_room(set.theme); for (i = 0; i < 240u; i++) row_h[i] = 0;
    lcd_fill(0, 0, 240, 240, TH->panel); clk_s = 0; clk_f = eng_now(); retime(); ui.booted = 1;
}
void app_input_only(void) { input(); run_rules(); }
void app_frame(void)
{
    input(); run_rules(); draw(); run_rules();
    if (ann_on() && ann_where()) ann_say(ui.page == PG_TITLE ? "KEEP TIME" : ui.msg, 0, ANN_NOW);
    ann_tick(plat_ms());
}
#ifdef PLAT_HOST
int app_expect(const char *what, int *got)
{
    if (!strcmp(what, "page")) *got = ui.page; else if (!strcmp(what, "phase")) *got = G.phase; else if (!strcmp(what, "wave")) *got = G.wave;
    else if (!strcmp(what, "coins")) *got = G.coins; else if (!strcmp(what, "hearts")) *got = G.hearts; else if (!strcmp(what, "kills")) *got = G.kills;
    else if (!strcmp(what, "towers")) *got = game_towers(&G); else if (!strcmp(what, "theme")) *got = set.theme; else if (!strcmp(what, "len")) *got = CUR->len; else if (!strcmp(what, "hits")) *got = set.hits; else if (!strcmp(what, "speed")) *got = CUR->speed; else if (!strcmp(what, "fast")) *got = CUR->fast;
    else if (!strcmp(what, "jam")) *got = G.jam; else if (!strcmp(what, "shots")) *got = G.shots; else if (!strcmp(what, "paused")) *got = ui.paused; else if (!strcmp(what, "cur")) *got = ui.cur;
    else if (!strcmp(what, "voices")) *got = eng_voices(); else if (!strcmp(what, "disk")) *got = ui.has_disk;
    else if (!strcmp(what, "off")) { int i; for (*got = 0, i = 0; i < NSLOT; i++) *got += G.t[i].on && G.t[i].off; }
    else if (!strcmp(what, "nhits")) *got = pat_hits(CUR, ui.step0); else if (!strcmp(what, "diff")) *got = set.diff;
    else if (!strcmp(what, "bpm")) *got = following() ? (int)(ENG_FS * 15.0f / clk_len + 0.5f) : (int)bpm(); else if (!strcmp(what, "follow")) *got = following();
    else if (!strcmp(what, "solo")) *got = G.solo.state; else if (!strcmp(what, "card")) *got = ui.card; else if (!strcmp(what, "songs")) { int i; for (*got = 0, i = 0; i < NSONG; i++) *got += song[i].used; }
    else if (!strcmp(what, "step")) *got = (int)(step_seen() / Q % 16); else if (!strcmp(what, "tempo")) *got = set.tempo;
    /* (tests' own hands: a full band; a wave; the boss answered) */
    else if (!strcmp(what, "cheat")) { int i; G.coins = 9000; for (i = 0; i < 40; i++) if (game_place(&G, i, i & 7, 0, 1)) G.t[i].level = (uint8_t)(1 + i % 3); *got = 1; }
    else if (!strncmp(what, "goto", 4)) { int i; wave_t w; G.wave = atoi(what + 4); w = game_wave(G.wave, G.diff); for (i = 0; i < NSTREAM; i++) if (G.s[i].used && G.s[i].ghost) { lay(&G.s[i], &w); { int j; for (j = 0; j < NSLOT; j++) G.s[i].next[j] = -1; } } retime(); *got = 1; }
    else if (!strcmp(what, "type")) *got = CUR->on ? CUR->type : -1; else if (!strcmp(what, "preset")) *got = ui.page == PG_SHOP ? ui.preset : CUR->preset; else if (!strcmp(what, "shop")) *got = ui.shop; else if (!strcmp(what, "note")) *got = CUR->note;
    else if (!strcmp(what, "gift")) { G.coins += 100; *got = 1; }
    else if (!strcmp(what, "answer")) { int i, k; *got = 0; for (i = 0; i < NSLOT && G.solo.state == 2; i++) if (G.t[i].on && game_reach(&G, i, step_seen())) { ui.cur = (uint8_t)i; for (k = 0; k < 8 && G.solo.state == 2; k++) piano((solo_note(G.solo.notes[G.solo.at]) - 53), 100); *got = G.solo.state == 0; break; } }
    else return 0;
    return 1;
}
#endif
