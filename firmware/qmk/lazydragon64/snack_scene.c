// Lazy Dragon 64: Star Snack, the right half's screen (2026-12-03).
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The Dragon Flight dragon, seen from above, flies up a night sky and eats the stars that
// stream down towards it:
// - It flaps for a few beats, then glides on level wings. Its tail never stops swaying and
//   trails a little behind when it turns. At the far left and right, one wing goes off the
//   screen.
// - Stars come in three sizes, picked at random, in lines of 1 to 4. They never move
//   sideways; the dragon flies across to meet each one.
// - As a star comes near, the dragon opens its jaws (the same amount for every size) and
//   darts forward the last 2 or 3 pixels to take it. Bigger stars throw more crumbs and get
//   chewed for longer.
// - Every 30 to 60 seconds a star too big to eat comes along. The dragon slows to a glide
//   and breathes fire at it. The star cracks and breaks, and its five pieces become small
//   stars that the dragon eats too.
// - Background stars scroll at two depths, the far ones slower, and blink now and then.
// - Typing faster makes it fly faster, beat its wings faster and eat stars more often.
//
// Ported from the "Dragon Star Snack" preview page (its createStarSnack): the same
// whole-number arithmetic, the same random sequences and the same order of events, step for
// step, so the keyboard shows what the preview shows. The dragon's pixels (POSE, TAIL) are
// the page's, which it took from the Dragon Flight frames. This file has no QMK
// dependencies, so ../../dragon_screen/snack_preview.c can run it on a PC.

#include "snack_scene.h"
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#define SK_W 32
#define SK_H 128
#define STEP_MS 33   // one step of the scene: 30 a second
#define WARMUP 210   // steps flown before the first frame, so stars are already on their way
#define REACH 8      // how far the dragon flies to either side of the middle, in pixels
#define BIG_HP 34    // puffs of flame it takes to break the giant star
#define FAR_H 176    // the two background strips, which wrap round
#define NEAR_H 232
#define N_FAR 11
#define N_NEAR 7
#define MAX_STARS 24 // the pools: a line of stars is spaced at least 18 px apart, the breath
#define MAX_FLAMES 96 // makes 2 puffs a frame that live up to 35 frames, and a blast throws
#define MAX_CRUMBS 64 // 16 sparks; each pool has room to spare

/* ------------------------------------------------------------------ pictures */
// Each number is one row; bit x is the pixel in column x.

