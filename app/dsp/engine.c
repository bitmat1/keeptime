/* SPDX-License-Identifier: MPL-2.0 */
/* The sound engine (engine.h). fmath.h, the reverb's 16-bit float lines and its comb layout come from FractalScope.
 * Single precision and 32-bit integers only (fm1-base's rule for this chip). */
#define F_ALL_INLINE
#include "fmath.h"
#include "engine.h"
#ifndef SOUND_TEST
#include "plat.h"
#endif
#ifdef PLAT_RAM_CODE
#define HOT PLAT_RAM_CODE __attribute__((noinline))
#else
#define HOT __attribute__((noinline))
#define PLAT_FAR(fn) (&(fn))
#endif
#define AI static inline __attribute__((always_inline))
#define CH 32                          /* a chunk: envelopes, sweeps and filters move once in this many frames */
#define NQ 64u
#define NP 48

const char *const ENG_NAME[ENG_N] = {"DRUM", "ANALOG", "FM6", "PHYS", "VOICE", "LOFI", "GRAIN", "PHASE"};
const char *const ENG_PRESET[ENG_N][ENG_P] = {
    {"Kick", "Snare", "Hi-hat", "Tom", "Deep kick", "Rimshot", "Clap", "Open hat", "Cowbell", "Conga", "Woodblock", "Shaker"},
    {"Bass", "Square", "Pad", "Acid", "Brass", "Sub", "Strings", "Stab"},
    {"Bell", "E-piano", "Brass", "Wood", "Organ", "Glass", "Bass", "Gong"},
    {"String", "Marimba", "Harp", "Koto", "Kalimba", "Glocken", "Banjo", "Upright"},
    {"Aah", "Ooh", "Eeh", "Yoi", "Oh", "Choir", "Wow", "Robot"},
    {"Pulse", "Triangle", "Zap", "Arcade", "Chirp", "Coin", "Minor", "Crunch"},
    {"Cloud", "Breath", "Shimmer", "Rain", "Bubbles", "Swarm", "Frost", "Wind"},
    {"Lead", "Reso", "Clav", "Sweep", "Nasal", "Bite", "Hollow", "Growl"}};
const uint8_t ENG_NP[ENG_N] = {12, 8, 8, 8, 8, 8, 8, 8};
const uint8_t DRUM_NOTE[ENG_P] = {48, 60, 72, 48, 48, 72, 60, 72, 72, 60, 72, 72};
enum { W_SIN, W_TRI, W_SAW, W_SQR };
enum { F_LP, F_HP, F_BP };

typedef struct { float ph, inc, amp, k; int32_t from; uint8_t w; } osc_t;   /* k: its own fade a chunk; from: chunks to wait */
typedef struct { float a, b; } svf_t;
typedef struct {
    uint8_t on, slot, nosc, fm, str, form, step_n;
    int32_t age;                       /* chunks since it began */
    osc_t o[4];
    float vel, env, env_k, atk, hold;  /* env 0..1; atk a chunk's rise; hold: chunks */
    float pm, pm_k; int32_t pm_n;      /* the pitch sweep: a ratio falling to 1 over pm_n chunks */
    float step[4]; int32_t step_len;   /* the arcade arpeggio */
    float fmph, fminc, fmi, fmk, fmlo; /* the modulator: its index falls to fmlo */
    float nz, nzk, ncut, nq; uint8_t nmode; svf_t ns;   /* noise: level, its fade, its own filter */
    float nz0, nzk2; int32_t nrep, nrep_len;   /* a clap: the noise starts nrep times more, nrep_len chunks apart, then fades by nzk2 */
    float cut, cutk, q, wob, vib, lph, linc; int32_t cut_n; svf_t f;
    float fc[3], fa[3]; svf_t fs[3];   /* the voice engine's formants */
    float *line, lp, ap, apc, damp; uint32_t ln, lat;
    float drive, gl, gr, echo, verb, last;
} voice_t;

static voice_t V[ENG_NV];
static float *str_mem;
static int16_t *dly, *rv;
static uint32_t dw, rv_at[8], frames, seed = 22222u;
static float d_acc, d_lp, d_time = 11025.0f, d_time_to = 11025.0f, r_acc, rv_lp[4], r_l0, r_l1, r_r0, r_r1, d_o0, d_o1, rv_g = 0.8f, gain_now;
static uint32_t half;
static eng_note_t Qn[NQ], pend[NP];
static volatile uint32_t q_w, q_r, quiet_req;
static int npend;

int eng_play(const eng_note_t *n)
{
    uint32_t w = q_w;
    if (w - q_r >= NQ) return 0;
    Qn[w % NQ] = *n;
    __asm__ volatile("" ::: "memory");
    q_w = w + 1u;
    return 1;
}
uint32_t eng_now(void) { return *(volatile uint32_t *)&frames; }
void eng_tempo(float bpm) { float t = 22050.0f * 45.0f / bpm; d_time_to = t > (float)(ENG_DLY_N - 8u) ? (float)(ENG_DLY_N - 8u) : t; }
void eng_room(int t) { static const float G[4] = {0.84f, 0.72f, 0.89f, 0.64f}; rv_g = G[t & 3]; }
void eng_quiet(void) { quiet_req = 1; }
int eng_voices(void) { int i, n = 0; for (i = 0; i < ENG_NV; i++) n += V[i].on; return n; }

