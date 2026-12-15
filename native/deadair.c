// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Chris Hayes
#include "demo.h"
enum { READY, PLAY, UPGRADE, LOST, WON, MAX_BOTS = 80 };
struct bot {
    float x, y;
    int hp, type, flash;
};
struct battery {
    float x, y;
    int life;
};
static struct run {
    float x, y, dx, dy, zx, zy;
    int dangerX, dangerY, warning;
    int mode, t, health, shield, charge, kills, best, dash, cool, fire, arc, spawn, rate, range,
        power, pick;
    unsigned seed;
    struct bot bots[MAX_BOTS];
    struct battery cells[16];
} s;
static struct spark {
    float x, y, vx, vy;
    int life;
} sparks[160];
static unsigned next;
static void burst(float x, float y) {
    for (int j = 0; j < 12; j++) {
        float a = j * .5236f;
        sparks[next++ % 160] = (struct spark){x, y, cosf(a) * .82f, sinf(a) * .82f, 16 + j};
    }
}
static void restart(void) {
    s = (struct run){.x = 128, .y = 104, .dx = 1, .health = 5, .seed = 47, .best = s.best};
    memset(sparks, 0, sizeof sparks);
}
static void input(unsigned k, int down) {
    arrow(k, down);
    if (!down)
        return;
    if (s.mode == UPGRADE) {
        if (k == BTN_DPAD_LEFT || k == BTN_DPAD_UP)
            s.pick = (s.pick + 2) % 3;
        if (k == BTN_DPAD_RIGHT || k == BTN_DPAD_DOWN)
            s.pick = (s.pick + 1) % 3;
        if (k == BTN_EAST) {
            if (!s.pick)
                s.rate++;
            if (s.pick == 1)
                s.range++;
            if (s.pick == 2)
                s.power++;
            if (s.health < 5)
                s.health++;
            s.mode = PLAY;
            s.shield = 125;
            beep(980);
        }
        return;
    }
    if (k != BTN_EAST)
        return;
    if (s.mode != PLAY) {
        restart();
        s.mode = PLAY;
        beep(620);
    } else if (!s.cool) {
        s.dash = 21;
        s.cool = 160;
        s.shield = 36;
        beep(330);
    }
}
static void spawn(void) {
    for (int i = 0; i < MAX_BOTS; i++)
        if (!s.bots[i].hp) {
            unsigned h = s.seed = mix32(s.seed + 3);
            int edge = h % 4, type = s.t > 14400 && h % 5 == 0  ? 2
                                     : s.t > 3600 && h % 3 == 0 ? 1
                                                                : 0;
            float x = edge < 2 ? (edge ? 248 : 8) : 12 + h % 231;
            float y = edge < 2 ? 26 + (h >> 8) % 154 : (edge == 2 ? 24 : 185);
            if (hypotf(x - s.x, y - s.y) < 76) {
                x = 256 - x;
                y = 208 - y;
            }
            s.bots[i] = (struct bot){x, y, type == 2 ? 4 : type == 1 ? 1 : 2, type, 0};
            return;
        }
}
static void damage(struct bot *b, int amount) {
    b->flash = 6;
    if ((b->hp -= amount) > 0)
        return;
    b->hp = 0;
    s.kills++;
    burst(b->x, b->y);
    if (s.kills % 5 == 0)
        for (int i = 0; i < 16; i++)
            if (s.cells[i].life <= 0) {
                s.cells[i] = (struct battery){b->x, b->y, 1200};
                break;
            }
}
static void tick(void) {
    frame++;
    if (s.mode != PLAY)
        return;
    s.t++;
    if (s.t >= 36000) {
        s.mode = WON;
        beep(1550);
        return;
    }
    if (s.t % 3600 == 0 && !bench) {
        s.mode = UPGRADE;
        s.pick = 0;
        beep(880);
        return;
    }
    if (s.cool)
        s.cool--;
    if (s.shield)
        s.shield--;
    if (s.arc)
        s.arc--;
    if (s.fire)
        s.fire--;
    // A failing deck locks onto the robot, then arcs after a warning.
    if (s.t % 840 == 360) {
        s.dangerX = s.x;
        s.dangerY = s.y;
        s.warning = 160 - s.t / 560;
        beep(195);
    }
    if (s.warning && !--s.warning) {
        burst(s.dangerX, s.dangerY);
        if (hypotf(s.x - s.dangerX, s.y - s.dangerY) < 37 && !s.shield && !bench) {
            s.health -= 2;
            s.shield = 100;
            beep(74);
            if (s.health <= 0) {
                s.health = 0;
                s.mode = LOST;
                return;
            }
        }
    }
    if (--s.spawn <= 0) {
        spawn();
        s.spawn = 86 - s.t / 540;
    }
    float dx = held[3] - held[2], dy = held[1] - held[0], len = hypotf(dx, dy);
    if (!s.dash && len) {
        s.dx = dx / len;
        s.dy = dy / len;
    }
    float v = s.dash ? 2.9f : len ? .68f : 0;
    s.x = limit(s.x + s.dx * v, 11, 245);
    s.y = limit(s.y + s.dy * v, 28, 181);
    if (s.dash)
        s.dash--;
    for (int i = 0; i < 160; i++)
        if (sparks[i].life > 0) {
            struct spark *p = sparks + i;
            p->life--;
            p->x += p->vx;
            p->y += p->vy;
        }
    float near = 65 + 12 * s.range;
    struct bot *target = NULL;
    for (int j = 0; j < MAX_BOTS; j++) {
        struct bot *b = s.bots + j;
        if (!b->hp)
            continue;
        if (b->flash)
            b->flash--;
        float x = s.x - b->x, y = s.y - b->y, d = hypotf(x, y);
        float speed = (b->type == 1 ? .44f : b->type == 2 ? .17f : .26f) + s.t * .000004f;
        if (d > .1f) {
            b->x += x / d * speed;
            b->y += y / d * speed;
        }
        if (d < 12 && s.dash) {
            damage(b, 9);
            continue;
        }
        if (d < 10 && !s.shield && !bench) {
            s.shield = 135;
            s.health--;
            beep(80);
            if (!s.health) {
                s.mode = LOST;
                return;
            }
        }
        if (d < near) {
            near = d;
            target = b;
        }
    }
    if (target && !s.fire) {
        s.fire = limit(35 - 4 * s.rate, 8, 35);
        s.arc = 10;
        s.zx = target->x;
        s.zy = target->y;
        damage(target, 1 + s.power);
        beep(360 + 40 * s.power);
        if (s.range)
            for (int i = 0; i < MAX_BOTS; i++) {
                struct bot *b = s.bots + i;
                if (b != target && b->hp && hypotf(b->x - s.zx, b->y - s.zy) < 14 + 5 * s.range)
                    damage(b, 1);
            }
    }
    for (int i = 0; i < 16; i++) {
        struct battery *p = s.cells + i;
        if (!p->life)
            continue;
        p->life--;
        float d = hypotf(p->x - s.x, p->y - s.y);
        if (d < 10) {
            p->life = 0;
            s.charge++;
            s.cool = 0;
            if (s.health < 5 && s.charge % 2 == 0)
                s.health++;
            beep(1300);
        } else if (d < 34) {
            p->x += (s.x - p->x) * .07f;
            p->y += (s.y - p->y) * .07f;
        }
    }
    if (s.kills > s.best)
        s.best = s.kills;
}
static void room(void) {
    r(0, 0, 256, 192, 0x080d20);
    for (int j = 0; j < 7; j++)
        for (int i = 0; i < 10; i++) {
            int x = 8 + i * 24, y = 20 + j * 24;
            r(x, y, 23, 23, 0x202442);
            r(x, y, 23, 1, 0x343961);
            r(x + 2, y + 2, 1, 1, 0x525276);
            if ((i + j * 13) % 11 == 0)
                for (int k = 0; k < 4; k++)
                    r(x + 6, y + 6 + 3 * k, 11, 2, ink);
        }
    for (int i = 0; i < 8; i++) {
        for (int x = 0; x < 2; x++) {
            int xx = x ? 248 : 0;
            r(xx, i * 22 + 18, 8, 20, 0x464270);
            r(xx + 3, i * 22 + 20, 2, 13, i % 3 ? 0x27234c : hot);
        }
        r(i * 32 + 5, 18, 22, 2, 0x746baa);
        r(i * 32 + 5, 186, 22, 2, 0x746baa);
    }
}
static void drone(int x, int y, int type, int hit) {
    int w = type == 2 ? 8 : type == 1 ? 4 : 6;
    unsigned a = hit ? snow : type == 2 ? 0xff893a : type == 1 ? 0xf45b9d : 0xa281fa;
    r(x - w, y - 4, w * 2, 10, 0x0b0a25);
    r(x - w - 2, y - 2, 2 * w + 4, 5, a);
    r(x - w + 1, y - 5, 2 * w - 2, 9, a);
    r(x - w + 1, y - 2, 2 * w - 2, 5, 0x361646);
    r(x - 2, y - 1, 4, 3, 0xff344e);
    r(x - 1, y - 1, 2, 2, snow);
    r(x - 4, y + 5, 2, 2, a);
    r(x + 2, y + 5, 2, 2, a);
}
static void robot(int x, int y) {
    if (s.dash)
        for (int i = 1; i < 6; i++)
            r(x - i * 4 * s.dx - 3, y - i * 4 * s.dy - 3, 6, 6, 0x00baed);
    r(x - 7, y + 5, 15, 4, ink);
    r(x - 5, y + 2, 10, 5, 0xff7629);
    r(x - 8, y - 4, 16, 6, 0xff722b);
    r(x - 6, y - 7, 12, 10, snow);
    r(x - 5, y - 5, 10, 6, ink);
    r(x - 3, y - 4, 2, 3, ice);
    r(x + 1, y - 4, 2, 3, ice);
    r(x - 5, y + 7, 3, 2, snow);
    r(x + 2, y + 7, 3, 2, snow);
}
static void render(float fps, float worst) {
    room();
    if (s.warning) {
        int x = s.dangerX, y = s.dangerY;
        unsigned c = s.warning < 45 && frame % 20 < 10 ? snow : hot;
        for (int i = -36; i <= 36; i++) {
            int h = sqrtf(37 * 37 - i * i);
            r(x + i, y - h, 1, 2 * h, ((i + 40) / 5) % 2 ? 0x713148 : 0x60253f);
            r(x + i, y - h, 1, 2, c);
            r(x + i, y + h, 1, 2, c);
        }
        r(x - 25, y - 24, 50, 10, ink);
        text(x - 21, y - 22, 3, c, "MOVE AWAY");
    }
    for (int i = 0; i < 16; i++)
        if (s.cells[i].life) {
            int x = s.cells[i].x, y = s.cells[i].y;
            r(x - 4, y - 5, 8, 10, 0x056052);
            r(x - 3, y - 4, 6, 8, ice);
            r(x - 1, y - 6, 2, 2, snow);
            r(x - 2, y, 4, 1, ink);
            r(x, y - 2, 1, 5, ink);
        }
    for (int j = 0; j < MAX_BOTS; j++) {
        struct bot *b = s.bots + j;
        if (b->hp)
            drone(b->x, b->y, b->type, b->flash);
    }
    if (s.arc)
        for (int j = 0; j <= 55; j++) {
            float t = j / 55.f;
            r(s.x + (s.zx - s.x) * t, s.y + (s.zy - s.y) * t + (int)(mix32(j + frame) % 3) - 1, 2,
              2, j % 3 ? ice : snow);
        }
    for (int i = 0; i < 160; i++)
        if (sparks[i].life > 0)
            r(sparks[i].x, sparks[i].y, 2, 2, sparks[i].life > 11 ? gold : hot);
    if (!s.shield || frame % 12 < 8)
        robot(s.x, s.y);
    r(0, 0, 256, 17, ink);
    for (int i = 0; i < 5; i++)
        r(6 + i * 9, 5, 7, 7, s.health > i ? hot : 0x4a416a);
    int t = 300 - s.t / 120;
    text(61, 5, 4, snow, "%02d:%02d", t / 60, t % 60);
    text(113, 6, 3, ice, "KILLS %03d", s.kills);
    text(173, 6, 3, slate, "DASH");
    r(195, 6, 54, 5, 0x423a63);
    r(195, 6, 54 - 54 * s.cool / 160, 5, ice);
    if (s.mode == UPGRADE) {
        panel(43, 106, ice);
        text(-1, 52, 5, ice, "SYSTEM UPGRADE");
        const char *names[] = {"FASTER PULSE", "RANGE AND SPLASH", "MORE DAMAGE"};
        for (int i = 0; i < 3; i++) {
            if (i == s.pick)
                r(42, 70 + 18 * i, 172, 16, gold);
            text(-1, 75 + 18 * i, 3, i == s.pick ? ink : snow, "%s +1", names[i]);
        }
        text(-1, 133, 3, snow, "UP/DOWN CHOOSE    A FIT");
    } else if (s.mode != PLAY) {
        for (int i = 0; i < 6; i++)
            drone(33 + i * 38, 41 + i % 2 * 6, i % 3, 0);
        panel(58, 79, hot);
        text(-1, 67, 7, snow,
             s.mode == READY ? "DEAD AIR"
             : s.mode == WON ? "SIGNAL FOUND"
                             : "SIGNAL LOST");
        text(-1, 86, 3, ice, "SURVIVE 5 MIN    BEST %03d", s.best);
        text(-1, 101, 3, snow, "AUTO PULSE    A DASH    + CHARGE");
        text(-1, 119, 4, gold, "A  START");
        robot(128, 159);
    }
}
static int restore(const void *src) {
    struct run b;
    memcpy(&b, src, sizeof b);
    if ((unsigned)b.warning > 160 || (unsigned)b.dangerX > 256 || (unsigned)b.dangerY > 192 ||
        (unsigned)b.mode > WON || (unsigned)b.t > 36000 ||
        !(b.x >= 0 && b.x < 256 && b.y >= 0 && b.y < 192) || (unsigned)b.pick > 2 ||
        (unsigned)b.health > 5)
        return -1;
    for (int i = 0; i < MAX_BOTS; i++)
        if (!(fabsf(b.bots[i].x) < 512 && fabsf(b.bots[i].y) < 512))
            return -1;
    s = b;
    return 0;
}
static void trace(char *dst, size_t n) {
    snprintf(dst, n, "seconds=%d kills=%d hp=%d", s.t / 120, s.kills, s.health);
}
DEMO("deadair", "DEAD AIR");