// six wing poses of one wingbeat, rows 71..95 of the dragon (pose 0 is the level glide)
static const uint32_t POSE[6][25] = {
    {0x0, 0x18000, 0x3c000, 0x3c000, 0x7e000, 0x5a000, 0x7e000, 0x40bd020, 0x613c860, 0xfd3cbf0, 0x1df3cfb8, 0x2ebffd74, 0x5d57eaba, 0xbeaff57d, 0x15566aa8, 0x3eaff57c, 0x3557eaac, 0x2eae7574, 0x2757eae4, 0x420ff042, 0x60bd060, 0x21bd840, 0x213c840, 0x3c000, 0x18000},
    {0x0, 0x18000, 0x3c000, 0x3c000, 0x7e000, 0x5a000, 0x607e060, 0x20bd040, 0x793c9e0, 0xef3cf70, 0x1f73cef8, 0x3ebffd7c, 0x3757eaec, 0xaaff550, 0xf566af0, 0xaaff550, 0x1757eae8, 0x1aae7558, 0x1317e8c8, 0x30ff0c0, 0x10bd080, 0x11bd880, 0x113c880, 0x3c000, 0x18000},
    {0x0, 0x18000, 0x3c000, 0x3c000, 0x7e000, 0x5a000, 0x107e080, 0x18bd180, 0x1d3cb80, 0x3f3cfc0, 0x5dbdba0, 0xfaff5f0, 0x1d7eb80, 0x2aff540, 0x3d66bc0, 0x2aff540, 0x2d7eb40, 0x4ae7520, 0xd7eb00, 0x8ff100, 0x8bd100, 0x9bd900, 0x13c800, 0x3c000, 0x18000},
    {0x0, 0x18000, 0x3c000, 0x3c000, 0x7e000, 0x5a000, 0x7e000, 0x4bd200, 0x53ca00, 0xf3cf00, 0xfbdf00, 0x1eff780, 0x1d7eb80, 0xeff700, 0xd66b00, 0xeff700, 0x157ea80, 0x16e7680, 0x47e200, 0x47e200, 0x4bd200, 0x1bd800, 0x13c800, 0x3c000, 0x18000},
    {0x0, 0x18000, 0x3c000, 0x3c000, 0x7e000, 0x5a000, 0x7e000, 0xbd000, 0x33cc00, 0x33cc00, 0x7bde00, 0x7ffe00, 0xf7ef00, 0xeff700, 0x766e00, 0x6ff600, 0x77ee00, 0xae7500, 0x27e400, 0x27e400, 0xbd000, 0x1bd800, 0x13c800, 0x3c000, 0x18000},
    {0x0, 0x18000, 0x3c000, 0x3c000, 0x7e000, 0x5a000, 0x7e000, 0x10bd080, 0x113c880, 0x1d3cb80, 0x3f3cfc0, 0x7bffde0, 0xf57eaf0, 0xbaff5d0, 0x7566ae0, 0x2aff540, 0x5d7eba0, 0x6ae7560, 0x5d7eba0, 0x8ff100, 0x8bd100, 0x9bd900, 0x13c800, 0x3c000, 0x18000},
};
// eight shapes of the tail's sway, rows 96..115
static const uint32_t TAIL[8][20] = {
    {0x18000, 0x18000, 0x18000, 0x1c000, 0x1c000, 0xc000, 0xc000, 0xc000, 0xc000, 0x4000, 0x6000, 0x6000, 0x6000, 0x6000, 0x4000, 0x4000, 0x1e000, 0x1f000, 0xe000, 0x8000},
    {0x18000, 0x18000, 0x18000, 0x18000, 0x18000, 0x18000, 0x18000, 0xc000, 0xc000, 0xc000, 0x4000, 0x6000, 0x6000, 0x2000, 0x2000, 0x2000, 0x3c00, 0x7800, 0x3800, 0x1000},
    {0x18000, 0x38000, 0x38000, 0x38000, 0x38000, 0x18000, 0x18000, 0x18000, 0x18000, 0x18000, 0x8000, 0xc000, 0xc000, 0x4000, 0x6000, 0x2000, 0x3800, 0x7800, 0x3800, 0x800},
    {0x18000, 0x38000, 0x38000, 0x38000, 0x30000, 0x30000, 0x30000, 0x30000, 0x30000, 0x30000, 0x30000, 0x30000, 0x10000, 0x18000, 0x8000, 0x8000, 0xf000, 0x1e000, 0xe000, 0x2000},
    {0x18000, 0x18000, 0x18000, 0x38000, 0x38000, 0x30000, 0x30000, 0x30000, 0x30000, 0x20000, 0x60000, 0x60000, 0x60000, 0x60000, 0x20000, 0x20000, 0x78000, 0xf8000, 0x70000, 0x10000},
    {0x18000, 0x18000, 0x18000, 0x18000, 0x18000, 0x18000, 0x18000, 0x30000, 0x30000, 0x30000, 0x20000, 0x60000, 0x60000, 0x40000, 0x40000, 0x40000, 0x3c0000, 0x1e0000, 0x1c0000, 0x80000},
    {0x18000, 0x1c000, 0x1c000, 0x1c000, 0x1c000, 0x18000, 0x18000, 0x18000, 0x18000, 0x18000, 0x10000, 0x30000, 0x30000, 0x20000, 0x60000, 0x40000, 0x1c0000, 0x1e0000, 0x1c0000, 0x100000},
    {0x18000, 0x1c000, 0x1c000, 0x1c000, 0xc000, 0xc000, 0xc000, 0xc000, 0xc000, 0xc000, 0xc000, 0xc000, 0x8000, 0x18000, 0x10000, 0x10000, 0xf0000, 0x78000, 0x70000, 0x40000},
};
// Head rows 72..73 with the jaws shut and open. The open jaws are the ones Dragon Flight
// breathes fire with; every star gets the same opening.
static const uint32_t JAW[2][2] = {{0x18000, 0x3c000}, {0x24000, 0x24000}};
static const uint32_t GAP      = 0x18000; // between the open jaws, kept see-through, rows 70..73

