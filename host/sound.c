/* SPDX-License-Identifier: MPL-2.0 */
/* Every engine's presets at three notes, raw float32 out, for sound_check.py; then the start time of a scheduled note. */
#include <stdio.h>
#include "../app/dsp/engine.c"
static int16_t d[ENG_DLY_N], r[ENG_RV_N]; static float s[ENG_NV * ENG_STR_N]; static int32_t o[512];
int main(int c, char **v)
{
    FILE *f = fopen(v[c - 1], "wb"); int e, p, n, i, b;
    eng_init(d, r, s);
    for (e = 0; e < 8; e++) for (p = 0; p < ENG_NP[e]; p++) for (n = 0; n < 3; n++) {
        eng_note_t q = {0, (uint8_t)e, (uint8_t)p, (uint8_t)(48 + n * 12), 127, {60, 70, 75, 50, 0, 0, 50, 0, 30, 0, 0, 0, 0}, 0};
        q.frame = eng_now() + 1024u; eng_play(&q);
        for (b = 0; b < 173; b++) { eng_render(o, 256, 4096); for (i = 0; i < 256; i++) { float x = (float)o[2 * i] / 8388608.0f; fwrite(&x, 4, 1, f); } }
        eng_quiet(); eng_render(o, 256, 4096);
    }
    fclose(f); return 0;
}