AI float rnd(void) { seed = seed * 1664525u + 1013904223u; return (float)(int32_t)seed * (1.0f / 2147483648.0f); }
static float hz(float n) { return 440.0f * f_exp2((n - 69.0f) * (1.0f / 12.0f)); }
#define SEC(s) ((s) * (ENG_FS / (float)CH))                /* seconds to chunks */
static float fade(float from, float to, float s) { return f_pow(to / from, 1.0f / f_max(SEC(s), 1.0f)); }

/* 16-bit float lines (FractalScope's rv_q / rv_f): a tail falls at its rate all the way down */
typedef union { float f; uint32_t u; } bits_t;
AI int16_t rv_q(float x)
{
    bits_t v; uint32_t s, h; int32_t e;
    v.f = x; s = (v.u >> 16) & 0x8000u; e = (int32_t)((v.u >> 23) & 0xFFu) - 96;
    if (e <= 0) return (int16_t)s;
    if (e > 31) return (int16_t)(s | 0x7FFFu);
    h = ((uint32_t)e << 10 | (v.u & 0x7FFFFFu) >> 13) + ((v.u >> 12) & 1u);
    return (int16_t)(s | (h > 0x7FFFu ? 0x7FFFu : h));
}
AI float rv_f(int16_t q)
{
    bits_t v; uint32_t h = (uint16_t)q;
    if (!(h & 0x7FFFu)) return 0.0f;
    v.u = (h & 0x8000u) << 16 | (((h >> 10) & 31u) + 96u) << 23 | (h & 0x3FFu) << 13;
    return v.f;
}

void eng_init(int16_t *d, int16_t *r, float *s)
{
    uint32_t i;
    dly = d; rv = r; str_mem = s;
    for (i = 0; i < ENG_DLY_N; i++) d[i] = 0;
    for (i = 0; i < ENG_RV_N; i++) r[i] = 0;
    for (i = 0; i < ENG_NV; i++) V[i].on = 0;
}

static osc_t *osc(voice_t *v, int w, float f, float amp)
{
    osc_t *o = &v->o[v->nosc++];
    o->ph = 0.0f; o->inc = f / ENG_FS; if (o->inc > 0.45f) o->inc = 0.45f;
    o->amp = amp; o->k = 1.0f; o->from = 0; o->w = (uint8_t)w;
    return o;
}
static void noise(voice_t *v, int mode, float cut, float q, float lvl, float secs)
{
    v->nmode = (uint8_t)mode; v->ncut = cut; v->nq = q; v->nz = lvl; v->nzk = secs > 0.0f ? fade(1.0f, 0.001f, secs) : 1.0f;
}
static void sweep(voice_t *v, float ratio, float secs) { v->pm = ratio; v->pm_n = (int32_t)SEC(secs) + 1; v->pm_k = f_pow(1.0f / ratio, 1.0f / (float)v->pm_n); }
static void cutfall(voice_t *v, float a, float b, float secs) { a = f_clamp(a, 40.0f, 16000.0f); b = f_clamp(b, 40.0f, 16000.0f); v->cut = a; v->cut_n = (int32_t)SEC(secs) + 1; v->cutk = f_pow(b / a, 1.0f / (float)v->cut_n); }
static void pluck(voice_t *v, int vi, float f, float bright, float t60)
{
    float P = ENG_FS / f - 0.5f, x = 0.0f, d; uint32_t i, n;
    while (P > (float)(ENG_STR_N - 2u)) P *= 0.5f;       /* below the line's reach: an octave up */
    n = (uint32_t)(P - 0.3f); d = P - (float)n;
    v->line = str_mem + (uint32_t)vi * ENG_STR_N; v->ln = n; v->lat = 0; v->lp = v->ap = 0.0f; v->str = 1;
    v->apc = (1.0f - d) / (1.0f + d); v->damp = f_pow(0.001f, 1.0f / (f * t60));
    for (i = 0; i < n; i++) { x += (rnd() - x) * bright; v->line[i] = x * 0.8f * f_rsqrt(bright); }
}

