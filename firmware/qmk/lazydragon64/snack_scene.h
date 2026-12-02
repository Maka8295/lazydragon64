// Lazy Dragon 64: Star Snack, the dragon eating stars in the night sky (the right half's screen).
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <stdint.h>

// Draws one frame onto the 32 x 128 upright canvas (fb[y] bit x = pixel (x, y)).
// t is the time in ms; call it once per frame. The scene runs at a fixed 30 steps a
// second whatever the frame rate. wpm makes the dragon fly faster.
void snack_draw(uint32_t fb[128], uint32_t t, uint8_t wpm);

// The scene itself, one 33 ms step at a time, for the PC preview (snack_draw calls these).
void snack_step(uint8_t wpm);
void snack_render(uint32_t fb[128]);
