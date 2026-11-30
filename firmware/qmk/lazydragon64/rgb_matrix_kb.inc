// Lazy Dragon 64: custom RGB Matrix effects, DUNGEON_BREATH (the default), EMBER_GLOW and
// EMBER_SKY.
// FN + Effect- / Effect+ (or FN + next track) steps through them and QMK's own effects.
// SPDX-License-Identifier: GPL-2.0-or-later
//
// DUNGEON_BREATH (2026-11-25): a slow breath in the dungeonOS colours (~/Dotfiles: moss
// #6E7F5A, brass #A88A5B). At rest the keys glow a dim moss green; each breath swells to
// brass and rolls left to right across both halves, about 4 s a breath at the default
// speed. The palette's colours are greyish, which LEDs show as near-white, so their hues
// are kept (moss 87 deg, brass 37 deg) and the saturation raised.
// The brightness setting (FN + Brght-/+) sets the peak and the speed setting the pace;
// the hue keys don't apply to this effect.
//
// Not built on effect_runner_i: that hands effects an 8-bit time, and slowing it down
// (time / 2) made the breath jump back half a cycle every time it wrapped. This keeps its
// own phase from the 32-bit timer. The colour is blended in RGB between two fixed colours
// rather than through HSV, which wobbles in hue at the low brightness the breath rests at.

RGB_MATRIX_EFFECT(DUNGEON_BREATH)

#ifdef RGB_MATRIX_CUSTOM_EFFECT_IMPLS

// SK6812 green is much brighter than red, so these lean red of the palette's hues: the
// first brass (255, 166, 25) looked almost white at the peak. Amber needs green well under
// half of red; the moss keeps some red so it reads olive rather than pure green.
static const uint8_t db_moss[3]  = {70, 160, 12};
static const uint8_t db_brass[3] = {255, 70, 4};
#    define DB_REST 80 // resting glow, out of 255 of the peak

static bool DUNGEON_BREATH(effect_params_t* params) {
    RGB_MATRIX_USE_LIMITS(led_min, led_max);
    // 256 phase steps a breath; speed 128 (default) gives 512 * 256 / 33 ms, about 4 s
    uint32_t t    = (g_rgb_timer * (uint32_t)qadd8(rgb_matrix_config.speed / 4, 1)) >> 9;
    uint8_t  peak = rgb_matrix_config.hsv.v;
    for (uint8_t i = led_min; i < led_max; i++) {
        RGB_MATRIX_TEST_LED_FLAGS();
        // subtracting x makes each swell travel left to right
        uint8_t w = sin8((uint8_t)(t - g_led_config.point[i].x / 2));
        w         = scale8(w, w); // linger dim, swell briefly
        uint8_t v = scale8(peak, DB_REST + scale8(255 - DB_REST, w));
        uint8_t c[3];
        for (int k = 0; k < 3; k++) c[k] = scale8(lerp8by8(db_moss[k], db_brass[k], w), v);
        rgb_matrix_set_color(i, c[0], c[1], c[2]);
    }
    return rgb_matrix_check_finished_leds(led_max);
}

#endif // RGB_MATRIX_CUSTOM_EFFECT_IMPLS

// EMBER_GLOW and EMBER_SKY (2026-11-30): every key breathes gently together in yellow, and
// a key turns solid red (EMBER_GLOW) or baby blue (EMBER_SKY) while it's held, then fades
// back into the glow when it's let go. The brightness setting sets the peak (the pressed
// colour is always at the peak) and the speed setting the pace, about 6 s a breath at the
// default speed. Each half lights its own keys from its own matrix, which matrix_is_on()
// reads on both the master and the other half, so it needs no keypress tracking or split
// sync. EMBER_SKY comes after EMBER_GLOW so a saved EMBER_GLOW keeps its place in the list.

RGB_MATRIX_EFFECT(EMBER_GLOW)
RGB_MATRIX_EFFECT(EMBER_SKY)

#ifdef RGB_MATRIX_CUSTOM_EFFECT_IMPLS

#    include "matrix.h" // matrix_is_on(): rgb_matrix.c doesn't include it

// (255, 100, 0) looked too close to the red on the keyboard; this is clearly yellow, with a
// touch of orange (SK6812 green runs bright, so yellow needs less of it than on a screen)
static const uint8_t eg_glow[3] = {255, 180, 0};
static const uint8_t eg_red[3]  = {255, 0, 0};
static const uint8_t eg_sky[3]  = {90, 160, 255}; // baby blue: pale, a little white in it
#    define EG_REST 90  // the breath's low point, out of 255 of the peak
#    define EG_FADE 400 // ms for a released key to fade back into the glow

static uint8_t  eg_row[RGB_MATRIX_LED_COUNT], eg_col[RGB_MATRIX_LED_COUNT]; // LED -> key
static uint8_t  eg_state[RGB_MATRIX_LED_COUNT];                             // 0 glow, 1 held, 2 fading
static uint16_t eg_released[RGB_MATRIX_LED_COUNT];
static bool     eg_mapped;

static bool ember(effect_params_t* params, const uint8_t press[3]) {
    RGB_MATRIX_USE_LIMITS(led_min, led_max);
    if (!eg_mapped) {
        memset(eg_row, NO_LED, sizeof(eg_row));
        for (uint8_t r = 0; r < MATRIX_ROWS; r++)
            for (uint8_t c = 0; c < MATRIX_COLS; c++) {
                uint8_t i = g_led_config.matrix_co[r][c];
                if (i < RGB_MATRIX_LED_COUNT) eg_row[i] = r, eg_col[i] = c;
            }
        eg_mapped = true;
    }
    // 256 phase steps a breath; speed 128 (default) gives 512 * 256 / 22 ms, about 6 s
    uint32_t t    = (g_rgb_timer * (uint32_t)qadd8(rgb_matrix_config.speed / 6, 1)) >> 9;
    uint8_t  peak = rgb_matrix_config.hsv.v;
    uint8_t  v    = scale8(peak, EG_REST + scale8(255 - EG_REST, sin8((uint8_t)t)));
    uint16_t now  = (uint16_t)g_rgb_timer;
    for (uint8_t i = led_min; i < led_max; i++) {
        RGB_MATRIX_TEST_LED_FLAGS();
        uint8_t hit = 0; // how far towards the pressed colour, 0-255
        if (eg_row[i] != NO_LED && matrix_is_on(eg_row[i], eg_col[i])) {
            eg_state[i] = 1;
            hit         = 255;
        } else if (eg_state[i] == 1) {
            eg_state[i]    = 2;
            eg_released[i] = now;
            hit            = 255;
        } else if (eg_state[i] == 2) {
            uint16_t e = now - eg_released[i];
            if (e >= EG_FADE)
                eg_state[i] = 0;
            else
                hit = 255 - (uint32_t)e * 255 / EG_FADE;
        }
        uint8_t c[3];
        for (int k = 0; k < 3; k++) c[k] = lerp8by8(scale8(eg_glow[k], v), scale8(press[k], peak), hit);
        rgb_matrix_set_color(i, c[0], c[1], c[2]);
    }
    return rgb_matrix_check_finished_leds(led_max);
}

static bool EMBER_GLOW(effect_params_t* params) {
    return ember(params, eg_red);
}

static bool EMBER_SKY(effect_params_t* params) {
    return ember(params, eg_sky);
}

#endif // RGB_MATRIX_CUSTOM_EFFECT_IMPLS