static void start(const eng_note_t *e)   /* a note takes a voice: a free one, else the quietest */
{
    static const float FM[8][3] = {{730, 1090, 2440}, {300, 870, 2240}, {270, 2290, 3010}, {270, 2290, 3010}, {470, 800, 2700}, {650, 1080, 2650}, {300, 870, 2240}, {520, 1700, 2500}};
    int i, best = 0, E = e->engine & 7, P = e->preset < ENG_NP[E] ? e->preset : 0;
    float lv = 1e9f, f = hz((float)e->note), tone = (float)e->p[0], dec, atk, punch = (float)e->p[6] * 0.01f, cut, len, peak = 0.42f, pan, lvl, slow = 0.0f;   /* slow: the least attack, seconds */
    voice_t *v;
    for (i = 0; i < ENG_NV; i++) { float x = V[i].on ? V[i].last : -1.0f; if (x < lv) { lv = x; best = i; } }
    if (V[best].on && V[best].last > (float)e->vel * (1.0f / 127.0f)) return;   /* all louder: this one is not heard */
    v = &V[best];
    { uint8_t *b = (uint8_t *)v; uint32_t n; for (n = 0; n < sizeof *v; n++) b[n] = 0; }
    dec = (float)e->p[1] * 0.01f; dec = 0.05f + dec * dec * 2.2f;
    atk = (float)e->p[4] * 0.01f; atk = 0.002f + atk * atk * 0.6f;
    v->slot = e->slot; v->vel = (float)e->vel * (1.0f / 127.0f); v->pm = 1.0f; v->pm_k = 1.0f; v->cutk = 1.0f; v->q = 0.8f; v->nzk = 1.0f;
    cut = f_min(16000.0f, 180.0f * f_exp2(tone * 0.066f)); v->cut = cut; len = dec;
    switch (E) {
    case 0:
        if (P == 0) { float b = 48.0f * f_exp2((float)(e->note - 48) / 24.0f); osc(v, W_SIN, b, 1.0f); sweep(v, 2.0f + punch * 6.0f, 0.05f + punch * 0.05f); noise(v, F_HP, 3000.0f, 0.6f, 0.3f, 0.015f); len = 0.12f + dec * 0.55f; peak = 0.95f; }
        if (P == 1) { float b = 185.0f * f_exp2((float)(e->note - 60) / 24.0f); osc(v, W_TRI, b, 0.8f)->k = fade(1.0f, 0.002f, 0.1f); sweep(v, 1.01f + punch, 0.04f); noise(v, F_HP, 1300.0f, 0.6f, 0.9f, 0.0f); len = 0.08f + dec * 0.3f; peak = 0.5f; }
        if (P == 2) { float b = 3300.0f * f_exp2((float)(e->note - 72) / 24.0f); v->cut = f_min(16000.0f, cut * 4.0f); osc(v, W_SQR, b, 0.1f); osc(v, W_SQR, b * 1.34f, 0.1f); osc(v, W_SQR, b * 1.79f, 0.1f); noise(v, F_HP, 7500.0f, 0.7f, 0.7f, 0.0f); len = 0.03f + dec * 0.16f; peak = 0.3f; }
        if (P == 3) { osc(v, W_SIN, f * 0.75f, 1.0f); sweep(v, 1.3f + punch, 0.09f); noise(v, F_BP, 900.0f, 1.0f, 0.08f, 0.0f); len = 0.12f + dec * 0.6f; peak = 0.7f; }
        if (P == 4) { osc(v, W_SIN, 41.0f * f_exp2((float)(e->note - 48) / 24.0f), 1.0f); sweep(v, 1.6f + punch * 2.4f, 0.06f); len = 0.35f + dec * 1.1f; peak = 0.95f; }
        if (P >= 5) {
            float b = f_exp2((float)(e->note - DRUM_NOTE[P]) / 24.0f), hi = f_min(16000.0f, cut * 4.0f);
            if (P == 5) { v->cut = hi; osc(v, W_TRI, 820.0f * b, 0.7f); osc(v, W_SQR, 1205.0f * b, 0.2f)->k = fade(1.0f, 0.01f, 0.03f); noise(v, F_HP, 3000.0f, 0.6f, 0.5f, 0.015f); len = 0.04f + dec * 0.06f; peak = 0.55f; }
            if (P == 6) { v->cut = hi; noise(v, F_BP, 1500.0f * b, 1.3f, 1.8f, 0.03f); v->nz0 = v->nz; v->nrep = 3; v->nrep_len = 15; v->nzk2 = fade(1.0f, 0.002f, 0.12f + dec * 0.25f); len = 0.15f + dec * 0.35f; peak = 0.6f; }
            if (P == 7) { v->cut = hi; osc(v, W_SQR, 3300.0f * b, 0.1f); osc(v, W_SQR, 4422.0f * b, 0.1f); osc(v, W_SQR, 5907.0f * b, 0.1f); noise(v, F_HP, 7000.0f, 0.7f, 0.7f, 0.0f); len = 0.2f + dec * 0.6f; peak = 0.26f; }
            if (P == 8) { v->cut = f_min(9000.0f, cut * 2.0f); osc(v, W_SQR, 540.0f * b, 0.5f); osc(v, W_SQR, 800.0f * b, 0.45f); len = 0.08f + dec * 0.3f; peak = 0.36f; }
            if (P == 9) { osc(v, W_SIN, 208.0f * b, 1.0f); osc(v, W_TRI, 330.0f * b, 0.25f)->k = fade(1.0f, 0.001f, 0.05f); sweep(v, 1.1f + punch * 0.5f, 0.03f); noise(v, F_BP, 1900.0f, 1.0f, 0.5f, 0.012f); len = 0.08f + dec * 0.35f; peak = 0.75f; }
            if (P == 10) { v->cut = hi; osc(v, W_SIN, 1050.0f * b, 1.0f); osc(v, W_SIN, 1610.0f * b, 0.4f)->k = fade(1.0f, 0.01f, 0.03f); sweep(v, 1.05f + punch * 0.4f, 0.01f); len = 0.05f + dec * 0.08f; peak = 0.6f; }
            if (P == 11) { v->cut = 16000.0f; noise(v, F_BP, 6500.0f * b, 1.2f, 1.6f, 0.0f); len = 0.05f + dec * 0.14f; peak = 0.45f; slow = 0.018f; }
        }
        break;
    case 1:
        v->q = P == 3 ? 9.0f : 2.2f; cutfall(v, cut * (0.8f + punch * 3.0f), f_max(90.0f, cut * 0.35f), 0.08f + dec * 0.5f);
        if (P == 0) { osc(v, W_SAW, f, 0.6f); osc(v, W_SIN, f * 0.5f, 0.7f); }
        if (P == 1) { osc(v, W_SQR, f, 0.5f); osc(v, W_SQR, f * 1.005f, 0.3f); }
        if (P == 2) { osc(v, W_SAW, f * 0.995f, 0.28f); osc(v, W_SAW, f, 0.28f); osc(v, W_SAW, f * 1.006f, 0.28f); osc(v, W_SAW, f * 1.5f, 0.15f); len = dec * 1.4f; }
        if (P == 3) osc(v, W_SAW, f, 0.8f);
        if (P == 4) { osc(v, W_SAW, f * 0.997f, 0.45f); osc(v, W_SAW, f * 1.003f, 0.45f); v->q = 1.3f; cutfall(v, cut * 0.35f, cut * (1.2f + punch), 0.1f); len = dec * 1.1f; slow = 0.02f; }
        if (P == 5) { osc(v, W_SIN, f, 0.8f); osc(v, W_SIN, f * 0.5f, 0.5f); osc(v, W_TRI, f * 2.0f, 0.1f); v->q = 0.8f; peak = 0.5f; }
        if (P == 6) { osc(v, W_SAW, f * 0.993f, 0.26f); osc(v, W_SAW, f, 0.26f); osc(v, W_SAW, f * 1.007f, 0.26f); osc(v, W_SAW, f * 2.0f, 0.14f); v->q = 0.9f; cutfall(v, cut * 1.2f, cut * 0.8f, 0.4f); len = dec * 1.7f; slow = 0.09f; }
        if (P == 7) { osc(v, W_SAW, f, 0.45f); osc(v, W_SAW, f * 1.4983f, 0.35f); osc(v, W_SQR, f * 0.5f, 0.25f); v->q = 1.8f; cutfall(v, cut * (1.5f + punch * 4.0f), cut * 0.4f, 0.07f); len = 0.05f + dec * 0.45f; }
        break;
    case 2: {
        static const float R[8][3] = {{3.5f, 3.0f, 0.5f}, {1.0f, 2.2f, 0.25f}, {1.0f, 4.0f, 0.6f}, {2.76f, 5.0f, 0.05f}, {2.0f, 0.9f, 3.0f}, {5.0f, 1.6f, 0.3f}, {2.0f, 3.4f, 0.12f}, {1.41f, 5.0f, 1.4f}},
            LN[8] = {1.6f, 1.0f, 1.0f, 1.0f, 1.2f, 1.4f, 0.8f, 2.0f};
        osc(v, W_SIN, f, 1.0f); v->fm = 1; v->fminc = f * R[P][0] / ENG_FS;
        v->fmi = R[P][1] * (0.2f + tone / 70.0f) * (1.0f / F_TWO_PI); v->fmlo = 0.05f / (R[P][0] * F_TWO_PI);
        v->fmk = fade(v->fmi, v->fmlo, R[P][2] * (1.0f + dec)); if (P == 1 && f < 1200.0f) osc(v, W_SIN, f * 14.0f, 0.03f);
        if (P == 4) { osc(v, W_SIN, f * 0.5f, 0.35f); osc(v, W_SIN, f * 3.0f, 0.2f); peak = 0.36f; } if (P == 6) osc(v, W_SIN, f * 0.5f, 0.4f);
        v->cut = 16000.0f; len = LN[P] * dec + 0.05f; break; }
    case 3:
        if (P == 1) { osc(v, W_SIN, f, 0.9f); osc(v, W_SIN, f * 3.93f, 0.5f)->k = fade(1.0f, 0.001f, 0.12f); osc(v, W_SIN, f * 9.2f, 0.2f)->k = fade(1.0f, 0.001f, 0.03f); }
        else if (P == 4) { osc(v, W_SIN, f, 0.9f); osc(v, W_SIN, f * 5.4f, 0.35f)->k = fade(1.0f, 0.001f, 0.07f); noise(v, F_BP, 2500.0f, 1.0f, 0.3f, 0.01f); }
        else if (P == 5) { osc(v, W_SIN, f, 0.7f); osc(v, W_SIN, f * 2.76f, 0.45f)->k = fade(1.0f, 0.001f, 0.6f); osc(v, W_SIN, f * 5.4f, 0.3f)->k = fade(1.0f, 0.001f, 0.2f); v->cut = 16000.0f; }
        else { static const float B[8] = {0.5f, 0.5f, 0.25f, 0.95f, 0.5f, 0.5f, 0.98f, 0.16f}, L[8] = {4.0f, 4.0f, 7.0f, 2.2f, 4.0f, 4.0f, 0.9f, 3.0f}; pluck(v, best, f, B[P], L[P]); peak = P == 7 ? 0.62f : 0.8f; if (P == 7) osc(v, W_SIN, f, 0.3f)->k = fade(1.0f, 0.01f, 0.4f); }
        len = 0.1f + dec * (P == 5 ? 1.8f : P == 6 ? 0.7f : 1.3f); break;
    case 4:
        if (P == 7) { osc(v, W_SQR, f, 0.5f); osc(v, W_SQR, f * 1.4983f, 0.25f); } else { osc(v, W_SAW, f, 0.5f); osc(v, W_SAW, f * 1.007f, 0.4f); }
        if (P == 5) { osc(v, W_SAW, f * 0.994f, 0.4f); osc(v, W_SAW, f * 2.003f, 0.3f); peak = 0.34f; slow = 0.06f; }
        v->form = (uint8_t)(1 + P);
        for (i = 0; i < 3; i++) { static const float A[3] = {3.0f, 1.7f, 0.9f}; v->fc[i] = FM[P][i]; v->fa[i] = A[i]; }
        len = 0.12f + dec * (P == 5 ? 1.7f : 1.2f); break;
    case 5:
        if (P == 0) { osc(v, W_SQR, f, 0.45f); if (punch > 0.55f) { v->step_n = 2; v->step[0] = 0.5f; v->step[1] = 1.0f; v->step_len = (int32_t)SEC(0.035f); } }
        if (P == 1) osc(v, W_TRI, f, 1.0f);
        if (P == 2) { osc(v, W_SQR, f * 0.5f, 0.4f); sweep(v, (3.0f + punch * 6.0f) * 2.0f, 0.16f); }
        if (P == 3) { osc(v, W_SQR, f, 0.4f); v->step_n = 4; v->step[0] = 1.0f; v->step[1] = 1.26f; v->step[2] = 1.5f; v->step[3] = 2.0f; v->step_len = (int32_t)SEC(0.045f); }
        if (P == 4) { osc(v, W_SQR, f, 0.4f); sweep(v, 0.6f - punch * 0.4f, 0.08f); }
        if (P == 5) { osc(v, W_SQR, f, 0.3f); osc(v, W_TRI, f, 0.4f); v->step_n = 2; v->step[0] = 0.75f; v->step[1] = 1.0f; v->step_len = (int32_t)SEC(0.07f); len = dec * 1.2f; }
        if (P == 6) { osc(v, W_SQR, f, 0.4f); v->step_n = 4; v->step[0] = 1.0f; v->step[1] = 1.1892f; v->step[2] = 1.4983f; v->step[3] = 2.0f; v->step_len = (int32_t)SEC(0.045f); }
        if (P == 7) { osc(v, W_SQR, f, 0.35f); osc(v, W_SQR, f * 0.5f, 0.2f); noise(v, F_BP, f_min(f * 5.0f, 9000.0f), 0.8f, 0.9f, 0.09f); }
        break;
    case 6:
        if (P == 1) noise(v, F_BP, f * 2.0f, 12.0f, 5.0f, 0.0f);
        else if (P == 7) { noise(v, F_BP, f, 5.0f, 4.0f, 0.0f); slow = 0.12f; }
        else if (P == 5) { for (i = 0; i < 4; i++) { osc_t *o = osc(v, W_SAW, f * (0.99f + 0.0065f * (float)i + rnd() * 0.002f), 0.3f); o->from = (int32_t)SEC((float)i * 0.03f + rnd() * 0.01f + 0.01f); } }
        else if (P == 4) { for (i = 0; i < 4; i++) { osc_t *o = osc(v, W_SIN, f * (1.6f + (float)(i * 5 & 3) * 0.45f + rnd() * 0.2f), 0.8f); o->from = (int32_t)SEC((float)i * 0.07f + 0.012f + rnd() * 0.01f); o->k = fade(1.0f, 0.002f, 0.06f + dec * 0.04f); } sweep(v, 0.5f, 0.3f); }
        else if (P == 6) { static const float H[4] = {2.0f, 3.01f, 4.02f, 6.05f}; for (i = 0; i < 4; i++) { osc_t *o = osc(v, W_SIN, f * H[i], 0.45f); o->from = (int32_t)SEC((float)i * 0.025f); o->k = fade(1.0f, 0.002f, 0.5f - (float)i * 0.09f + dec * 0.3f); } noise(v, F_HP, 8000.0f, 0.7f, 0.12f, 0.12f); v->cut = 16000.0f; }
        else {
            static const float H[4] = {1.0f, 2.0f, 3.0f, 1.5f};
            for (i = 0; i < 4; i++) { float r = P == 2 ? H[i] : P == 3 ? 2.0f + rnd() : 1.0f + rnd() * 0.01f; osc_t *o = osc(v, P == 3 ? W_TRI : W_SIN, f * r, 0.5f); o->from = (int32_t)SEC((float)i * 0.05f + 0.015f + rnd() * 0.015f); o->k = fade(1.0f, 0.002f, P == 3 ? 0.07f : 0.3f + dec * 0.4f); }
            noise(v, F_BP, f_min(f * 3.0f, 9000.0f), 3.0f, P == 3 ? 0.03f : 0.12f, 0.0f);
        }
        len = 0.3f + dec * 1.2f; break;
    default: {
        static const float A[8][3] = {{8.0f, 3.0f, 4.0f}, {10.0f, 1.2f, 10.0f}, {14.0f, 2.0f, 5.0f}, {1.5f, 12.0f, 7.0f}, {4.0f, 4.5f, 8.0f}, {24.0f, 4.0f, 3.0f}, {5.0f, 1.5f, 1.5f}, {1.2f, 5.0f, 6.0f}};
        float k = 0.4f + tone / 60.0f; v->q = A[P][2]; cutfall(v, f * A[P][0] * k, f_max(80.0f, f * A[P][1] * k), 0.06f + dec * (0.3f + punch * 0.5f));
        osc(v, P == 2 || P == 6 ? W_SQR : W_SAW, f, 0.5f); osc(v, W_SIN, f, 0.3f); if (P == 7) osc(v, W_SQR, f * 0.5f, 0.35f); if (P == 5) osc(v, W_SAW, f * 2.0f, 0.25f); break; }
    }
    lvl = peak * v->vel * (float)e->p[2] * (1.0f / 75.0f); pan = (float)e->p[3] * 0.01f;
    v->gl = lvl * f_cos_turn(pan * 0.25f) * 1.41f; v->gr = lvl * f_sin_turn(pan * 0.25f) * 1.41f; v->last = lvl;
    v->atk = 1.0f / f_max(1.0f, SEC(f_max(atk, slow))); v->hold = SEC((float)e->p[5] * 0.004f); v->env_k = fade(1.0f, 0.0014f, len);
    v->linc = 0.4f * f_exp2((float)e->p[8] * 0.05f) * (float)CH / ENG_FS; v->vib = (float)e->p[9] * 0.00052f; v->wob = (float)e->p[10] * 0.028f;
    v->drive = (float)e->p[7] * 0.16f; v->echo = (float)e->p[11] * 0.009f; v->verb = (float)e->p[12] * 0.010f;
    v->on = 1;
}