// stars to eat, small, middle and big (3, 5 and 7 rows), each with a second frame for the twinkle
static const uint8_t STARS[3][2][7] = {
    {{0x2, 0x7, 0x2}, {0x5, 0x2, 0x5}},
    {{0x4, 0x4, 0x1f, 0xe, 0xa}, {0x4, 0xe, 0x1f, 0xe, 0xa}},
    {{0x8, 0x8, 0x7f, 0x3e, 0x1c, 0x36, 0x22}, {0x8, 0x1c, 0x7f, 0x3e, 0x1c, 0x36, 0x22}},
};
// the giant star, 15 x 15, and the cracks the fire puts in it in two stages
static const uint16_t BIG[15]      = {0x80, 0x80, 0x1c0, 0x1c0, 0x3e0, 0x7fff, 0x3ffe, 0x1ffc, 0xff8, 0xff8, 0x1ffc, 0x1f7c, 0x3e3e, 0x380e, 0x2002};
static const uint16_t CRACK[2][15] = {
    {0, 0, 0, 0, 0, 0, 0x80, 0x40, 0x40, 0x80, 0x80, 0, 0, 0, 0},
    {0, 0, 0, 0x80, 0x80, 0x840, 0x480, 0x240, 0x140, 0xa0, 0x90, 0x10, 0x8, 0, 0},
};
// a puff of flame at three sizes, and the same puff hollow, for smoke
static const uint8_t PUFF[3][7] = {{0x2, 0x7, 0x2}, {0xe, 0x1f, 0x1f, 0x1f, 0xe}, {0x1c, 0x3e, 0x7f, 0x7f, 0x7f, 0x3e, 0x1c}};
static const uint8_t RING[3][7] = {{0x2, 0x5, 0x2}, {0xe, 0x11, 0x11, 0x11, 0xe}, {0x1c, 0x22, 0x41, 0x41, 0x41, 0x22, 0x1c}};
static const int8_t  DIR[16][2] = {{0, -3}, {2, -2}, {3, 0}, {2, 2}, {0, 3}, {-2, 2}, {-3, 0}, {-2, -2},
                                   {1, -3}, {3, -1}, {3, 1}, {1, 3}, {-1, 3}, {-3, 1}, {-3, -1}, {-1, -3}};
// where the five pieces of the giant star end up, from its middle
static const int8_t PIECE[5][2] = {{-3, 8}, {0, -3}, {3, -14}, {1, -25}, {-2, -36}};

/* ------------------------------------------------------------------ state */
// Positions and speeds marked q8 are in 1/256 px.

typedef struct {
    int32_t y, by;      // q8; by: how far a piece of the giant star still has to fly out
    int16_t x, bx;      // px
    uint8_t ph, size;
} star_t;
typedef struct {
    int32_t y, vy;      // q8
    int16_t x;
    uint8_t age, max;   // max: the largest puff it grows to
} flame_t;
typedef struct {
    int32_t x, y, vx, vy; // q8
    int16_t life;
} crumb_t;
typedef struct {
    uint8_t x, y, ph;
} dot_t;

static uint32_t seed = 0x2f6e2b1, seed2 = 0x51ed27;
static bool     inited;
static uint32_t frame;
static int32_t  wpm_q, v = 198;                       // v: flight speed, q8 per step
static int32_t  drag_x, drag_v, tail_lag;             // sideways offset and speed, q8
static int32_t  wing_phase, flap_left = 4, glide_t, pose;
static int32_t  jaw, bite_hold, chew_t = -1, chews;
static int32_t  hop;                                  // px darted forward to take a star; it settles back
static int32_t  hold;                                 // where it stays, sideways, with nothing to chase
static star_t   stars[MAX_STARS];
static flame_t  flames[MAX_FLAMES];
static crumb_t  crumbs[MAX_CRUMBS];
static int      n_stars, n_flames, n_crumbs;
static int32_t  spawn_dist, run_left, run_x = 15, run_slope, last_gap = 200;
static struct {
    bool    on;
    int16_t x, hp;
    int32_t y; // q8
    uint8_t hit;
} big;                                                // the giant star on screen
static int32_t big_timer = 300;                       // steps until the next one
static bool    big_due;                               // it comes after the current line of stars
static int32_t breath;                                // > 0: steps into the breath; < 0: steps the jaws stay open after it
static int32_t slow = 256;                            // 256 = full speed: the dragon brakes for the giant star
static int32_t shake, flash, flash_x, flash_y;
static int32_t far_off, near_off;                     // q8
static dot_t   far_dots[N_FAR], near_dots[N_NEAR];
static int32_t draw_ox, draw_oy;                      // where the last step left the dragon

static int32_t rnd(uint32_t n) { // the sky and the flight
    seed ^= seed << 13;
    seed ^= seed >> 17;
    seed ^= seed << 5;
    return (int32_t)(seed % n);
}
static int32_t rnd2(uint32_t n) { // crumbs, sparks and flames
    seed2 ^= seed2 << 13;
    seed2 ^= seed2 >> 17;
    seed2 ^= seed2 << 5;
    return (int32_t)(seed2 % n);
}

