// Right half: RP2040-Zero mirrored, so U1 pad n is the module's pin 24 - n.
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#define LD64_RIGHT

/* OLED on I2C1: SDA GP10, SCL GP27 */
#define I2C_DRIVER I2CD1
#define I2C1_SDA_PIN GP10
#define I2C1_SCL_PIN GP27

/* OLED orientation: upside down at 0 on the first built right half (2026-11-25). */
#define LD64_OLED_FLIP 1

/* Screen: the dragon in flight, seen from above. Since 2026-12-03 it eats stars in the
 * night sky (Star Snack, snack_scene.c); LD64_SCREEN_SNACK 0 brings back the flight over
 * the land (flight_scene.c). The left half keeps the dragon on its hoard with the layer,
 * WPM and Caps Lock indicators. */
#define LD64_SCREEN_FLIGHT 1
#define LD64_SCREEN_SNACK 1