AI float blep(float p, float d) { if (p < d) { p /= d; return p + p - p * p - 1.0f; } if (p > 1.0f - d) { p = (p - 1.0f) / d; return p * p + p + p + 1.0f; } return 0.0f; }
AI float svf(svf_t *s, float x, float a1, float a2, float a3, float k, int mode)
{
    float v3 = x - s->b, v1 = a1 * s->a + a2 * v3, v2 = s->b + a2 * s->a + a3 * v3;
    s->a = 2.0f * v1 - s->a; s->b = 2.0f * v2 - s->b;
    return mode == F_LP ? v2 : mode == F_BP ? v1 * k : x - k * v1 - v2;
}
AI void coef(float hz_, float q, float *a1, float *a2, float *a3, float *k)
{
    float g = f_tan_pi(f_clamp(hz_, 20.0f, 17000.0f) * (1.0f / ENG_FS));
    *k = 1.0f / q; *a1 = 1.0f / (1.0f + g * (g + *k)); *a2 = g * *a1; *a3 = g * *a2;
}

/* one voice, m <= CH frames, added to the mix and to the effects' sends */
HOT static void run(voice_t *v, float *restrict L, float *restrict R, float *restrict E, float *restrict B, uint32_t m)
{
    float x[CH], a1, a2, a3, k, lfo, e0 = v->env, e1, pm = v->pm, c = v->cut;
    uint32_t i; int n;
    for (i = 0; i < m; i++) x[i] = 0.0f;
    v->lph += v->linc; if (v->lph >= 1.0f) v->lph -= 1.0f;
    lfo = f_sin_turn(v->lph); pm *= 1.0f + v->vib * lfo;
    if (v->step_n) { int32_t s = v->age / (v->step_len + 1); pm *= v->step[s >= v->step_n ? v->step_n - 1 : s]; }
    if (v->pm_n > 0) { v->pm *= v->pm_k; if (--v->pm_n == 0) v->pm = 1.0f; }
    for (n = 0; n < v->nosc; n++) {
        osc_t *o = &v->o[n];
        float ph = o->ph, inc = o->inc * pm, a = o->amp;
        if (o->from > 0) { o->from--; continue; }
        if (inc > 0.45f) inc = 0.45f;
        if (v->fm && n == 0) {
            float mp = v->fmph, mi = v->fminc * pm, ix = v->fmi;
            for (i = 0; i < m; i++) { x[i] += a * f_sin_turn(ph + ix * f_sin_turn(mp)); ph += inc; if (ph >= 1.0f) ph -= 1.0f; mp += mi; if (mp >= 1.0f) mp -= 1.0f; }
            v->fmph = mp; if (v->fmi > v->fmlo) v->fmi *= v->fmk;
        } else if (o->w == W_SIN) for (i = 0; i < m; i++) { x[i] += a * f_sin_turn(ph); ph += inc; if (ph >= 1.0f) ph -= 1.0f; }
        else if (o->w == W_TRI) for (i = 0; i < m; i++) { x[i] += a * (4.0f * f_abs(ph - 0.5f) - 1.0f); ph += inc; if (ph >= 1.0f) ph -= 1.0f; }
        else if (o->w == W_SAW) for (i = 0; i < m; i++) { x[i] += a * (2.0f * ph - 1.0f - blep(ph, inc)); ph += inc; if (ph >= 1.0f) ph -= 1.0f; }
        else for (i = 0; i < m; i++) { float q = ph + 0.5f; if (q >= 1.0f) q -= 1.0f; x[i] += a * ((ph < 0.5f ? 1.0f : -1.0f) + blep(ph, inc) - blep(q, inc)); ph += inc; if (ph >= 1.0f) ph -= 1.0f; }
        o->ph = ph; o->amp = a * o->k;
    }
    if (v->str) {
        float *ln = v->line, lp = v->lp, ap = v->ap, g = v->damp, apc = v->apc; uint32_t at = v->lat, N = v->ln;
        for (i = 0; i < m; i++) { float y = ln[at], s = 0.5f * (y + lp) * g, w; lp = y; w = s - apc * ap; ln[at] = apc * w + ap; ap = f_abs(w) < 1e-15f ? 0.0f : w; x[i] += y; if (++at >= N) at = 0; }
        v->lp = lp; v->ap = ap; v->lat = at;
    }
    if (v->nrep && v->age && v->age % v->nrep_len == 0) { v->nz = v->nz0; if (--v->nrep == 0) v->nzk = v->nzk2; }
    if (v->nz > 1e-4f) {
        float nz = v->nz; int md = v->nmode;
        coef(v->ncut, v->nq, &a1, &a2, &a3, &k);
        for (i = 0; i < m; i++) x[i] += nz * svf(&v->ns, rnd(), a1, a2, a3, k, md);
        v->nz *= v->nzk;
    }
    if (v->form) {
        float y[CH]; int j;
        for (i = 0; i < m; i++) y[i] = 0.0f;
        for (j = 0; j < 3; j++) {
            float fq = v->fc[j];
            if (v->form == 4 && j < 2) { float t = (float)v->age * ((float)CH / ENG_FS), u = t < 0.12f ? t * 8.333f : t < 0.32f ? 1.0f - (t - 0.12f) * 5.0f : 0.0f; fq += u * (j ? -1390.0f : 230.0f); }
            if (v->form == 7 && j < 2) { float t = (float)v->age * ((float)CH / ENG_FS) * 5.0f; if (t > 1.0f) t = 1.0f; fq += t * (j ? 220.0f : 430.0f); }
            coef(fq, 9.0f, &a1, &a2, &a3, &k);
            for (i = 0; i < m; i++) y[i] += v->fa[j] * svf(&v->fs[j], x[i], a1, a2, a3, k, F_BP);
        }
        for (i = 0; i < m; i++) x[i] = y[i];
    }
    if (v->cut_n > 0) { v->cut *= v->cutk; v->cut_n--; }
    if (v->wob > 0.0f) c *= f_exp2(v->wob * lfo);
    coef(c, v->q, &a1, &a2, &a3, &k);
    if (v->age * CH < 0 || e0 < 0.0f) e0 = 0.0f;
    if (v->atk > 0.0f) { e1 = e0 + v->atk; if (e1 >= 1.0f) { e1 = 1.0f; v->atk = 0.0f; } }
    else if (v->hold >= 1.0f) { v->hold -= 1.0f; e1 = e0; }
    else e1 = e0 * v->env_k;
    if (v->atk == 0.0f && e1 < 0.0015f) { e1 = 0.0f; v->on = 0; }
    {
        float d = (e1 - e0) / (float)m, e = e0, gl = v->gl, gr = v->gr, es = v->echo * (gl + gr) * 0.5f, bs = v->verb * (gl + gr) * 0.5f, dr = v->drive;
        for (i = 0; i < m; i++) {
            float s = svf(&v->f, x[i], a1, a2, a3, k, F_LP);
            if (dr > 0.5f) s = f_soft3(s * (1.0f + dr)) * 0.75f;
            s *= e; e += d;
            L[i] += s * gl; R[i] += s * gr; E[i] += s * es; B[i] += s * bs;
        }
    }
    if (f_abs(v->f.a) < 1e-18f) v->f.a = 0.0f;
    if (f_abs(v->f.b) < 1e-18f) v->f.b = 0.0f;
    v->env = e1; v->last = e1 * f_max(v->gl, v->gr); v->age++;
}

