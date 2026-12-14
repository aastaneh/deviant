/* SPDX-License-Identifier: GPL-3.0-only
 * Deviant: a playable Plaits synth for the M-VAVE FM-1, on fm1-base. This header is the app's half of the contract
 * with the platform (fm1-base device/unity.c, host/plat_host.c). */
#pragma once
#include <stdint.h>
#include "plat.h"

#define APP_NAME "DEVIANT"
#define APP_SPLASH_RGB RGB(255, 120, 0)  /* orange (fm1-base's own screens) */
#define APP_SPLASH                       /* the boot screen: splash.c */
void app_splash(void);
#define APP_BLOCK 128u                   /* frames per audio block: 2.9 ms at 44.1 kHz (= dsp/fpl_port.h FPL_BLOCK) */
#define APP_CANVAS_PX (240u * 156u)      /* the pages' middle band, drawn whole (gfx.c cv_begin) */

#define APP_TOUCH                        /* velocity and pressure from the keys (lib/touch.h) */

#define APP_USB_CAPTURE                  /* the USB recording's frames are the app's: GLOBAL SPEAKER OFF silences the FM-1,
                                          * not the recording */
const int32_t *app_usb_capture(const int32_t *lr, uint32_t n);

/* the store: the app's settings, the panel calibration (the platform's), the presets (four banks: 40, 40, 40 and 8
 * records of 96 bytes; 40 make PLAT_STORE_MAX) and the patterns, and their flash offsets */
enum { OBJ_SETTINGS, OBJ_PANEL, OBJ_BANK0, OBJ_BANK1, OBJ_BANK2, OBJ_PLAY, OBJ_BANK3, OBJ_NOBJ };
#define APP_STORE_MAP {0xFC000u, 0xDC000u, 0xD8000u, 0xDA000u, 0xD6000u, 0xD4000u, 0xD2000u}  /* the patterns, bank 4 */

/* the contract: the platform calls these */
void app_init(void);                     /* boot: the engine, then the saved settings (or defaults) */
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12);   /* audio interrupt: n stereo frames, 24-bit */
void app_panic(void);                    /* silence now (before an update rewrites the flash) */
void app_ui_init(void);                  /* the first screen, after the splash */
void app_frame(void);                    /* the UI: input and a redraw, about 60 times a second */
void app_input_only(void);               /* between frames: input only */
void app_say(const char *a, const char *b);   /* a short message on the screen and to a screen reader */

/* the host simulator's checks (host/plat_host.c "expect") */
#define APP_HOST_EXPECT
int app_expect(const char *what, int *got);