static void init(void) {
    inited = true;
    for (int i = 0; i < N_FAR; i++) {
        far_dots[i].x  = (uint8_t)rnd(SK_W);
        far_dots[i].y  = (uint8_t)rnd(FAR_H);
        far_dots[i].ph = (uint8_t)rnd(96);
    }
    for (int i = 0; i < N_NEAR; i++) {
        near_dots[i].x  = (uint8_t)rnd(SK_W);
        near_dots[i].y  = (uint8_t)rnd(NEAR_H);
        near_dots[i].ph = (uint8_t)rnd(96);
    }
}

static void star_add(int x, int32_t y, int ph, int size, int bx, int32_t by) {
    if (n_stars == MAX_STARS) return;
    stars[n_stars++] = (star_t){.x = (int16_t)x, .y = y, .ph = (uint8_t)ph, .size = (uint8_t)size, .bx = (int16_t)bx, .by = by};
}
static void star_remove(int i) {
    memmove(&stars[i], &stars[i + 1], (size_t)(--n_stars - i) * sizeof stars[0]);
}
static void flame_add(int x, int32_t y, int max) {
    if (n_flames == MAX_FLAMES) return;
    flames[n_flames++] = (flame_t){.x = (int16_t)x, .y = y, .vy = -1280, .age = 0, .max = (uint8_t)max};
}
static void flame_remove(int i) {
    memmove(&flames[i], &flames[i + 1], (size_t)(--n_flames - i) * sizeof flames[0]);
}
static void crumb_add(int32_t x, int32_t y, int32_t vx, int32_t vy, int life) {
    if (n_crumbs == MAX_CRUMBS) return;
    crumbs[n_crumbs++] = (crumb_t){.x = x, .y = y, .vx = vx, .vy = vy, .life = (int16_t)life};
}
static void crumb_remove(int i) {
    memmove(&crumbs[i], &crumbs[i + 1], (size_t)(--n_crumbs - i) * sizeof crumbs[0]);
}

/* ------------------------------------------------------------------ events */

// The next star (or the giant one) at row y (q8); returns the gap to the one after, q8.
static int32_t spawn(int32_t y) {
    if (run_left <= 0 && big_due) { // the giant star comes in place of the next line
        big_due = false;
        big.on  = true;
        big.x   = (int16_t)(9 + rnd(14));
        big.y   = y - (8 << 8);
        big.hp  = BIG_HP;
        big.hit = 0;
        return 1 << 24; // and no more stars until it has been dealt with
    }
    if (run_left <= 0) { // start a new line of 1 to 4 stars
        int32_t r = rnd(20);
        run_left  = r < 5 ? 1 : r < 10 ? 2 : r < 17 ? 3 : 4;
        // Stars never move sideways, so each line starts where the dragon can get to in
        // time: no further across than a fifth of the distance it has to fly to reach it.
        int32_t nx = 15 - REACH + rnd(2 * REACH + 1), across = last_gap / 5;
        if (nx > run_x + across) nx = run_x + across;
        if (nx < run_x - across) nx = run_x - across;
        run_x     = nx;
        run_slope = rnd(7) - 3;
    } else {
        run_x += run_slope;
        if (run_x < 15 - REACH) {
            run_x     = 15 - REACH;
            run_slope = -run_slope;
        }
        if (run_x > 15 + REACH) {
            run_x     = 15 + REACH;
            run_slope = -run_slope;
        }
    }
    int32_t pick = rnd(8); // small, middle or big
    int     size = pick < 3 ? 0 : pick < 6 ? 1 : 2;
    int     ph   = rnd(20);
    star_add(run_x, y, ph, size, 0, 0);
    run_left--;
    // the gap to the next star; before a giant star the sky is left empty
    last_gap = run_left > 0 ? 18 : big_due ? 104 + rnd(30) : 44 + rnd(52);
    return last_gap << 8;
}

// crumbs: n of them, thrown up and out from (x, y)
static void burst(int x, int y, int n) {
    int32_t mx = x * 256, my = y * 256, vx, vy;
    vx = -70 - rnd2(60), vy = -300 - rnd2(80);
    crumb_add(mx, my - 256, vx, vy, 10);
    vx = 70 + rnd2(60), vy = -300 - rnd2(80);
    crumb_add(mx + 256, my - 256, vx, vy, 10);
    if (n > 2) {
        vx = -200 - rnd2(90), vy = -150 - rnd2(80);
        crumb_add(mx - 256, my, vx, vy, 9);
        vx = 200 + rnd2(90), vy = -150 - rnd2(80);
        crumb_add(mx + 512, my, vx, vy, 9);
    }
    if (n > 4) {
        vx = -340 - rnd2(90), vy = -280 - rnd2(80);
        crumb_add(mx - 512, my - 256, vx, vy, 13);
        vx = 340 + rnd2(90), vy = -280 - rnd2(80);
        crumb_add(mx + 768, my - 256, vx, vy, 13);
    }
}