static const uint16_t RL[8] = {557, 593, 639, 677, 278, 220, 289, 232}, RO[8] = {0, 557, 1150, 1789, 2466, 2744, 2964, 3253};
/* the delay and the reverb, both at half the rate, their outputs drawn between two */
HOT static void effects(float *restrict L, float *restrict R, const float *restrict E, const float *restrict B, uint32_t m)
{
    uint32_t i; int c;
    for (i = 0; i < m; i++) {
        if (!half) { d_acc = E[i]; r_acc = B[i]; half = 1; }
        else {
            float t, fr, o, u, sum = 0.0f, yl, yr; uint32_t a, b;
            half = 0;
            d_time += (d_time_to - d_time) * 0.0005f;
            t = (float)dw - d_time; if (t < 0.0f) t += (float)ENG_DLY_N;
            a = (uint32_t)t; fr = t - (float)a; if (a >= ENG_DLY_N) a -= ENG_DLY_N; b = a + 1u >= ENG_DLY_N ? 0u : a + 1u;
            o = ((float)dly[a] + ((float)dly[b] - (float)dly[a]) * fr) * (1.0f / 16384.0f);
            d_lp += (o - d_lp) * 0.5f;
            { float in = f_clamp(0.5f * (d_acc + E[i]) + d_lp * 0.42f, -1.9f, 1.9f) * 16384.0f; dly[dw] = (int16_t)(int32_t)in; }
            dw = dw + 1u >= ENG_DLY_N ? 0u : dw + 1u;
            d_o0 = d_o1; d_o1 = o;
            u = 0.5f * (r_acc + B[i]) + o * 0.08f;
            for (c = 0; c < 4; c++) { uint32_t p = rv_at[c], at = RO[c] + p; float y = rv_f(rv[at]); rv_lp[c] = y + (rv_lp[c] - y) * 0.34f; if (f_abs(rv_lp[c]) < 1e-18f) rv_lp[c] = 0.0f; rv[at] = rv_q(u + rv_lp[c] * rv_g); rv_at[c] = p + 1u == RL[c] ? 0u : p + 1u; sum += y; }
            yl = yr = sum;
            for (c = 4; c < 8; c++) { uint32_t p = rv_at[c], at = RO[c] + p; float bo = rv_f(rv[at]), in = c < 6 ? yl : yr, q = bo - in; rv[at] = rv_q(in + 0.5f * bo); rv_at[c] = p + 1u == RL[c] ? 0u : p + 1u; if (c < 6) yl = q; else yr = q; }
            r_l0 = r_l1; r_r0 = r_r1; r_l1 = yl * 0.35f; r_r1 = yr * 0.35f;
        }
        { float o = half ? 0.5f * (d_o0 + d_o1) : d_o0; L[i] += o + (half ? 0.5f * (r_l0 + r_l1) : r_l0); R[i] += o + (half ? 0.5f * (r_r0 + r_r1) : r_r0); }
    }
}

