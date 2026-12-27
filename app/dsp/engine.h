/* SPDX-License-Identifier: MPL-2.0 */
/* Keep Time's sound: 10 voices, 8 engines of 8 presets (12 drums), a delay and a reverb. Runs in the audio interrupt; the main
 * loop hands it notes with the frame they start on. */
#pragma once
#include <stdint.h>
#define ENG_N 8
#define ENG_P 12                       /* the most presets an engine has */
#define ENG_FS 44100.0f
#define ENG_DLY_N 20480u               /* the delay line at 22.05 kHz: 0.93 s */
#define ENG_RV_N 4096u
#define ENG_STR_N 1024u
#define ENG_NV 10
typedef struct {
    uint32_t frame;                    /* when it starts, on eng_now()'s clock */
    uint8_t engine, preset, note, vel; /* vel 0..127 */
    uint8_t p[13];                     /* game.h PR_*: 0..100 */
    uint8_t slot;                      /* whose: 0xFF the interface's own */
} eng_note_t;
extern const char *const ENG_NAME[ENG_N];
extern const char *const ENG_PRESET[ENG_N][ENG_P];
extern const uint8_t ENG_NP[ENG_N];    /* how many each has. Saved by number: add at the end, never reorder */
extern const uint8_t DRUM_NOTE[ENG_P]; /* the note each drum is tuned at */
void eng_init(int16_t *dly, int16_t *rv, float *str);
int eng_play(const eng_note_t *n);     /* main loop; 0 = the queue is full */
uint32_t eng_now(void);                /* frames rendered since the start */
void eng_tempo(float bpm);
void eng_room(int theme);              /* the reverb's length: 0..3 */
void eng_quiet(void);                  /* everything off, now */
void eng_render(int32_t *lr, uint32_t n, uint32_t master_q12);
int eng_voices(void);
