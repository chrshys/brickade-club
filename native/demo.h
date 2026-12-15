// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Chris Hayes
#pragma once
#include "brickade.h"
#include <math.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#define ink 0x10142d
#define snow 0xfff6dc
#define gold 0xffce45
#define ice 0x58f7df
#define hot 0xff5347
#define slate 0x8497bc
static int held[4], bench;
static unsigned frame;
static inline float limit(float a, float lo, float hi) { return fminf(hi, fmaxf(lo, a)); }
static inline unsigned mix32(unsigned x) {
    x ^= x >> 16;
    x *= 0x7feb352du;
    x ^= x >> 15;
    x *= 0x846ca68bu;
    return x ^ (x >> 16);
}
static inline void r(int x, int y, int w, int h, unsigned c) {
    if (x < 0) {
        w += x;
        x = 0;
    }
    if (y < 0) {
        h += y;
        y = 0;
    }
    if (w > 0 && h > 0 && x < 256 && y < 192)
        ba_rect(x * 4, y * 4, w * 4, h * 4, c);
}
static inline void text(int x, int y, int scale, unsigned c, const char *fmt, ...) {
    char buf[80];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    ba_text(x < 0 ? (1024 - (int)strlen(buf) * 6 * scale + scale) / 2 : x * 4, y * 4, scale, c,
            buf);
}
static inline void panel(int y, int h, unsigned color) {
    r(21, y + 3, 218, h, 0x070b1d);
    r(19, y, 218, h, ink);
    r(19, y, 218, 2, color);
}
static inline void arrow(unsigned k, int down) {
    if (k >= BTN_DPAD_UP && k <= BTN_DPAD_RIGHT)
        held[k - BTN_DPAD_UP] = down;
}
static void lifecycle(enum ba_event event) { memset(held, 0, sizeof held); }
static void init(int test) {
    bench = test;
    frame = 0;
}
static atomic_int ch, engine;
static inline void beep(int hz) { atomic_store(&ch, hz); }
static void audio(int16_t *out, int n) {
    static float p, q, amp, freq;
    int f = atomic_exchange(&ch, 0), motor = atomic_load(&engine);
    if (f) {
        freq = f;
        amp = 3700;
    }
    for (int i = 0; i < n; i++) {
        p += freq / 48000.f;
        p -= floorf(p);
        q += motor / 48000.f;
        q -= floorf(q);
        float wave = (1 - 4 * fabsf(p - .5f)) * amp;
        if (motor)
            wave += 1100 * (q - .5f) + 500 * (q < .35f ? 1 : -1);
        out[2 * i] = out[2 * i + 1] = (int16_t)wave;
        amp *= .99942f;
    }
}
#define DEMO(ID, TITLE)                                                                            \
    static void capture(void *dst) { memcpy(dst, &s, sizeof s); }                                  \
    const struct ba_game game = {                                                                  \
        ID,     TITLE, 1,         sizeof s, init,    restart, input, tick,                         \
        render, audio, lifecycle, capture,  restore, trace,   1}