void eng_render(int32_t *lr, uint32_t n, uint32_t master)
{
    float L[CH], R[CH], E[CH], B[CH], g = (float)master * (1.0f / 4096.0f) * 8300000.0f;
    uint32_t at, i, m; int j;
    if (quiet_req) { quiet_req = 0; npend = 0; q_r = q_w; for (j = 0; j < ENG_NV; j++) V[j].on = 0; for (i = 0; i < ENG_DLY_N; i++) dly[i] = 0; for (i = 0; i < ENG_RV_N; i++) rv[i] = 0; }
    while (q_r != q_w && npend < NP) { pend[npend++] = Qn[q_r % NQ]; q_r++; }
    for (at = 0; at < n; at += m) {
        m = n - at < CH ? n - at : CH;
        for (j = 0; j < npend;) if ((int32_t)(pend[j].frame - (frames + m)) < 0) { start(&pend[j]); pend[j] = pend[--npend]; } else j++;
        for (i = 0; i < m; i++) L[i] = R[i] = E[i] = B[i] = 0.0f;
        for (j = 0; j < ENG_NV; j++) if (V[j].on) PLAT_FAR(run)(&V[j], L, R, E, B, m);
        PLAT_FAR(effects)(L, R, E, B, m);
        for (i = 0; i < m; i++) { gain_now += (g - gain_now) * 0.004f; lr[2 * (at + i)] = (int32_t)(f_soft(L[i] * 0.9f) * gain_now); lr[2 * (at + i) + 1] = (int32_t)(f_soft(R[i] * 0.9f) * gain_now); }
        frames += m;
    }
}