// the giant star breaks: sparks in every direction, and five pieces that become stars to eat
static void smash(void) {
    int cx = big.x, cy = big.y >> 8;
    for (int i = 0; i < 5; i++) { // strung out so the dragon can take them one by one
        int tx = cx + PIECE[i][0];
        if (tx < 15 - REACH) tx = 15 - REACH;
        if (tx > 15 + REACH) tx = 15 + REACH;
        int ph   = rnd(20);
        int size = rnd(2);
        star_add(cx, cy * 256, ph, size, tx - cx, PIECE[i][1] * 256);
        run_x = tx; // the next line of stars is placed from the last piece
    }
    // the fire still in the air thins out (every other puff goes) and turns to smoke at once
    int k = 0;
    for (int i = 0; i < n_flames; i += 2) {
        flames[k] = flames[i];
        flames[k++].age += 12;
    }
    n_flames = k;
    for (int i = 0; i < 16; i++) {
        int32_t sp   = 90 + rnd2(80);
        int     life = 9 + rnd2(9);
        crumb_add((cx + DIR[i][0]) * 256, (cy + DIR[i][1]) * 256, DIR[i][0] * sp, DIR[i][1] * sp, life);
    }
    shake = 5, flash = 4, flash_x = cx, flash_y = cy;
    big.on     = false;
    breath     = -6;
    last_gap   = 70 + rnd(40);
    spawn_dist = last_gap << 8;    // ordinary stars start again after a pause
    big_timer  = 900 + rnd(900);   // and the next giant star is half a minute to a minute away
}

/* ------------------------------------------------------------------ one step */

