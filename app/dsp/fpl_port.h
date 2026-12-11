/* SPDX-License-Identifier: GPL-3.0-only
 * Deviant: what the Plaits DSP needs from the platform, in place of M-VAVE's fm1.h (FM-PLAITS ran on M-VAVE's
 * FM1 Open SDK; Deviant runs on fm1-base). Included by each DSP unit; no platform headers, so the units build
 * the same for the FM-1, the host simulator and the browser. */
#pragma once
#include <stdint.h>

#define FPL_BLOCK 128u                 /* frames per audio block: app.h APP_BLOCK must match (app.c checks) */
#define FM1_BLOCK_FRAMES FPL_BLOCK
/* FM-PLAITS put its audio code and tables in SRAM by hand (M-VAVE's flash could be written while audio ran).
 * fm1-base runs app code from the cached flash and stops audio before it writes: nothing to place. */
#define FM1_AUDIO_CODE
#define FM1_AUDIO_DATA
/* big zeroed buffers (the effects' delay lines) in the device's pool region, beside the 96 KB of .bss */
#ifdef PLAT_HOST
#define FPL_BIG
#else
#define FPL_BIG __attribute__((section(".pool")))
#endif
