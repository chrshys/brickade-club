// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Chris Hayes
#include "demo.h"
enum { LEVELS = 18, MAX = 36 };
static struct grid {
    int level, unlock, n, cursor, moves, par, best[LEVELS], solved;
    unsigned char tile[MAX], history[4096];
} s;
static int power[MAX], count, pulse;
static int spin(int v) { return (v << 1 & 15) | (v >> 3); }
static int neighbor(int i, int d) {
    int n = s.n, x = i % n;
    if (d == 0)
        return i - n;
    if (d == 1)
        return x == n - 1 ? -1 : i + 1;
    if (d == 2)
        return i + n;
    return !x ? -1 : i - 1;
}
static int valid(int i) { return i >= 0 && i < s.n * s.n; }
static int flood(const unsigned char *t, int *seen) {
    int q[MAX] = {0}, last = 1;
    memset(seen, 0, sizeof(int) * MAX);
    seen[0] = 1;
    for (int a = 0; a < last; a++)
        for (int d = 0; d < 4; d++) {
            int i = q[a], j = neighbor(i, d);
            if (valid(j) && !seen[j] && (t[i] & (1 << d)) && (t[j] & (1 << (d ^ 2)))) {
                q[last++] = j;
                seen[j] = seen[i] + 1;
            }
        }
    return last;
}
// Exactly n*n-1 wires. A connected solution must use every stub.
// Check completed edges as each candidate is placed in reading order.
static void solve(unsigned char *t, int i, int moves) {
    if (moves >= s.par)
        return;
    if (i == s.n * s.n) {
        int seen[MAX];
        if (flood(t, seen) == i)
            s.par = moves;
        return;
    }
    int v = s.tile[i];
    for (int k = 0; k < 4; k++, v = spin(v)) {
        if (k && v == s.tile[i])
            break;
        int ok = 1;
        for (int d = 0; d < 4; d++) {
            int j = neighbor(i, d), on = !!(v & (1 << d));
            if (!valid(j)) {
                if (on)
                    ok = 0;
            } else if (j < i && on != !!(t[j] & (1 << (d ^ 2))))
                ok = 0;
        }
        if (ok) {
            t[i] = v;
            solve(t, i + 1, moves + k);
        }
    }
}
static void load(int level) {
    s.level = level;
    s.n = 3 + level / 5;
    s.moves = 0;
    s.cursor = 0;
    s.solved = 0;
    int size = s.n * s.n;
    unsigned seed = 123 + level * 91;
    do {
        memset(s.tile, 0, MAX);
        unsigned char used[MAX] = {1};
        for (int m = 1; m < size; m++) {
            int from[MAX * 4], dir[MAX * 4], len = 0;
            for (int i = 0; i < size; i++)
                if (used[i])
                    for (int d = 0; d < 4; d++) {
                        int j = neighbor(i, d);
                        if (valid(j) && !used[j]) {
                            from[len] = i;
                            dir[len++] = d;
                        }
                    }
            seed = mix32(seed + 1);
            int a = seed % len, i = from[a], d = dir[a], j = neighbor(i, d);
            s.tile[i] |= 1 << d;
            s.tile[j] |= 1 << (d ^ 2);
            used[j] = 1;
        }
        for (int i = 0; i < size; i++) {
            seed = mix32(seed + 3);
            for (int k = seed % 4; k > 0; k--)
                s.tile[i] = spin(s.tile[i]);
        }
        count = flood(s.tile, power);
    } while (count == size);
    unsigned char t[MAX] = {0};
    s.par = 999;
    solve(t, 0, 0);
    pulse = 0;
}
static void restart(void) { load(s.level); }
static void tick(void) {
    frame++;
    if (pulse > 0)
        pulse--;
}
static void input(unsigned k, int down) {
    if (!down)
        return;
    if (k == BTN_TL || k == BTN_TR) {
        int target = s.level + (k == BTN_TR ? 1 : -1);
        if (target >= 0 && target <= s.unlock)
            load(target);
        return;
    }
    if (s.solved) {
        if (k == BTN_EAST)
            load((s.level + 1) % LEVELS);
        return;
    }
    if (k >= BTN_DPAD_UP && k <= BTN_DPAD_RIGHT) {
        int dir[] = {0, 2, 3, 1};
        int j = neighbor(s.cursor, dir[k - BTN_DPAD_UP]);
        if (valid(j))
            s.cursor = j;
        return;
    }
    if (k == BTN_WEST) {
        restart();
        return;
    }
    if (k == BTN_EAST && s.moves < (int)sizeof s.history) {
        s.history[s.moves++] = s.cursor;
        s.tile[s.cursor] = spin(s.tile[s.cursor]);
    } else if (k == BTN_SOUTH && s.moves) {
        s.cursor = s.history[--s.moves];
        s.tile[s.cursor] = spin(spin(spin(s.tile[s.cursor])));
    } else
        return;
    int old = count;
    count = flood(s.tile, power);
    pulse = 28;
    beep(count > old ? 460 + count * 25 : 225);
    if (count == s.n * s.n) {
        s.solved = 1;
        if (s.level == s.unlock && s.unlock < LEVELS - 1)
            s.unlock++;
        int *best = &s.best[s.level];
        if (!*best || s.moves < *best)
            *best = s.moves;
        beep(1320);
    }
}
static void house(int x, int y, int on, int id) {
    r(x - 7, y - 2, 15, 10, 0x10112c);
    r(x - 6, y - 2, 12, 8, on ? 0xcd6e3c : 0x435784);
    r(x + 3, y - 8, 2, 5, 0x957096);
    for (int j = 0; j < 7; j++) {
        r(x - j - 2, y - 8 + j, 2 * j + 4, 1, on ? 0xff9263 : 0x767bbb);
        r(x - j - 2, y - 8 + j, 2, 1, on ? snow : 0xa2ace5);
    }
    r(x - 5, y, 3, 3, on ? 0xffffa6 : ink);
    r(x + 2, y, 3, 3, on ? 0xffffa6 : ink);
    r(x - 1, y + 2, 2, 4, ink);
    if (on && ((frame / 30 + id) % 4 == 0))
        r(x + 3, y, 1, 1, snow);
}
static void render(float fps, float worst) {
    r(0, 0, 256, 192, 0x0d102a);
    int n = s.n, step = 156 / n;
    for (int i = 0; i < 60; i++)
        r(mix32(i) % 256, mix32(i + 91) % 192, 1, 1, 0x394477);
    text(7, 12, 5, gold, "BLACKOUT");
    text(8, 34, 3, slate, "BLOCK %02d / 18", s.level + 1);
    text(8, 52, 4, ice, "%02d / %02d", count, n * n);
    text(8, 64, 3, snow, "POWERED");
    text(8, 85, 3, gold, "MOVES %d", s.moves);
    text(8, 97, 3, snow, "PAR   %d", s.par);
    if (s.best[s.level])
        text(8, 109, 3, ice, "BEST  %d", s.best[s.level]);
    text(8, 135, 3, snow, "A TURN");
    text(8, 147, 3, snow, "B UNDO");
    text(8, 159, 3, snow, "Y RESET");
    text(8, 171, 3, slate, "L/R LEVEL");
    for (int i = 0; i < n * n; i++) {
        int a = 91 + i % n * step, b = 17 + i / n * step, x = a + step / 2, y = b + step / 2,
            on = power[i] != 0;
        r(a, b, step - 1, step - 1, on ? 0x514052 : 0x222a50);
        if (i == s.cursor) {
            unsigned color = frame % 100 < 70 ? ice : snow;
            r(a, b, step, 1, color);
            r(a, b + step - 1, step, 1, color);
            r(a, b, 1, step, color);
            r(a + step - 1, b, 1, step, color);
            for (int j = 0; j < 2; j++)
                for (int k = 0; k < 2; k++)
                    r(a + j * (step - 3), b + k * (step - 3), 3, 3, color);
        }
        for (int d = 0; d < 4; d++)
            if (s.tile[i] & (1 << d)) {
                int h = d % 2;
                int xx = h ? (d == 3 ? a : x) : x - 2, yy = h ? y - 2 : (d == 0 ? b : y);
                r(xx, yy, h ? step / 2 + 1 : 5, h ? 5 : step / 2 + 1, on ? 0xff8833 : 0x59678d);
                r(xx + !h, yy + h, h ? step / 2 + 1 : 3, h ? 3 : step / 2 + 1,
                  on ? (pulse > 12 ? snow : gold) : 0x9aaccb);
            }
        if (i)
            house(x, y, on, i);
        else {
            r(x - 7, y - 7, 15, 15, ink);
            r(x - 6, y - 6, 13, 13, gold);
            text(x - 3, y - 4, 4, ink, "+");
        }
    }
    if (s.solved) {
        panel(63, 62, gold);
        text(-1, 74, 6, gold, s.moves == s.par ? "PERFECT GRID" : "LIGHTS ON");
        text(-1, 91, 3, snow, "%d TURNS   PAR %d", s.moves, s.par);
        text(-1, 106, 3, ice, s.level == 17 ? "A  PLAY AGAIN" : "A  NEXT BLOCK");
    }
}
static int restore(const void *src) {
    struct grid b;
    memcpy(&b, src, sizeof b);
    if ((unsigned)b.level >= LEVELS || b.unlock < b.level || b.unlock >= LEVELS ||
        b.n != 3 + b.level / 5 || (unsigned)b.cursor >= (unsigned)(b.n * b.n) ||
        (unsigned)b.moves > sizeof b.history)
        return -1;
    for (int i = 0; i < b.moves; i++)
        if (b.history[i] >= b.n * b.n)
            return -1;
    for (int i = 0; i < b.n * b.n; i++)
        if (!b.tile[i] || b.tile[i] > 15)
            return -1;
    s = b;
    count = flood(s.tile, power);
    return 0;
}
static void trace(char *dst, size_t len) {
    snprintf(dst, len, "block=%d power=%d turns=%d", s.level + 1, count, s.moves);
}
DEMO("blackout", "BLACKOUT");