void snack_step(uint8_t wpm_in) {
    int i;
    if (!inited) init();
    frame++;
    // typing speed eases in and out, and sets the flight speed and the wingbeat
    int32_t wpm_target = wpm_in > 120 ? 120 : wpm_in;
    wpm_q += ((wpm_target << 8) - wpm_q) >> 4;
    v                   = 198 + ((wpm_q * 11) >> 9);
    int32_t wing_period = 770 - ((wpm_q * 275 / 90) >> 8); // ms per wingbeat

    // A giant star falls due now and then. It waits for the current line of stars to end,
    // then comes with clear sky ahead of it.
    if (!big.on && !big_due && --big_timer <= 0) {
        big_due = true;
        if (run_left <= 0) spawn_dist += 60 << 8;
    }
    // The dragon brakes while it is there, so the meeting takes the same time at any typing speed.
    int32_t want = big.on && v > 115 ? (115 << 8) / v : 256;
    if (slow > want) {
        slow -= ((slow - want) >> 2) + 1;
        if (slow < want) slow = want;
    }
    if (slow < want) {
        slow += ((want - slow) >> 4) + 1;
        if (slow > want) slow = want;
    }
    int32_t vv = (v * slow) >> 8; // how fast everything goes by this step

    // sky
    far_off  = (far_off + (vv >> 2)) % (FAR_H << 8);
    near_off = (near_off + (vv >> 1)) % (NEAR_H << 8);
    spawn_dist -= vv;
    while (spawn_dist <= 0) spawn_dist += spawn(-768 - spawn_dist);
    for (i = 0; i < n_stars; i++) {
        star_t *s = &stars[i];
        s->y += vv;
        if (s->by) { // a piece still flying out from the blast
            int32_t m = s->by / 4;
            if (!m) m = s->by;
            s->y += m;
            s->by -= m;
        }
        if (s->bx && (frame & 1)) {
            int k = s->bx > 0 ? 1 : -1;
            s->x += k;
            s->bx -= k;
        }
    }
    for (i = 1; i < n_stars; i++) { // lowest first (a stable sort, as on the page)
        star_t s = stars[i];
        int    j = i;
        for (; j > 0 && stars[j - 1].y < s.y; j--) stars[j] = stars[j - 1];
        stars[j] = s;
    }
    while (n_stars && stars[0].y > ((SK_H + 4) << 8)) star_remove(0);
    if (big.on) {
        big.y += vv;
        if (big.hit > 0) big.hit--;
    }
    if (flash > 0) flash--;
    if (shake > 0) shake--;

    // The breath starts once the giant star is well on screen and nothing is left to eat.
    if (big.on && !breath && (big.y >> 8) >= 6 && !n_stars) breath = 1;
    if (breath > 0) { // the dragon glides on level wings while it breathes, as in Dragon Flight
        breath++;
        glide_t = 2;
    } else if (breath < 0)
        breath++;

    // wings: six poses per beat, then a glide on level wings every few beats
    if (glide_t > 0) {
        glide_t--;
        pose       = 0;
        wing_phase = 0;
    } else {
        wing_phase += (6 * 256 * 33) / wing_period;
        if (wing_phase >= 6 * 256) {
            wing_phase -= 6 * 256;
            if (--flap_left <= 0) {
                flap_left  = 3 + rnd(4);
                glide_t    = 22 + rnd(26);
                wing_phase = 0;
            }
        }
        pose = wing_phase >> 8;
    }
    int32_t oy = (pose == 1 || pose == 2) ? -1 : 0;
    if (breath > 0) oy += 1; // and sits back a pixel, as it does there
    if (hop > 0 && (frame & 1)) hop--; // settling back after a dart forward
    oy -= hop;

    // the next star to eat: the lowest one that is still above the mouth
    int32_t ox = (drag_x + 128) >> 8;
    int32_t mouth_y = 72 + oy, d = 0, pace = vv >> 8; // pace: whole pixels flown per step
    int     next = -1;
    for (i = 0; i < n_stars; i++)
        if ((stars[i].y >> 8) <= mouth_y + 2 + pace) {
            next = i;
            break;
        }
    // d: rows left until the bite, which comes when the bottom of the star reaches the back of the jaws
    if (next >= 0) d = mouth_y + 1 - stars[next].size - (stars[next].y >> 8);

    // Steering. The stars fall straight, so it is the dragon that goes to them.
    if (next >= 0 && !big.on) {
        // It sets off at twice the speed that would just get it there and eases off as it
        // closes in, which lines it up a few steps before the star arrives.
        hold         = (stars[next].x - 15) * 256;
        int32_t left = ((d > 0 ? d : 0) * 256) / vv, w = hold - drag_x; // left: steps until the bite
        if (left > 2) w = (w * 2) / left;
        drag_v += ((w - drag_v) * 3) >> 2;
    } else {
        // Before a giant star it lines up unhurriedly; with nothing to chase it holds its
        // place and sways a little.
        static const int16_t sway[4] = {0, 256, 0, -256};
        int32_t              target, om = 16;
        if (big.on) {
            hold   = (big.x - 15) * 256;
            target = hold;
            om     = 26;
        } else
            target = hold + sway[(frame / 45) & 3];
        drag_v += ((((target - drag_x) * om) >> 8) * om >> 8) - ((2 * drag_v * om) >> 8);
    }
    drag_x += drag_v;
    if (drag_x < -REACH * 256) {
        drag_x = -REACH * 256;
        drag_v = 0;
    }
    if (drag_x > REACH * 256) {
        drag_x = REACH * 256;
        drag_v = 0;
    }
    ox            = (drag_x + 128) >> 8;
    int32_t lag_t = -drag_v * 6;
    if (lag_t > 768) lag_t = 768;
    if (lag_t < -768) lag_t = -768;
    tail_lag += (lag_t - tail_lag) >> 2;

    // The mouth is two columns wide; the star is lined up when its middle is over them or
    // one column to either side.
    int32_t mx    = 15 + ox;
    bool    lined = next >= 0 && stars[next].x - mx >= -1 && stars[next].x - mx <= 2;
    // The last two or three rows the dragon covers itself: a dart forward to take the star.
    if (lined && d > 0 && d <= 2 + (stars[next].size > 0 ? 1 : 0) && hop + d <= 4) {
        hop += d;
        oy -= d;
        mouth_y -= d;
        d = 0;
    }
    bool    bite      = lined && d <= 0;
    int32_t open_dist = (7 * vv) >> 8;
    if (open_dist < 9) open_dist = 9;
    if (bite) {
        int size = stars[next].size;
        star_remove(next);
        // the bigger the star, the more crumbs and the longer the chewing
        jaw       = 0;
        bite_hold = 3;
        chew_t    = 0;
        chews     = size + 1;
        burst(mx, mouth_y - 1, 2 + 2 * size);
    } else if (bite_hold > 0) {
        bite_hold--;
        jaw = 0;
    } else if (next >= 0 && d <= open_dist) { // open in time, the same for every size
        jaw    = 1;
        chew_t = -1;
    } else if (chew_t >= 0) { // a few more bites of nothing: the chewing
        chew_t++;
        jaw = (chew_t % 6) >= 2 && (chew_t % 6) < 5 ? 1 : 0;
        if (chew_t >= 6 * chews) chew_t = -1;
    } else
        jaw = 0;
    if (breath) jaw = 1;

    // The breath: after a moment with the jaws open, two puffs a step leave the mouth, half
    // a step apart so the jet has no gaps.
    if (breath > 6 && big.on) {
        int x = mx + rnd2(2), max = rnd2(5) ? 2 : 1;
        flame_add(x, (mouth_y - 2) * 256, max);
        x = mx + rnd2(2), max = rnd2(5) ? 2 : 1;
        flame_add(x, (mouth_y - 2) * 256 - 640, max);
    }
    // Puffs shoot up, slow down, and turn to smoke that drifts back. One that reaches the
    // underside of the giant star wears it down.
    for (i = n_flames - 1; i >= 0; i--) {
        flame_t *s = &flames[i];
        s->y += s->vy + (vv >> 1);
        s->vy = (s->vy * 238) >> 8;
        s->age++;
        int32_t fy = s->y >> 8, by = big.y >> 8;
        if (big.on && fy - 2 <= by + 5 && fy >= by - 7 && abs(s->x - big.x) <= 6) {
            int x = s->x;
            flame_remove(i);
            big.hp--;
            big.hit = 2;
            if (!(big.hp & 3)) {
                int32_t vx = (rnd2(2) ? 1 : -1);
                vx *= 200 + rnd2(150);
                int32_t vy   = 100 + rnd2(100);
                int     life = 6 + rnd2(4);
                crumb_add(x * 256, (fy + 1) * 256, vx, vy, life);
            }
            continue;
        }
        if (s->age > 34 || fy < -4) flame_remove(i);
    }
    // It breaks when it has taken enough. It also breaks if it ever gets too close, or the
    // breath has gone on too long.
    if (big.on && (big.hp <= 0 || (big.y >> 8) + 7 >= mouth_y - 12 || breath > 240)) smash();

    // crumbs fly out, slow down and get left behind
    for (i = n_crumbs - 1; i >= 0; i--) {
        crumb_t *c = &crumbs[i];
        c->x += c->vx;
        c->y += c->vy;
        c->vx = (c->vx * 205) >> 8;
        c->vy += ((vv - c->vy) * 56) >> 8;
        if (--c->life <= 0) crumb_remove(i);
    }

    draw_ox = ox;
    draw_oy = oy;
}

