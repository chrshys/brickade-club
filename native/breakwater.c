// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Chris Hayes
#include "demo.h"
enum { START, RUN, END };
static struct run {
    float x, v, d, fuel;
    int mode, boost, cool, jump, hp, shield, best, taken, broken, bonus;
} s;
static int center(float z) { return 128 + 30 * sinf(z * .006f) + 14 * sinf(z * .011f); }
static int width(float z) { return 75 - (int)limit(z / 850, 0, 30) + 5 * cosf(z * .008f); }
static int score(void) { return (int)(s.d / 10) + s.bonus; }
static void restart(void) {
    s = (struct run){.x = center(0), .hp = 3, .fuel = 100, .best = s.best};
}
static void input(unsigned k, int down) {
    arrow(k, down);
    if (!down || k != BTN_EAST)
        return;
    if (s.mode != RUN) {
        restart();
        s.mode = RUN;
        beep(523);
    } else if (!s.cool) {
        s.boost = 75;
        s.cool = 300;
        beep(790);
    }
}
// One fixed feature per stretch. Their positions agree between the simulator and renderer.
static int feature(int i) { return i % 6 == 3 ? 1 : i % 6 == 5 ? 2 : 0; }
static int lane(int i) { return center(i * 125) + (int)(mix32(i) % 55) - 27; }
static void hit(void) {
    if (s.shield || s.jump || bench)
        return;
    s.hp--;
    s.shield = 150;
    beep(105);
}
static void tick(void) {
    frame++;
    if (s.mode != RUN) {
        atomic_store(&engine, 0);
        return;
    }
    if (s.boost)
        s.boost--;
    if (s.cool)
        s.cool--;
    if (s.jump)
        s.jump--;
    if (s.shield)
        s.shield--;
    s.v = .86f * s.v + .28f * (held[3] - held[2]);
    float speed = .84f + limit(s.d / 25000, 0, .85) + .78f * (s.boost > 0);
    s.d += speed;
    s.x += s.v;
    atomic_store(&engine, 50 + 42 * speed);
    s.fuel -= .041f;
    int l = center(s.d) - width(s.d) + 6, h = center(s.d) + width(s.d) - 6;
    if (s.x < l || s.x > h) {
        hit();
        s.v = 0;
        s.x = limit(s.x, l, h);
    }
    int i = (int)((s.d + 62) / 125);
    if (i >= 3 && fabsf(s.d - i * 125) < 12 && fabsf(s.x - lane(i)) < 14) {
        if (feature(i) == 1 && s.taken != i) {
            s.taken = i;
            s.fuel = fminf(s.fuel + 34, 100);
            s.bonus += 50;
            beep(990);
        } else if (feature(i) == 2 && s.jump == 0) {
            s.jump = 90;
            s.bonus += 25;
            beep(660);
        } else if (!feature(i) && !s.jump && s.broken != i) {
            if (s.boost) {
                s.broken = i;
                s.bonus += 20;
                beep(165);
            } else
                hit();
        }
    }
    if (score() > s.best)
        s.best = score();
    if (!bench && (!s.hp || s.fuel <= 0)) {
        s.mode = END;
        beep(90);
    }
}
static void pine(int x, int y) {
    r(x - 2, y, 4, 6, 0x543d38);
    r(x + 2, y + 3, 8, 3, 0x18453f);
    for (int i = 0; i < 3; i++) {
        int w = 8 - 2 * i;
        r(x - w, y - 5 * i, 2 * w, 3, 0x113f43);
        r(x - w + 1, y - 5 * i - 2, w + 1, 3, 0x298455);
        r(x - w + 2, y - 5 * i - 2, 3, 1, 0x92be50);
    }
    r(x - 1, y - 15, 2, 4, 0x96c962);
}
static void river(void) {
    int d = (int)s.d;
    r(0, 0, 256, 192, 0x20604a);
    for (int y = 0; y < 192; y += 2) {
        int z = d + 137 - y, w = width(z), c = center(z);
        r(c - w - 6, y, w * 2 + 12, 2, 0xeda955);
        r(c - w - 3, y, w * 2 + 6, 2, 0xffed9f);
        r(c - w, y, w * 2, 2, 0x63e4cf);
        r(c - w + 5, y, w * 2 - 10, 2, 0x09b6bb);
        r(c - w + 13, y, w * 2 - 26, 2, 0x008fae);
        unsigned h = mix32((unsigned)(z + 1000) / 2);
        r(c - w + 4 + h % (2 * w - 12), y, 1 + (h >> 12) % 6, 1, (h & 8) ? 0x57dcd9 : 0x0085a6);
    }
    for (int i = d / 16 + 11; i >= d / 16 - 5; i--) {
        int z = i * 16, y = 137 + d - z;
        for (int j = 0; j < 2; j++) {
            int dir = j ? 1 : -1, x = center(z) + dir * (width(z) + 10);
            if (i % 27 == 4 && j) {
                r(x - 20, y, 32, 8, 0x754439);
                for (int u = 0; u < 8; u++)
                    r(x - 20 + 4 * u, y, 3, 6, 0xd9864b);
            } else
                for (int t = 0; t < 6; t++)
                    pine(x + dir * (t * 18 + (int)(mix32(i * 23 + j * 33 + t) % 12)),
                         y + (int)(mix32(i + 3 * t) % 12));
        }
    }
    for (int i = d / 125; i <= d / 125 + 2; i++) {
        if (i < 3 || s.taken == i || s.broken == i)
            continue;
        int x = lane(i), y = 137 + d - i * 125;
        if (feature(i) == 1) {
            r(x - 6, y - 6, 12, 14, ink);
            r(x - 5, y - 5, 10, 12, gold);
            r(x - 3, y - 8, 6, 2, ink);
            text(x - 2, y - 2, 2, ink, "F");
        } else if (feature(i) == 2) {
            for (int t = 0; t < 3; t++)
                for (int a = -12; a <= 12; a++)
                    r(x + a, y + abs(a) / 3 + 3 * t, 1, 2, 0xcfffff);
        } else {
            r(x - 9, y - 2, 18, 9, 0x99fbec);
            r(x - 7, y - 6, 14, 12, 0x213953);
            r(x - 5, y - 7, 9, 9, 0x8291a2);
            r(x - 5, y - 7, 7, 3, 0xd4c8ae);
            r(x - 9, y, 5, 2, 0xe5ffff);
        }
    }
}
static void render(float fps, float worst) {
    river();
    int x = s.x, y = 137 - (s.jump ? 12 * sinf(s.jump * .0349f) : 0);
    for (int i = 0; i < 42; i++) {
        int j = (frame / 2 + i) % 42;
        for (int a = -1; a <= 1; a += 2)
            r(x + a * (4 + j / 3 + mix32(i) % 4) - s.v * j * .32f, y + 7 + j, 2, 2,
              s.boost ? gold : 0xd2ffff);
    }
    r(x - 5, 133, 13, 17, 0x046485);
    if (!(s.shield && frame % 16 < 6)) {
        for (int i = 0; i < 19; i++) {
            int w = i < 8 ? 2 + i / 2 : 6, xx = x + (9 - i) * s.v * .2f;
            r(xx - w, y - 10 + i, 2 * w, 1, snow);
            r(xx - w + 1, y - 10 + i, 2 * w - 2, 1, hot);
            r(xx - 1, y - 10 + i, 2, 1, gold);
        }
        r(x - 4, y - 3, 8, 6, ink);
        r(x - 3, y - 3, 6, 2, ice);
        r(x - 2, y + 7, 4, 4, ink);
    }
    r(0, 0, 256, 18, ink);
    text(5, 6, 3, snow, "%06d", score());
    text(44, 6, 3, gold, "FUEL");
    r(66, 7, 45, 4, 0x364562);
    r(66, 7, limit(s.fuel * .45f, 0, 45), 4, gold);
    text(122, 6, 3, ice, s.cool ? "BOOST ..." : "A BOOST");
    for (int i = 0; i < s.hp; i++)
        r(220 + 10 * i, 6, 7, 6, hot);
    if (s.mode != RUN) {
        panel(46, 71, ice);
        text(-1, 55, 7, snow, s.mode == START ? "BREAKWATER" : "RUN OVER");
        text(-1, 74, 3, gold, "BEST %06d    A TO START", s.best);
        text(-1, 90, 3, ice, "STEER LEFT / RIGHT    A BOOST");
        text(-1, 102, 3, snow, "GRAB FUEL   BOOST THROUGH ROCKS");
    }
}
static int restore(const void *src) {
    struct run b;
    memcpy(&b, src, sizeof b);
    if (!(b.x >= 0 && b.x <= 256 && fabsf(b.v) < 3 && b.d >= 0 && b.d < 1e8 && b.fuel >= -1 &&
          b.fuel <= 100) ||
        (unsigned)b.mode > END || (unsigned)b.hp > 3)
        return -1;
    s = b;
    return 0;
}
static void trace(char *dst, size_t n) {
    snprintf(dst, n, "score=%d hull=%d fuel=%d", score(), s.hp, (int)s.fuel);
}
DEMO("breakwater", "BREAKWATER");
