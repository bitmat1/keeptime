/* SPDX-License-Identifier: MPL-2.0 */
/* Keep Time's rules: no drawing, no sound, no clock. The same rules as web/core.js (host/parity.sh checks they play
 * alike). Time is in steps (sixteenth notes) as Q8 fixed point: 256 = one step. */
#pragma once
#include <stdint.h>

#define Q 256
#define PATH_N 48                      /* squares on the path: three bars */
#define NSLOT 59                       /* build squares: all the others but the castle's, row by row, left to right */
#define NTYPE 8
#define MAXPAT 32
#define NSTREAM 4
#define MAXMON 64
#define NGAP 6
#define HEARTS 10
#define MAXLV 3
#define FILL 4                         /* empty places between the last wave's crowd and its boss */
#define MAXSOLO 8

enum { PR_TONE, PR_DECAY, PR_LEVEL, PR_PAN, PR_ATTACK, PR_HOLD, PR_PUNCH, PR_DRIVE, PR_RATE, PR_VIB, PR_WOB, PR_ECHO,
       PR_VERB, NPR };
enum { T_ARMOUR = 1, T_SHIELD = 2, T_DODGE = 4, T_SHARE = 8, T_SWARM = 32, T_HEAL = 64, T_MUTE = 128 };
enum { SP_HALF, SP_ONE, SP_TWO };      /* a step every second monster, every monster, twice a monster */
enum { PH_BUILD, PH_WAVE, PH_OVER };
enum { DF_NORMAL, DF_EASY, DF_HARD, NDIFF };

typedef struct {                       /* a tower: this is what is saved, byte by byte (64 bytes) */
    uint8_t on, type, level, engine, preset, note, len, arp;
    uint8_t p[NPR];                    /* the sound, 0..100 each */
    uint8_t pat[MAXPAT];               /* the sequencer: a MIDI note a step, 0 = rest */
    uint8_t speed;                     /* SP_*: sequencer steps against passing monsters */
    uint8_t fast;                      /* double speed bought */
    uint8_t hits[MAXPAT / 4];          /* each step's hits, less one: 2 bits a step */
    uint8_t off;                       /* switched off by the player: silent, no shots */
} tower_t;

typedef struct { uint8_t price, dmg, engine, preset, note, pat; const char *job; } type_t;
typedef struct {                       /* a wave, worked out (game_wave) */
    uint8_t n, ng, gap[NGAP], tot;     /* monsters; the squares between them, repeating (the wave's rhythm), their sum */
    uint8_t type, trick, boss, shields; int32_t hp, pay, bonus; const char *tip;
} wave_t;
typedef struct { const char *name; uint8_t hp, solo; int16_t coins; } diff_t;   /* health %, a solo's notes, coins */
typedef struct {
    float hp, max;
    int32_t die, hit;                  /* when it fell, when it was last hit (Q8 steps) */
    uint8_t alive, in, armour, shield, dodge, fog, mute, seg;
} mon_t;
typedef struct {                       /* a line of marchers: a wave's monsters, or the ghosts that keep the tune going */
    uint8_t used, ghost, type, trick, done, ng, gap[NGAP], pre[NGAP], tot;
    int8_t head;                       /* the boss's first segment, or -1 */
    int16_t wave, pay;
    int32_t start, count;              /* count: INT32_MAX for endless ghosts */
    int32_t next[NSLOT];               /* each tower's next sequencer step; -1 = work it out */
    uint8_t sub[NSLOT];                /* and which of its hits */
    int32_t arrive, heal, solo;        /* solo: the boss's next cue, or -1 */
    mon_t *m;
} stream_t;

typedef struct {
    int32_t coins, hearts, wave, phase, kills, shots, diff;
    int32_t jam;                       /* a jam: no waves, everything free, only the marching notes */
    uint32_t rng;
    struct { uint8_t state, len, at, notes[MAXSOLO]; } solo;   /* state 0 none, 1 the boss plays, 2 it listens */
    tower_t t[NSLOT];
    uint8_t mute[NSLOT];               /* silenced by a monster: notes to play by hand before it wakes */
    int32_t quiet[NSLOT], lastman[NSLOT];
    stream_t s[NSTREAM];
    int32_t step;                      /* everything up to here has happened */
} game_t;

enum { EV_SHOT, EV_GHOST, EV_MUTED, EV_MISS, EV_CLINK, EV_KILL, EV_MUTE, EV_LEAK, EV_CLEAR, EV_OVER, EV_WIN,
       EV_MANUAL, EV_WAKE, EV_WAKING, EV_SOLO, EV_SOLO_GO, EV_SOLO_END, EV_SOLO_WIN };
/* sub: which of a step's hits. EV_CLEAR and EV_WIN: k the bonus. EV_SOLO: k which note, note its degree 0..5 */
typedef struct { uint8_t type, slot, note, sub; int16_t k, si; int32_t step; } gev_t;
enum { AN_NONE, AN_FAR, AN_WRONG, AN_RIGHT, AN_WON };   /* game_answer */

extern const type_t TYPES[NTYPE];
extern const diff_t DIFFS[NDIFF];
extern const uint8_t PATH_XY[PATH_N][2];   /* column, row */
extern const uint8_t SLOT_XYP[NSLOT][3];   /* column, row, the path step it fires at */

void game_event(const gev_t *e);       /* the app's: called for everything that happens */

wave_t game_wave(int32_t w, int diff);   /* w 0 = the first; after the tenth the monsters come round again, harder */
void game_new(game_t *g, int32_t step, int diff);
void game_ghosts(game_t *g, int32_t start);
int game_place(game_t *g, int slot, int type, int note, int free_);
int game_upgrade(game_t *g, int slot);
int game_sell_value(const game_t *g, int slot);
int game_sell(game_t *g, int slot);
int game_move(game_t *g, int from, int to);
int game_towers(const game_t *g);
int type_of(int engine);              /* each tower has one engine of its own, so an engine names its tower */
void pat_len(tower_t *t, int len);
void pat_every(tower_t *t, int n, int off);
static inline int pat_hits(const tower_t *t, int i) { return (t->hits[i >> 2] >> (i & 3) * 2 & 3) + 1; }
void pat_set_hits(tower_t *t, int i, int h);   /* h 1..4 */
int game_speed(game_t *g, int slot, int sp);   /* 1 set; 0: double speed not bought */
static inline int fast_cost(const tower_t *t) { return TYPES[t->type].price; }
int game_fast(game_t *g, int slot);    /* buys double speed */
int pat_charge(const tower_t *t, int32_t k);   /* quarters: 4 = a plain shot; each monster let by adds 2, up to 16 */
float game_damage(const game_t *g, int slot, int32_t k);   /* k < 0: without the charge */
int game_start(game_t *g);
stream_t *game_fighting(game_t *g);
int32_t spawn_q(const stream_t *s, int32_t k);
int32_t first_at(const stream_t *s, int32_t d);   /* the first marcher d steps in, or later */
int32_t seq_at(const stream_t *s, const tower_t *t, int32_t d);   /* the sequencer step reached d (Q8) after the first marcher */
static inline int32_t pos_q(const stream_t *s, int32_t k, int32_t step) { return step - s->start - spawn_q(s, k); }
int game_manual(game_t *g, int slot, int32_t step, int in_time);   /* 1 hit, 2 it woke, 0 nothing */
int game_reach(game_t *g, int slot, int32_t step);   /* the boss is near enough for this tower to answer */
int game_answer(game_t *g, int slot, int32_t step, int right);   /* AN_*: a key played while the boss listens */
void game_advance(game_t *g, int32_t to);
