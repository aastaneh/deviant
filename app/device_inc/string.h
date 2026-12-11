/* SPDX-License-Identifier: GPL-3.0-only */
/* The FM-1's build is freestanding (fm1.toml device_include): the string routines felucca-bsp's chip/libc.c gives. */
#pragma once
void *memset(void *d, int c, unsigned n);
void *memcpy(void *d, const void *s, unsigned n);
int memcmp(const void *a, const void *b, unsigned n);
