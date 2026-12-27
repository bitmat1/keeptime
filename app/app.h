/* SPDX-License-Identifier: MPL-2.0 */
/* Keep Time: a tower defence game whose defence is the song, for the M-VAVE FM-1, on fm1-base.
 * This header is the app's half of the contract with the platform (fm1-base device/unity.c, host/plat_host.c). */
#pragma once
#include <stdint.h>
#include "plat.h"

#define APP_NAME "KEEP TIME"
#define APP_VERSION_STR "0.8"
#define APP_SPLASH_RGB RGB(255, 206, 74)
#define APP_BLOCK 256u                 /* frames per audio block: 5.8 ms */
#define APP_CANVAS_PX (240u * 240u)    /* the whole screen drawn at once; only the rows that changed are sent */
#define APP_TOUCH                      /* velocity from the keys */
#define FM1B_ERASE_SLICED 1            /* saving does not stop the sound */

/* the store: never renumber */
enum { OBJ_SETTINGS, OBJ_PANEL, OBJ_GAME, OBJ_SONG0, OBJ_NOBJ = OBJ_SONG0 + 20 };   /* the song bank: 20 places */
#define APP_STORE_MAP {0xFC000u, 0xDC000u, 0xDA000u, \
                       0x98000u, 0x9A000u, 0x9C000u, 0x9E000u, 0xA0000u, 0xA2000u, 0xA4000u, 0xA6000u, 0xA8000u, 0xAA000u, \
                       0xAC000u, 0xAE000u, 0xB0000u, 0xB2000u, 0xB4000u, 0xB6000u, 0xB8000u, 0xBA000u, 0xBC000u, 0xBE000u}

#define APP_TICK_FAST                  /* 10 kHz: MIDI clock out on time (sync.c) */
void app_tick_fast(void);

void app_init(void);
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12);
void app_panic(void);
void app_ui_init(void);
void app_frame(void);
void app_input_only(void);
void app_say(const char *a, const char *b);
#define APP_HOST_EXPECT
int app_expect(const char *what, int *got);