/* ------------------------------------------------------------------ drawing */

static uint32_t shl(uint32_t b, int o) {
    return o >= 32 || o <= -32 ? 0 : o >= 0 ? b << o : b >> -o;
}
static void px(uint32_t *fb, int x, int y) {
    if (x >= 0 && x < SK_W && y >= 0 && y < SK_H) fb[y] |= 1u << x;
}
// OR a small picture into the frame with its top left corner at (x, y)
static void stamp(uint32_t *fb, const uint8_t *spr, int h, int x, int y) {
    for (int r = 0; r < h; r++) {
        int yy = y + r;
        if (yy >= 0 && yy < SK_H) fb[yy] |= shl(spr[r], x);
    }
}
static int sign(int a) {
    return a > 0 ? 1 : a < 0 ? -1 : 0;
}

void snack_render(uint32_t fb[128]) {
    static uint32_t layer[SK_H];
    int             i, r, y, k;
    memset(fb, 0, SK_H * sizeof fb[0]);
    // background stars; each one blinks off for a moment now and then
    for (i = 0; i < N_FAR; i++) {
        const dot_t *s = &far_dots[i];
        if ((frame + s->ph) % 96 < 3) continue;
        px(fb, s->x, (int)((s->y + (far_off >> 8)) % FAR_H) - 24);
    }
    for (i = 0; i < N_NEAR; i++) {
        const dot_t *s = &near_dots[i];
        if ((frame + s->ph * 2u) % 150 < 3) continue;
        px(fb, s->x, (int)((s->y + (near_off >> 8)) % NEAR_H) - 52);
    }
    // stars to eat
    for (i = 0; i < n_stars; i++) {
        const star_t *s = &stars[i];
        k               = s->size;
        stamp(fb, STARS[k][(frame + s->ph) / 7 % 3 ? 0 : 1], 2 * k + 3, s->x - k - 1, (s->y >> 8) - k - 1);
    }
    // flame: filled puffs that grow as they leave the mouth, each with a dark fleck that
    // moves; smoke is the same puff, hollow
    for (i = 0; i < n_flames; i++) {
        const flame_t *s = &flames[i];
        k                = s->age < 2 ? 0 : s->age < 5 ? 1 : 2;
        if (k > s->max) k = s->max;
        if (s->age > 26 && ((frame + i) & 1)) continue;
        stamp(fb, (s->age > 16 ? RING : PUFF)[k], 2 * k + 3, s->x - k - 1, (s->y >> 8) - k - 1);
    }
    for (i = 0; i < n_flames; i++) {
        const flame_t *s = &flames[i];
        if (s->age < 5 || s->age > 16) continue;
        int qx = s->x + (s->age + i) % 3 - 1, qy = (s->y >> 8) + (s->age * 2 + i) % 3 - 1;
        if (qx >= 0 && qx < SK_W && qy >= 0 && qy < SK_H) fb[qy] &= ~(1u << qx);
    }
    for (i = 0; i < n_crumbs; i++) {
        const crumb_t *c = &crumbs[i];
        if (c->life <= 3 && (c->life & 1)) continue;
        px(fb, c->x >> 8, c->y >> 8);
    }
    // the giant star: it judders when hit, and cracks in two stages as it wears down
    if (big.on) {
        int stage = big.hp > BIG_HP * 2 / 3 ? -1 : big.hp > BIG_HP / 3 ? 0 : 1;
        int bx = big.x - 7 + (big.hit ? ((frame & 1) ? 1 : -1) : 0), by = (big.y >> 8) - 7;
        for (r = 0; r < 15; r++) {
            y = by + r;
            if (y < 0 || y >= SK_H) continue;
            uint32_t row = stage < 0 ? BIG[r] : (uint32_t)(BIG[r] & ~CRACK[stage][r]);
            fb[y]        = (fb[y] & ~shl(BIG[r], bx)) | shl(row, bx);
        }
    }
    // the blast: eight rays moving outward for a few frames
    if (flash > 0) {
        int rad = (4 - flash) * 3 + 4;
        for (i = 0; i < 8; i++)
            for (r = rad; r < rad + 3; r++) px(fb, flash_x + sign(DIR[i][0]) * r, flash_y + sign(DIR[i][1]) * r);
    }
    // the dragon, on its own layer so it can clear a one-pixel outline round itself
    int ox = draw_ox, oy = draw_oy;
    memset(layer, 0, sizeof layer);
    const uint32_t *P = POSE[pose], *T = TAIL[frame * 33 / 140 & 7];
    for (r = 0; r < 25; r++) {
        y = 71 + r + oy;
        if (y >= 0 && y < SK_H) layer[y] |= shl(r == 1 || r == 2 ? JAW[jaw][r - 1] : P[r], ox);
    }
    for (r = 0; r < 20; r++) {
        y       = 96 + r + oy;
        int lag = (tail_lag * (r + 1) / 20 + (tail_lag >= 0 ? 128 : -128)) / 256; // the tail trails behind a turn
        if (y >= 0 && y < SK_H) layer[y] |= shl(T[r], ox + lag);
    }
    for (y = 0; y < SK_H; y++) {
        uint32_t a = y > 0 ? layer[y - 1] : 0, b = layer[y], c = y < SK_H - 1 ? layer[y + 1] : 0, m = a | b | c;
        if (!m) continue;
        m = m | (m << 1) | (m >> 1);
        r = y - oy;
        if (jaw && r >= 70 && r <= 73) m &= ~shl(GAP, ox);
        fb[y] = (fb[y] & ~m) | b;
    }
    // the whole picture jolts sideways for a few frames after the blast
    if (shake > 0)
        for (y = 0; y < SK_H; y++) fb[y] = (shake & 1) ? fb[y] << 1 : fb[y] >> 1;
}

/* ------------------------------------------------------------------ one frame */

void snack_draw(uint32_t fb[128], uint32_t t, uint8_t wpm) {
    static bool     started;
    static uint32_t last_t, acc;
    if (!started) {
        started = true;
        last_t  = t;
        for (int k = 0; k < WARMUP; k++) snack_step(0);
    }
    uint32_t dt = t - last_t;
    last_t      = t;
    if (dt > 200) dt = STEP_MS; // the screen was off: carry on where it left off
    acc += dt;
    while (acc >= STEP_MS) {
        acc -= STEP_MS;
        snack_step(wpm);
    }
    snack_render(fb);
}
