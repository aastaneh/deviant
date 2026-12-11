/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
#ifndef FM1_VERSION_H
#define FM1_VERSION_H

/* FM1 Open base release this firmware is built on (shown as "FM1 OPEN V14"). */
#define FM1_RELEASE_VERSION "V14"
/* Deviant's own update identity. It must be unique among FM-1 firmwares
 * (thefirmwarehub.com checks this) and match FM-1_8nnnnnn (sdk/Build.ps1).
 * 8338426 = "DEVIAN" on a phone keypad. Never reuse another firmware's number. */
#define FM1_UPDATE_PRODUCT "FM-1_8338426"
/* Deviant release, shown on the boot and MENU screens. Keep in step with the
 * git tag (vX.Y.Z) the release workflow builds. */
#define DEVIANT_VERSION "V0.1.0"

#endif
