// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Chris Hayes
// Deep Pocket. Copper Creek Mining Co.  World coordinates are in 4x display pixels.
#include "brickade.h"
#include <math.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <time.h>

enum { W = 80, H = 501, T = 16, MID = W / 2, CELLS = W * H, ORES = 12, FINDS = 20, STOPS = 10 };
enum { AIR, EARTH, STONE, WATER, HEAT, MAGMA, CORE, ORE = 8, RELIC = 20 };
enum {
    TITLE,
    RESET,
    INTRO,
    TOWN,
    MINE,
    GARAGE,
    SHOP,
    BAG,
    BOOK,
    MAP,
    REPORT,
    FIND,
    ENDING,
    GUIDE,
    NEWSEAM
};
enum { DRILL, BAT, HOLD, JET, ARMOR, RADAR };
enum {
    NIGHT = 0x0b1023,
    PANEL = 0x182038,
    LINE = 0x344260,
    PAPER = 0xfff2cd,
    DIM = 0x9cabcb,
    AMBER = 0xffc34b,
    TEAL = 0x59e6ce,
    CORAL = 0xff7253
};
static const char *zones[] = {"TOPSOIL", "BEDROCK", "CRYSTAL HOLLOWS", "THE FURNACE", "THE DEEP"};
static const int edge[] = {0, 75, 175, 300, 425, 501};
static const unsigned soil[] = {0x975038, 0x576078, 0x654699, 0x9a3836, 0x24566c};
static const unsigned gleam[] = {0xf19948, 0xa8c6df, 0xbc92ff, 0xff6541, 0x47f6da};
struct mineral {
    const char *name;
    unsigned color;
    int value;
};
static const struct mineral ore[] = {
    {"COAL", 0x48516c, 9},       {"COPPER", 0xff8444, 18},      {"AMBER", 0xffc72c, 32},
    {"IRON", 0xa9bbde, 48},      {"SILVER", 0xe2f3ff, 72},      {"GOLD", 0xffc025, 110},
    {"AMETHYST", 0xda79ff, 158}, {"AQUAMARINE", 0x36e8ec, 205}, {"RUBY", 0xff375b, 285},
    {"DIAMOND", 0xb7ffff, 420},  {"STAR GLASS", 0x9cff65, 650}, {"NIGHT OPAL", 0xff79d5, 950}};
static const char *part[] = {"DRILL", "BATTERY", "CARGO", "THRUSTERS", "HULL", "SCANNER"};
static const char *perk[] = {"CUT HARDER ROCK FASTER", "MORE TIME UNDERGROUND",
                             "CARRY MORE ORE",         "CLIMB SHAFTS FASTER",
                             "SURVIVE FALLS AND HEAT", "FIND ORE FARTHER AWAY"};
static const char *supply[] = {"POWER CELL", "PATCH KIT", "TOW CABLE"};
static const char *effect[] = {"RESTORE HALF A CHARGE", "REPAIR HALF THE HULL",
                               "RETURN WITH ALL CARGO"};
static const int prices[] = {45, 55, 140};
static const char *finds[] = {"BRASS KEY",  "SHIFT BELL",  "AMMONITE",    "DENTED FLASK",
                              "DRILL HEAD", "SIGNAL LAMP", "RAIL SPIKE",  "TICKET 09",
                              "GLASS REED", "PRISM",       "FIELD TAPE",  "SILENT RADIO",
                              "FIRED CLAY", "HEAT SHIELD", "RELAY COIL",  "FUSED WATCH",
                              "STONE EYE",  "TUNING FORK", "LAST LETTER", "SEED VAULT"};
static const char *story[] = {
    "YOUR GRANDFATHER CUT THIS KEY.",   "THE LAST SHIFT NEVER CLOCKED OUT.",
    "A SEA ONCE COVERED THIS VALLEY.",  "THE INITIALS MATCH YOURS.",
    "SOMETHING BENT A STEEL BIT.",      "IT BLINKS TWICE EVERY MINUTE.",
    "THE OLD RAILS RAN STRAIGHT DOWN.", "ONE WAY TO THE LOWER GARDEN.",
    "IT HUMS WHEN YOU TURN NORTH.",     "LIGHT INSIDE MOVES LIKE WATER.",
    "LOG 8. WE FOUND ROOTS IN STONE.",  "A HEARTBEAT ON EVERY CHANNEL.",
    "LEAF PRINTS SURVIVED THE FIRE.",   "THE CREW BUILT A SHELTER HERE.",
    "THEY SENT POWER DOWN THE SHAFT.",  "ALL THE CLOCKS STOPPED AT DAWN.",
    "ITS PUPIL FOLLOWS YOUR LIGHT.",    "THE ROCK SINGS BACK IN TUNE.",
    "IF IT WAKES. BRING IT HOME.",      "ONE SOCKET IS STILL EMPTY."};

struct mine {
    unsigned seed;
    unsigned char holes[(CELLS + 7) / 8];
    int lift[STOPS], deepest, won;
};
struct save {
    unsigned magic;
    struct mine world[2];
    int active, cycle, trips, cash, earned, level[6], stock[3], seen, found, bag[ORES], tool;
    int below, armor, maxdepth, dir, returnStop, playtime;
    float x, y, battery;
};
static struct save s;
_Static_assert(sizeof s <= BA_MAX_STATE, "Save too large");
#define site (s.world[s.active])
static unsigned char land[CELLS];
static int relicAt[FINDS], mode, sel, tab, backTo, record, hasGame, benchmark;
static unsigned frame;
static int held[4], cut, thrust, face = 1, aim = 1, work = -1, progress, required, scan, flash,
                                 toast, shake, bounce, scannerWait;
static int lost, sold, profit, tripDepth, newLift, gamepadHint;
static char msg[64];
static float vx, vy, cameraX, cameraY;
static unsigned hash(unsigned n) {
    n ^= n >> 16;
    n *= 0x7feb352dU;
    n ^= n >> 15;
    n *= 0x846ca68bU;
    return n ^ (n >> 16);
}
static float clamp(float n, float lo, float hi) { return fminf(hi, fmaxf(lo, n)); }
static int zone(int row) {
    int z = 0;
    while (z < 4 && row >= edge[z + 1])
        z++;
    return z;
}
static int depth(void) { return (int)clamp(s.y / T * 2, 0, 1000); }
static int cellX(void) { return (int)(s.x / T); }
static int cellY(void) { return (int)floorf(s.y / T); }
static int batteryMax(void) { return 100 + 55 * s.level[BAT]; }
static int hullMax(void) { return 100 + 35 * s.level[ARMOR]; }
static int capacity(void) { return 8 + s.level[HOLD] * 5; }
static int load(void) {
    int n = 0;
    for (int i = 0; i < ORES; i++)
        n += s.bag[i];
    return n;
}
static int worth(void) {
    int n = 0;
    for (int i = 0; i < ORES; i++)
        n += s.bag[i] * ore[i].value;
    return n;
}
static int cost(int i) {
    static const int price[] = {95, 530, 2450, 9600, 26800};
    return s.level[i] == 5 ? 0 : price[s.level[i]] * (i == DRILL ? 100 : i == BAT ? 90 : 70) / 100;
}
static int bits(unsigned v) { return __builtin_popcount(v); }
static int tile(int x, int y) {
    if (x < 0 || x >= W || y >= H)
        return STONE;
    return y < 0 ? AIR : land[y * W + x];
}
static int solid(int x, int y) {
    int t = tile(x, y);
    return t != AIR && t != WATER && t != HEAT && t != MAGMA;
}
static void dig(int i) {
    site.holes[i / 8] |= 1 << (i % 8);
    land[i] = AIR;
}
static int topStop(void) {
    int j = 0;
    for (int i = 1; i < STOPS; i++)
        if (site.lift[i])
            j = i;
    return j;
}
static void generate(void) {
    unsigned seed = site.seed;
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            int i = y * W + x, z = zone(y);
            unsigned h = hash(seed + i), v = hash(seed + (x / 3) + (y / 3) * 97);
            int a = h % 100 < 22 ? STONE : EARTH;
            if ((h >> 9) % 100 < 13 + ((v % 7 == 0) ? 28 : 0)) {
                int base[] = {0, 2, 5, 7, 9};
                int pick = (h >> 17) % 10;
                a = ORE + base[z] + (pick < 5 ? 0 : pick < 9 ? 1 : 2);
            }
            land[i] = a;
        }
    // Erode pockets in the strata. A small number hold water or hot gas.
    for (int j = 0; j < 330; j++) {
        unsigned h = hash(seed ^ ((j + 1) * 8039u));
        int cx = 4 + h % (W - 8), cy = 7 + (h >> 8) % (H - 13), rx = 2 + (h >> 17) % 6,
            ry = 1 + (h >> 22) % 4;
        for (int y = -ry; y <= ry; y++)
            for (int x = -rx; x <= rx; x++) {
                if (x * x * ry * ry + y * y * rx * rx > rx * rx * ry * ry || cx + x < 0 ||
                    cx + x >= W)
                    continue;
                int a = AIR;
                if (cy >= 75 && j % 4 == 0 && y > 0)
                    a = cy >= 300 ? MAGMA : WATER;
                else if (cy >= 300 && j % 6 == 1)
                    a = HEAT;
                land[(cy + y) * W + cx + x] = a;
            }
    }
    for (int j = 0; j < FINDS; j++) {
        int z = j / 4, span = (edge[z + 1] - edge[z]) / 4;
        unsigned h = hash(seed + j * 97u);
        int x = j == 0 ? MID + 2 : 6 + h % (W - 12),
            y = j == 0 ? 6 : edge[z] + j % 4 * span + 3 + (h >> 8) % (span - 7);
        if (y > 493)
            y = 493;
        relicAt[j] = y * W + x;
        land[relicAt[j]] = RELIC + j;
    }
    // A legible first dig and a final, discoverable chamber below the town.
    for (int x = MID - 4; x <= MID + 4; x++)
        land[x] = EARTH;
    for (int y = 1; y < 9; y++)
        land[y * W + MID] = y == 1 || y == 4 ? ORE + 1 : y == 3 ? ORE : EARTH;
    land[2 * W + MID - 1] = ORE + 2;
    land[4 * W + MID + 1] = ORE + 1;
    for (int y = 495; y < 500; y++)
        for (int x = MID - 5; x <= MID + 5; x++)
            land[y * W + x] = AIR;
    land[500 * W + MID] = CORE;
    for (int i = 0; i < CELLS; i++)
        if (site.holes[i / 8] & (1 << (i % 8)))
            land[i] = AIR;
}
static void toastf(const char *fmt, ...) {
    va_list a;
    va_start(a, fmt);
    vsnprintf(msg, sizeof msg, fmt, a);
    va_end(a);
    toast = 158;
}

// The mixer reads controls only through atomics. All oscillators live on the audio thread.
static atomic_int sound, motor, music;
static void fx(int freq) { atomic_store(&sound, freq); }
static float triangle(float *p, float hz) {
    *p += hz / 48000;
    if (*p >= 1)
        *p -= 1;
    return fabsf(*p - .5f) * 4 - 1;
}
static void audio(int16_t *out, int frames) {
    static const int tune[] = {330, 494, 587, 659, 0,   494, 440, 392, 294, 440, 494,
                               587, 494, 0,   392, 294, 262, 330, 392, 523, 0,   392,
                               494, 440, 247, 370, 440, 494, 370, 330, 294, 0};
    static const int bass[] = {165, 147, 131, 123};
    static float p, q, t, u, amp, pitch, hum, wind, fade;
    static unsigned beat, rng = 71;
    static int last;
    int hit = atomic_exchange(&sound, 0), m = atomic_load(&music), dr = atomic_load(&motor);
    if (last != m) {
        beat = 0;
        fade = 0;
        last = m;
    }
    if (hit) {
        amp = 4700;
        pitch = hit;
    }
    for (int i = 0; i < frames; i++) {
        rng = rng * 1664525u + 1013904223u;
        float noise = ((int)(rng >> 16) - 32768) / 32768.f;
        wind += .027f * (noise - wind);
        int step = m ? 19000 : 10900, j = beat / step % 32;
        float env = 1 - (float)(beat % step) / step;
        float note = tune[j];
        if (m) {
            note = tune[(j * 3) % 32] * (.50f - .035f * m);
            if (j % 4 == 1)
                note = 0;
        }
        fade = fminf(1, fade + .00008f);
        float lead = note ? triangle(&p, note) * env * env * 1750 : 0;
        float pad = triangle(&q, bass[j / 8] * (m ? .375f : .5f)) * 750;
        float wave = fade * (lead + pad + wind * (m ? 1150 : 180));
        hum += .002f * (dr - hum);
        if (hum > .5f)
            wave += triangle(&t, 42 + hum) * 610 + noise * hum * 7;
        wave +=
            amp * (pitch < 180 ? noise * .65f + triangle(&u, pitch) * .35f : triangle(&u, pitch));
        amp *= .99957f;
        if (amp < .01f)
            amp = 0;
        out[i * 2] = (int16_t)(wave + lead * .12f);
        out[i * 2 + 1] = (int16_t)(wave - lead * .12f);
        beat++;
    }
}
struct mote {
    float x, y, dx, dy;
    unsigned c;
    int life;
};
static struct mote dust[96];
static unsigned spark;
static void spray(float x, float y, int n, unsigned color) {
    for (int j = 0; j < n; j++) {
        unsigned h = hash(++spark);
        dust[spark % 96] = (struct mote){x,
                                         y,
                                         ((int)(h % 33) - 16) * .052f,
                                         -.16f - (h >> 8) % 20 * .061f,
                                         j % 3 ? color : PAPER,
                                         12 + (int)(h >> 16) % 32};
    }
}
static void clear_keys(void) {
    memset(held, 0, sizeof held);
    cut = thrust = 0;
    atomic_store(&motor, 0);
}
static void lifecycle(enum ba_event event) { clear_keys(); }
static void screen(int page) {
    mode = page;
    sel = tab = 0;
    clear_keys();
    toast = 0;
    fx(480);
}
static void recenter(void) {
    cameraX = clamp(s.x - 128, 0, W * T - 256);
    cameraY = clamp(s.y - 96, -113, H * T - 192);
    vx = vy = 0;
    face = 1;
    aim = 1;
    work = -1;
    progress = scan = flash = bounce = shake = scannerWait = 0;
    memset(dust, 0, sizeof dust);
}
static void town(void) {
    s.y = -7;
    s.below = 0;
    s.battery = batteryMax();
    s.armor = hullMax();
    s.returnStop = topStop();
    screen(TOWN);
}
static void newGame(void) {
    memset(&s, 0, sizeof s);
    s.magic = 0x44504b31;
    s.world[0].seed = hash((unsigned)time(NULL) ^ frame);
    s.stock[0] = 1;
    s.x = MID * T + 8;
    s.y = -7;
    s.stock[2] = 1;
    hasGame = 1;
    generate();
    town();
    screen(INTRO);
}
static void depart(void) {
    int i = s.returnStop ? site.lift[s.returnStop] - 1 : 0;
    s.x = s.returnStop ? (i % W) * T + 8 : MID * T + 8;
    s.y = s.returnStop ? (i / W) * T + 8 : -7;
    s.below = 1;
    s.trips++;
    tripDepth = depth();
    newLift = 0;
    recenter();
    screen(MINE);
    gamepadHint = s.trips == 1 ? 1 : 0;
    if (s.returnStop)
        toastf("LIFT STOP %d M", s.returnStop * 100);
}
static void income(int n) {
    s.cash += n;
    s.earned += n;
}
static void arrive(int failure) {
    lost = 0;
    if (failure) {
        int n = (load() + 1) / 2;
        for (int i = ORES - 1; i >= 0 && n; i--)
            while (n && s.bag[i]) {
                s.bag[i]--;
                lost++;
                n--;
            }
    }
    sold = load();
    profit = worth();
    income(profit);
    memset(s.bag, 0, sizeof s.bag);
    town();
    screen(REPORT);
    fx(failure ? 100 : 990);
    record = failure;
}
static void cycle(void) {
    if (!s.active || site.won) {
        s.active = 1;
        s.cycle++;
        site = (struct mine){.seed = hash(s.world[0].seed + 731u * s.cycle)};
    } else
        s.active = 0;
    generate();
    town();
}
static void useItem(void) {
    int item = s.tool;
    if (!s.stock[item]) {
        toastf("OUT OF STOCK");
        return;
    }
    if ((!item && s.battery >= batteryMax() - 1) || (item == 1 && s.armor == hullMax())) {
        toastf("ALREADY FULL");
        return;
    }
    s.stock[item]--;
    if (!item)
        s.battery = fminf(batteryMax(), s.battery + batteryMax() * .5f);
    if (item == 1)
        s.armor = (int)fminf(hullMax(), s.armor + hullMax() / 2);
    if (item == 2) {
        arrive(0);
        return;
    }
    screen(MINE);
    toastf("%s USED", supply[item]);
    fx(920);
}
static int nearLift(void) {
    for (int j = 1; j < STOPS; j++)
        if (site.lift[j]) {
            int i = site.lift[j] - 1;
            if (abs(cellY() - i / W) <= 1 && cellX() == i % W)
                return j;
        }
    return 0;
}
static void input(unsigned k, int down) {
    if (k >= BTN_DPAD_UP && k <= BTN_DPAD_RIGHT)
        held[k - BTN_DPAD_UP] = down;
    if (!down) {
        if (k == BTN_EAST)
            cut = 0;
        if (k == BTN_SOUTH)
            thrust = 0;
        return;
    }
    int a = k == BTN_EAST, b = k == BTN_SOUTH, x = k == BTN_NORTH, y = k == BTN_WEST;
    int lr = (k == BTN_DPAD_RIGHT) - (k == BTN_DPAD_LEFT);
    int ud = (k == BTN_DPAD_DOWN) - (k == BTN_DPAD_UP);
    int shoulder = (k == BTN_TR) - (k == BTN_TL);
    if (mode == MINE) {
        if (a)
            cut = 1;
        if (b)
            thrust = 1;
        if (x && !scannerWait) {
            if (s.battery <= 3) {
                toastf("LOW POWER");
                return;
            }
            scan = 420;
            scannerWait = 520;
            s.battery -= 2;
            fx(1180);
            gamepadHint = 0;
        }
        if (y && held[0] && nearLift()) {
            arrive(0);
            return;
        }
        if (y) {
            screen(BAG);
            return;
        }
        if (shoulder) {
            s.tool = (s.tool + shoulder + 3) % 3;
            toastf("%s X%d   Y TO USE", supply[s.tool], s.stock[s.tool]);
        }
        return;
    }
    if (mode == TITLE) {
        if (ud || lr) {
            sel = (sel + ud + lr + (hasGame ? 3 : 2)) % (hasGame ? 3 : 2);
            fx(430);
        }
        if (a) {
            if (sel == (hasGame ? 2 : 1)) {
                backTo = TITLE;
                screen(GUIDE);
            } else if (hasGame && sel)
                screen(RESET);
            else if (!hasGame)
                newGame();
            else if (s.below) {
                recenter();
                screen(MINE);
                toastf("SHIFT RESUMED");
            } else
                town();
        }
        return;
    }
    if (mode == RESET) {
        if (lr)
            sel = lr > 0;
        if (b || (a && !sel))
            screen(TITLE);
        else if (a)
            newGame();
        return;
    }
    if (mode == INTRO || mode == GUIDE) {
        if (b) {
            if (mode == INTRO)
                town();
            else
                screen(backTo);
        } else if (a || lr || ud) {
            if (lr < 0 || ud < 0) {
                if (tab)
                    tab--;
            } else if (++tab == 3) {
                if (mode == INTRO)
                    depart();
                else
                    screen(backTo);
            }
        }
        return;
    }
    if (mode == TOWN) {
        int n = s.world[0].won ? 6 : 5;
        if (ud) {
            sel = (sel + ud + n) % n;
            fx(480);
        }
        if (lr && !sel) {
            int stops = topStop() + 1;
            s.returnStop = (s.returnStop + lr + stops) % stops;
            fx(630);
        }
        if (b)
            screen(TITLE);
        if (a)
            switch (sel) {
            case 0:
                depart();
                break;
            case 1:
                screen(GARAGE);
                break;
            case 2:
                screen(SHOP);
                break;
            case 3:
                backTo = TOWN;
                screen(BOOK);
                break;
            case 4:
                backTo = TOWN;
                screen(GUIDE);
                break;
            case 5:
                if (!s.active && s.cycle) {
                    s.active = 1;
                    generate();
                    town();
                } else if (s.active && !site.won)
                    cycle();
                else
                    screen(NEWSEAM);
                break;
            }
        if (x && s.active) {
            s.active = 0;
            generate();
            town();
        }
        return;
    }
    if (mode == NEWSEAM) {
        if (b)
            town();
        else if (a)
            cycle();
        return;
    }
    if (mode == REPORT || mode == ENDING) {
        if (a || b) {
            town();
            if (mode == TOWN && profit >= cost(DRILL) && cost(DRILL))
                sel = 1;
        }
        return;
    }
    if (mode == FIND) {
        if (a || b)
            screen(MINE);
        return;
    }
    if (mode == GARAGE || mode == SHOP) {
        int n = mode == GARAGE ? 6 : 3;
        if (b) {
            int old = mode;
            town();
            sel = old == GARAGE ? 1 : 2;
            return;
        }
        if (ud) {
            sel = (sel + ud + n) % n;
            toast = 0;
            fx(460);
        }
        if (a) {
            int price = mode == GARAGE ? cost(sel) : prices[sel];
            if (!price || (mode == SHOP && s.stock[sel] >= 9)) {
                toastf("AT LIMIT");
                return;
            }
            if (price > s.cash) {
                toastf("NEED %d MORE", price - s.cash);
                fx(104);
                return;
            }
            s.cash -= price;
            if (mode == GARAGE) {
                s.level[sel]++;
                s.battery = batteryMax();
                s.armor = hullMax();
            } else
                s.stock[sel]++;
            toastf(mode == GARAGE ? "UPGRADED" : "RESTOCKED");
            fx(1240);
        }
        return;
    }
    if (mode == BAG) {
        if (b || y)
            screen(MINE);
        if (ud || shoulder || lr) {
            s.tool = (s.tool + 3 + ud + lr + shoulder) % 3;
            toast = 0;
            fx(425);
        }
        if (a)
            useItem();
        if (x)
            screen(MAP);
        if (k == BTN_SELECT) {
            backTo = BAG;
            screen(BOOK);
        }
        return;
    }
    if (mode == MAP) {
        if (b || x || y)
            screen(BAG);
        return;
    }
    if (mode == BOOK) {
        if (b) {
            screen(backTo);
            if (backTo == TOWN)
                sel = 3;
            return;
        }
        if (lr || shoulder) {
            tab = (tab + lr + shoulder + 3) % 3;
            sel = 0;
            fx(480);
        }
        int n = tab ? 10 : 12;
        if (ud) {
            sel = (sel + ud + n) % n;
            fx(510);
        }
    }
}
static int toughness(int t, int y) {
    int z = zone(y);
    return (t == STONE ? 137 : t == EARTH ? 54 : 83) * (6 + z * 3) / (6 + s.level[DRILL] * 2);
}
static void bore(int x, int y) {
    if (x < 0 || x >= W || y < 0 || y >= H || !solid(x, y)) {
        work = -1;
        progress = 0;
        return;
    }
    int i = y * W + x, t = land[i], need = t == CORE ? 5 : zone(y);
    if (s.level[DRILL] < need) {
        work = -1;
        progress = 0;
        toastf("NEED DRILL %d   RETURN TO TOWN", need);
        return;
    }
    if (i != work) {
        work = i;
        progress = 0;
        required = toughness(t, y);
    }
    atomic_store(&motor, t == STONE ? 123 : 74);
    if (frame % 5 == 0)
        spray(s.x + (aim == 0 ? face * 8 : 0), s.y + aim * 7, 2,
              t >= ORE && t < RELIC ? ore[t - ORE].color : gleam[zone(y)]);
    s.battery -= .012f;
    if (++progress < required)
        return;
    work = -1;
    progress = 0;
    dig(i);
    shake = 6;
    bounce = 7;
    spray(x * T + 8, y * T + 8, 14, gleam[zone(y)]);
    if (t == CORE) {
        site.won = 1;
        site.deepest = 1000;
        s.maxdepth = 1000;
        profit = worth() + 10000;
        income(profit);
        memset(s.bag, 0, sizeof s.bag);
        town();
        screen(ENDING);
        fx(1540);
    } else if (t >= RELIC) {
        record = t - RELIC;
        s.found |= 1 << record;
        income(75 * (1 + zone(y)));
        screen(FIND);
        fx(1270);
    } else if (t >= ORE) {
        int j = t - ORE;
        s.seen |= 1 << j;
        if (load() < capacity()) {
            s.bag[j]++;
            toastf("%s  +%d", ore[j].name, ore[j].value);
            fx(620 + j * 55);
        } else {
            toastf("HOLD FULL   ORE LOST");
            fx(140);
        }
    } else
        fx(t == STONE ? 90 : 195);
}

static int blocked(float x, float y) {
    int l = (int)floorf((x - 6) / T), r = (int)floorf((x + 6) / T);
    int a = (int)floorf((y - 6) / T), b = (int)floorf((y + 6) / T);
    return solid(l, a) || solid(l, b) || solid(r, a) || solid(r, b);
}
static void damage(int hp) {
    if (flash)
        return;
    flash = 96;
    shake = 17;
    s.armor -= hp;
    fx(75);
    toastf("HULL -%d", hp);
}
static void tick(void) {
    frame++;
    if (toast)
        toast--;
    if (shake)
        shake--;
    if (bounce)
        bounce--;
    atomic_store(&music, s.below ? zone(cellY()) + 1 : 0);
    if (mode != MINE)
        return;
    s.playtime++;
    if (flash)
        flash--;
    if (scan)
        scan--;
    if (scannerWait)
        scannerWait--;
    for (int i = 0; i < 96; i++) {
        struct mote *p = dust + i;
        if (!p->life)
            continue;
        p->x += p->dx;
        p->y += p->dy;
        p->dy += .045f;
        p->life--;
    }
    int dx = held[3] - held[2], dy = held[1] - held[0];
    if (dx)
        face = dx;
    if (dy)
        aim = dy;
    else if (dx)
        aim = 0;
    int x = cellX(), y = cellY(), under = tile(x, y), wet = under == WATER;
    int grounded = blocked(s.x, s.y + 1);
    if (cut || thrust)
        gamepadHint = 0;
    atomic_store(&motor, thrust ? 83 : dx ? 24 : 0);
    if (cut || thrust) {
        // Snap gently to the centre of a shaft so the tracks clear both edges.
        if ((aim != 0 || thrust) && !dx) {
            float target = x * T + 8, nx = s.x + clamp(target - s.x, -.76f, .76f);
            if (!blocked(nx, s.y))
                s.x = nx;
        }
    }
    if (cut) {
        bore(x + (aim ? 0 : face), y + aim);
        if (mode != MINE)
            return;
    } else {
        work = -1;
        progress = 0;
    }
    float velocity = dx * (wet ? .39f : .69f);
    vx += (velocity - vx) * (grounded ? .17f : .11f);
    if (!blocked(s.x + vx, s.y))
        s.x += vx;
    else
        vx = 0;
    if (thrust) {
        vy = fmaxf(vy - .086f, -(.88f + .19f * s.level[JET]));
        if (frame % 4 == 0)
            spray(s.x, s.y + 6, 1, TEAL);
    } else
        vy = fminf(vy + .047f, wet ? .45f : 1.58f);
    if (!blocked(s.x, s.y + vy))
        s.y += vy;
    else {
        if (vy > 1.52f && !wet && !thrust)
            damage(9);
        if (vy > .48f) {
            bounce = 12;
            spray(s.x, s.y + 6, 6, 0xdf9454);
        }
        vy = 0;
    }
    if (s.y < -18 && thrust) {
        arrive(0);
        return;
    }
    if (s.y < -18)
        s.y = -18;
    if (under == MAGMA || under == HEAT)
        damage(under == MAGMA ? 23 : 11);
    s.battery -= (.14f + (dx ? .08f : 0) + (thrust ? .58f : 0) + (wet ? .26f : 0)) / 120.f;
    if (s.battery <= 0 || s.armor <= 0) {
        arrive(s.armor <= 0 ? 2 : 1);
        return;
    }
    int m = depth();
    if (m > tripDepth)
        tripDepth = m;
    if (m > s.maxdepth)
        s.maxdepth = m;
    if (m > site.deepest)
        site.deepest = m;
    if (m >= 100 && m < 1000 && !site.lift[m / 100] && tile(cellX(), cellY()) == AIR) {
        site.lift[m / 100] = cellY() * W + cellX() + 1;
        newLift = m / 100;
        toastf("LIFT %d M    UP + Y TO RETURN", newLift * 100);
        fx(1480);
    }
    cameraX += (clamp(s.x - 128 + vx * 26, 0, W * T - 256) - cameraX) * .085f;
    cameraY += (clamp(s.y - 96 + vy * 19, -113, H * T - 192) - cameraY) * .087f;
}
static void init(int test) { benchmark = test; }
static void restart(void) {
    // Restart returns to the title. Only the separately confirmed New Game resets progress.
    if (benchmark) {
        newGame();
        depart();
        return;
    }
    screen(TITLE);
}
static void capture(void *dst) { memcpy(dst, &s, sizeof s); }
static int restore(const void *src) {
    struct save b;
    memcpy(&b, src, sizeof b);
    if (!b.magic)
        return 0;
    if (b.magic != 0x44504b31 || (unsigned)b.active > 1 || (unsigned)b.tool > 2 ||
        (unsigned)b.returnStop >= STOPS ||
        !(b.x >= 6 && b.x < W * T - 6 && b.y >= -19 && b.y < H * T && b.battery >= 0 &&
          b.battery <= 376))
        return -1;
    for (int i = 0; i < 6; i++)
        if ((unsigned)b.level[i] > 5)
            return -1;
    for (int i = 0; i < ORES; i++)
        if ((unsigned)b.bag[i] > 33)
            return -1;
    for (int j = 0; j < 2; j++)
        for (int i = 0; i < STOPS; i++)
            if ((unsigned)b.world[j].lift[i] > CELLS)
                return -1;
    s = b;
    tripDepth = depth();
    newLift = 0;
    hasGame = 1;
    generate();
    recenter();
    screen(TITLE);
    return 0;
}
static void trace(char *dst, size_t n) {
    snprintf(dst, n, "m=%d ore=%d bank=%d drill=%d", depth(), load(), s.cash, s.level[DRILL]);
}

// Four display pixels per art pixel. Text uses the full display grid.
static void r(int x, int y, int w, int h, unsigned c) {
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
static void txt(int x, int y, int scale, unsigned color, const char *fmt, ...) {
    char buf[100];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buf, sizeof buf, fmt, args);
    va_end(args);
    ba_text(x < 0 ? (1024 - (int)strlen(buf) * 6 * scale + scale) / 2 : x * 4, y * 4, scale, color,
            buf);
}
static unsigned tint(unsigned a, unsigned b, int f) {
    if (f < 0)
        f = 0;
    if (f > 256)
        f = 256;
    unsigned g = 256 - f;
    return ((((a & 0xff00ff) * g + (b & 0xff00ff) * f) >> 8) & 0xff00ff) |
           ((((a & 0xff00) * g + (b & 0xff00) * f) >> 8) & 0xff00);
}
static void rim(int x, int y, int w, int h, unsigned color) {
    r(x, y, w, 1, color);
    r(x, y + h - 1, w, 1, color);
    r(x, y, 1, h, color);
    r(x + w - 1, y, 1, h, color);
}
static void star(int x, int y, unsigned color) {
    r(x - 2, y, 5, 1, color);
    r(x, y - 2, 1, 5, color);
    r(x, y, 1, 1, PAPER);
}
static void gem(int x, int y, int id, int z) {
    unsigned c = ore[id].color;
    unsigned bright = tint(c, PAPER, 130);
    for (int j = -4; j <= 4; j++) {
        int w = 4 - abs(j) / 2;
        r(x - w * z, y + j * z, (2 * w + 1) * z, z, tint(c, NIGHT, j > 1 ? 100 : 20));
        r(x - w * z, y + j * z, (w + 1) * z, z, j < 0 ? bright : c);
    }
    r(x - z, y - 3 * z, z, 6 * z, bright);
    r(x - 2 * z, y - 3 * z, z * 3, z, PAPER);
}
static void relic(int x, int y, int i, int z) {
    unsigned c = gleam[i / 4];
    r(x - 5 * z, y - 4 * z, 11 * z, 9 * z, NIGHT);
    // Each row holds a nine-pixel silhouette, from the key to the seed vault.
    static const unsigned short stamps[FINDS][9] = {{0, 0, 224, 272, 287, 277, 224, 0, 0},
                                                    {16, 56, 124, 108, 238, 238, 511, 0, 16},
                                                    {124, 194, 313, 333, 341, 329, 306, 192, 112},
                                                    {56, 16, 56, 124, 254, 222, 254, 254, 124},
                                                    {511, 254, 127, 126, 62, 31, 28, 8, 8},
                                                    {56, 68, 254, 68, 84, 84, 68, 254, 124},
                                                    {254, 254, 56, 56, 56, 56, 56, 16, 16},
                                                    {0, 511, 257, 170, 186, 170, 257, 511, 0},
                                                    {6, 12, 8, 152, 88, 48, 16, 16, 16},
                                                    {16, 40, 40, 84, 84, 146, 146, 273, 511},
                                                    {0, 511, 257, 443, 427, 443, 257, 511, 0},
                                                    {2, 4, 8, 511, 265, 505, 277, 277, 511},
                                                    {254, 124, 124, 254, 254, 238, 254, 124, 56},
                                                    {16, 124, 511, 403, 403, 214, 108, 56, 16},
                                                    {56, 16, 254, 56, 254, 56, 254, 16, 56},
                                                    {56, 56, 124, 146, 157, 130, 124, 56, 56},
                                                    {0, 0, 124, 198, 313, 198, 124, 0, 0},
                                                    {68, 68, 68, 68, 68, 56, 16, 16, 16},
                                                    {0, 511, 387, 325, 297, 273, 257, 511, 0},
                                                    {254, 387, 325, 311, 273, 313, 273, 387, 254}};
    for (int a = 0; a < 9; a++)
        for (int b = 0; b < 9; b++)
            if (stamps[i][a] & (256 >> b))
                r(x + (b - 4) * z, y + (a - 4) * z, z, z, a < 3 ? PAPER : c);
}
static void rig(int x, int y, int dir, int up, int z, int running) {
    int j = running && bounce > 0 ? 1 : 0;
    int bit = frame / (running && cut ? 2 : 12) % 3;
#define R(X, Y, A, B, C) r(x + (dir > 0 ? (X) : -(X) - (A)) * z, y + (Y) * z, (A) * z, (B) * z, (C))
    // Treads, suspension and stubby thruster nozzles.
    R(-7, 3, 14, 4, 0x080e1d);
    R(-6, 4, 12, 2, 0x58627a);
    for (int i = 0; i < 4; i++) {
        R(-6 + i * 3, 4, 2, 2, 0x22263b);
        R(-6 + i * 3, 4, 1, 1, 0xa8afba);
    }
    if (running && fabsf(vx) > .07f)
        for (int k = 0; k < 4; k++)
            R(-6 + k * 3 + bit, 6, 1, 1, 0x828c93);
    y += j * z;
    R(-7, -3, 14, 7, NIGHT);
    R(-6, -3, 12, 6, 0xd96a1f);
    R(-6, -3, 12, 4, AMBER);
    R(-5, -7, 10, 5, NIGHT);
    R(-4, -7, 8, 2, 0xffd44d);
    R(-4, -5, 9, 4, 0x173047);
    R(-1, -4, 1, 2, TEAL);
    R(2, -4, 1, 2, TEAL);
    R(-5, -8, 1, 2, 0x8496af);
    R(-5, -9, 2, 1, frame % 92 < 48 ? CORAL : PAPER);
    R(-7, 0, 2, 3, LINE);
    R(4, -1, 2, 2, PAPER);
    R(-4, 1, 5, 1, 0x8c3f18);
    if (s.level[HOLD])
        R(-8, -5, 3, 5, 0x965635);
    if (s.level[BAT])
        R(-7, -4, 1, 3, TEAL);
    if (s.level[ARMOR])
        R(-6, 2, 12, 1, 0xa1b9cd);
    if (s.level[RADAR]) {
        R(-3, -9, 1, 2, TEAL);
        R(-4, -10, 3, 1, TEAL);
    }
    if (s.level[JET]) {
        R(-8, 2, 2, 4, 0x7a8dae);
        R(6, 2, 2, 4, 0x7a8dae);
    }
    if (running && thrust)
        for (int k = -1; k <= 1; k += 2) {
            R(k * 6 - 1, 6, 3, 4 + bit, 0x359bff);
            R(k * 6, 6, 1, 3 + bit, PAPER);
        }
    for (int i = 0; i < 7 + s.level[DRILL] / 2; i++) {
        int w = 3 - i / 3;
        unsigned c = (i + bit) % 3 == 0 ? 0x506282 : s.level[DRILL] >= 3 ? 0xffda72 : 0xbac9d0;
        if (!up) {
            R(6 + i, -w, 1, w * 2 + 1, c);
            R(6 + i, -w, 1, 1, PAPER);
        } else {
            R(-w, up * (6 + i), 2 * w + 1, 1, c);
            R(-w, up * (6 + i), 1, 1, PAPER);
        }
    }
#undef R
}
static void skyline(int ground, int shift) {
    for (int y = 0; y < ground; y += 3)
        r(0, y, 256, 3, tint(0x384c97, 0xffb97a, y * 256 / ground));
    for (int k = -12; k <= 12; k++) {
        int w = (int)sqrtf(145 - k * k);
        r(194 - w, ground - 46 + k, w * 2, 1, 0xffea9a);
    }
    for (int a = 0; a < 3; a++) {
        for (int x = 0; x < 256; x += 2) {
            float xx = x + shift * (.1f + .12f * a);
            int h = 33 - a * 9 + 9 * sinf(xx * .057f + a * 5) + 4 * sinf(xx * .121f + a) +
                    hash((unsigned)(xx / 3)) % 4;
            r(x, ground - h, 2, h, a == 0 ? 0x78548a : a == 1 ? 0x4b477a : 0x283553);
        }
    }
    for (int i = 0; i < 24; i++) {
        int x = i * 12 - shift % 12, y = ground - 5 - hash(i) % 19;
        for (int j = 0; j < 12; j++)
            r(x - j / 2, y + j, j + 1, 2, 0x162b43);
        r(x - 1, y + 10, 3, ground - y - 10, 0x162b43);
    }
    r(0, ground - 8, 256, 8, 0x172438);
}
static void hut(int x, int y, int w, int h, int style) {
    unsigned col = style ? 0x9e4930 : 0x2a6871;
    r(x, y - h, w, h, col);
    for (int j = 0; j < h; j += 4)
        r(x, y - h + j, w, 1, tint(col, NIGHT, 80));
    r(x + 5, y - h - 10, 5, 11, 0x45354c);
    for (int i = 0; i < 3; i++) {
        int p = (frame / 6 + i * 8) % 25;
        r(x + 4 + p / 3, y - h - 10 - p, 4 + p / 7, 3, tint(0xe3bbac, 0x9a709a, p * 8));
    }
    r(x - 3, y - h - 3, w + 6, 5, 0x14213b);
    r(x - 3, y - h - 4, w + 6, 2, 0xffcd78);
    for (int j = 3; j < w - 6; j += 10) {
        r(x + j, y - h + 6, 8, 8, NIGHT);
        r(x + j + 1, y - h + 7, 5, 5, AMBER);
        r(x + j + 3, y - h + 7, 1, 5, col);
    }
    r(x + w / 2 - 7, y - 14, 14, 14, NIGHT);
    r(x + w / 2 - 5, y - 12, 10, 12, 0x654553);
    r(x, y - 1, w, 1, 0xd69250);
}
static void bar(int x, int y, int w, int h, int val, int max, unsigned c) {
    r(x, y, w, h, LINE);
    if (val > 0)
        r(x, y, w * val / max, h, c);
}
static void stone(int x, int y, int i, int z, int light) {
    int t = land[i];
    unsigned a = hash(i + site.seed), base = soil[z];
    if (t == STONE)
        base = tint(base, 0x172337, 114);
    unsigned col = tint(0x0e1123, base, light);
    unsigned dark = tint(col, NIGHT, 65), shine = tint(col, gleam[z], light / 3);
    r(x, y, T, T, col);
    int cx = i % W, cy = i / W;
    // Bevel only exposed walls, so untouched rock reads as one stratum.
    if (!solid(cx, cy - 1)) {
        r(x, y, 16, 2, shine);
        r(x + 1, y + 2, 3, 1, shine);
        r(x + 10, y + 2, 5, 1, shine);
    }
    if (!solid(cx, cy + 1))
        r(x, y + 14, 16, 2, dark);
    if (!solid(cx - 1, cy))
        r(x, y, 2, 16, shine);
    if (!solid(cx + 1, cy))
        r(x + 14, y, 2, 16, dark);
    for (int j = 0; j < 5; j++) {
        int u = x + 1 + a % 10, v = y + 2 + (a >> 8) % 11;
        r(u, v, 2 + (a >> 5) % 4, 1 + (a >> 11) % 2, j == 2 ? shine : dark);
        a = hash(a);
    }
    if (t == CORE) {
        r(x, y, 16, 16, 0x214c57);
        rim(x + 1, y + 1, 14, 14, TEAL);
        gem(x + 8, y + 8, 10, 1);
        star(x + 6, y + 6, PAPER);
    } else if (t >= RELIC) {
        relic(x + 7, y + 8, t - RELIC, 1);
    } else if (t >= ORE) {
        int k = t - ORE;
        if (light > 58) {
            r(x + 2, y + 3, 12, 10, dark);
            gem(x + 7, y + 8, k, 1);
            r(x + 12, y + 3, 3, 2, ore[k].color);
            r(x + 2, y + 11, 2, 3, ore[k].color);
            if ((frame + i) % 188 < 12)
                star(x + 10, y + 5, PAPER);
        }
    }
    if (work == i) {
        for (int j = 0; j < progress * 12 / required; j++) {
            r(x + 3 + j / 2 + (j % 3), y + 2 + j, 2, 2, NIGHT);
            if (j > 6)
                r(x + 13 - j / 2, y + j - 3, 2, 2, NIGHT);
        }
    }
}
static void scene(void) {
    int sx = (int)cameraX + (shake ? (int)(hash(frame) % 3) - 1 : 0), sy = (int)cameraY;
    int cx = cellX(), cy = cellY(), z = zone(cy);
    int px = (int)s.x - sx, py = (int)s.y - sy;
    r(0, 0, 256, 192, NIGHT);
    if (sy < 0) {
        skyline(-sy, sx);
        hut(MID * T - sx - 64, -sy, 41, 32, 1);
        hut(MID * T - sx + 42, -sy, 43, 26, 0);
        for (int k = -1; k <= 1; k += 2)
            r(MID * T - sx + 8 + k * 19, -sy - 42, 3, 42, 0x553740);
        r(MID * T - sx - 13, -sy - 45, 45, 6, 0x20213a);
        for (int k = 0; k < 6; k++)
            r(MID * T - sx - 10 + k * 7, -sy - 44, 3, 4, AMBER);
    }
    for (int y = sy / T; y <= sy / T + 12; y++)
        for (int x = sx / T; x <= sx / T + 16; x++) {
            if (y < 0 || x < 0 || x >= W || y >= H)
                continue;
            int i = y * W + x, xx = x * T - sx, yy = y * T - sy, d = zone(y), t = land[i];
            int dx = x - cx, dy = y - cy, dist = dx * dx + dy * dy;
            int light = (int)clamp(239 - dist * 8, 20, 245);
            if (dx * face > 0 && abs(dy) * 2 <= abs(dx) + 1)
                light += 48;
            if (y < 4)
                light += 90 - 20 * y;
            if (scan && dist <= (5 + s.level[RADAR]) * (5 + s.level[RADAR]))
                light += 88;
            if (t >= RELIC || t == CORE)
                light += 90;
            light = (int)clamp(light, 18, 256);
            if (solid(x, y))
                stone(xx, yy, i, d, light);
            else {
                unsigned bg = tint(0x080c19, soil[d], light / 5);
                r(xx, yy, 16, 16, bg);
                if (site.holes[i / 8] & (1 << (i % 8))) {
                    if (solid(x - 1, y))
                        r(xx + 1, yy, 1, 16, tint(bg, soil[d], 65));
                    if (y % 6 == 0) {
                        r(xx, yy, 16, 2, 0x443647);
                        r(xx + 1, yy + 2, 2, 2, LINE);
                        r(xx + 13, yy + 2, 2, 2, LINE);
                    }
                } else if (hash(i) % 6 == 0) {
                    r(xx + 3, yy, 2, 7, 0x262740);
                    r(xx + 5, yy + 1, 1, 4, LINE);
                    r(xx + 3, yy + 7 + (frame / 6 + i) % 9, 1, 2, gleam[d]);
                }
                if (t == WATER || t == MAGMA) {
                    unsigned c = t == WATER ? 0x1670a2 : 0xe34928;
                    r(xx, yy, 16, 16, c);
                    if (tile(x, y - 1) != t)
                        r(xx, yy, 16, 2, t == WATER ? TEAL : AMBER);
                    r(xx + 2 + (frame / 11 + i) % 6, yy + 7, 7, 1, tint(c, PAPER, 93));
                    r(xx + 3 + (i % 8), yy + 14 - (frame / 5 + i) % 12, 2, 2,
                      t == WATER ? 0x389ddd : AMBER);
                } else if (t == HEAT) {
                    for (int j = 0; j < 3; j++)
                        r(xx + 2 + j * 4, yy + 14 - (j * 3 + frame / 4) % 15, 2, 4,
                          j == 1 ? AMBER : CORAL);
                }
            }
        }
    for (int j = 1; j < STOPS; j++)
        if (site.lift[j]) {
            int i = site.lift[j] - 1, x = i % W * T - sx, y = i / W * T - sy;
            rim(x, y, 16, 16, TEAL);
            r(x + 1, y + 2, 14, 3, TEAL);
        }
    for (int i = 0; i < 96; i++)
        if (dust[i].life)
            r((int)dust[i].x - sx, (int)dust[i].y - sy, 2, 2, dust[i].c);
    if (scan) {
        int rad = (420 - scan) * 2;
        if (rad < 171)
            for (int i = 0; i < 140; i++)
                r(px + rad * cosf(i * .045f), py + rad * sinf(i * .045f), 1, 1, TEAL);
    }
    rig(px, py, face, aim, 1, 1);
    if (work >= 0)
        bar(px - 10, py - 15, 20, 2, progress, required, AMBER);
    if (flash > 72)
        rim(1, 1, 254, 190, CORAL);
    r(0, 0, 256, 19, NIGHT);
    r(0, 18, 256, 1, LINE);
    txt(4, 6, 4, PAPER, "%04dM", depth());
    txt(40, 4, 2, DIM, "POWER");
    bar(40, 10, 58, 4, (int)s.battery, batteryMax(),
        s.battery < batteryMax() * .23f ? CORAL : TEAL);
    txt(104, 4, 2, DIM, "HULL");
    bar(104, 10, 40, 4, s.armor, hullMax(), CORAL);
    txt(151, 6, 3, load() >= capacity() ? CORAL : AMBER, "%02d/%02d", load(), capacity());
    txt(181, 6, 3, PAPER, "%d CR", worth());
    if (nearLift() || toast || gamepadHint || scan || s.battery < batteryMax() * .23f ||
        load() >= capacity() || cy > 475) {
        r(4, 173, 248, 15, NIGHT);
        if (toast)
            txt(-1, 178, 3, AMBER, "%s", msg);
        else if (nearLift() && !scan)
            txt(-1, 178, 3, TEAL, "UP + Y   LIFT TO TOWN");
        else if (gamepadHint)
            txt(-1, 178, 3, TEAL, "HOLD DOWN + A TO DIG    B TO FLY");
        else if (s.battery < batteryMax() * .23f)
            txt(-1, 178, 3, CORAL, "LOW POWER   Y SUPPLIES   B ASCEND");
        else if (cy > 475 && !site.won)
            txt(-1, 178, 3, TEAL, "SIGNAL  %d M %s", abs(cx - MID) * 2,
                cx == MID  ? "BELOW"
                : cx < MID ? "RIGHT"
                           : "LEFT");
        else if (scan) {
            int j = -1, best = 999999;
            for (int k = 0; k < FINDS; k++) {
                int i = relicAt[k], a = i % W - cx, b = i / W - cy;
                if (land[i] >= RELIC && a * a + b * b < best) {
                    best = a * a + b * b;
                    j = k;
                }
            }
            if (j < 0)
                txt(-1, 178, 3, TEAL, "SCAN COMPLETE");
            else {
                int u = relicAt[j] % W - cx, v = relicAt[j] / W - cy;
                txt(-1, 178, 3, TEAL, "RELIC   %dM %s   %dM %s", abs(u) * 2,
                    u < 0 ? "LEFT" : "RIGHT", abs(v) * 2, v < 0 ? "UP" : "DOWN");
            }
        } else
            txt(-1, 178, 3, AMBER, "FULL   B TO FLY UP AND SELL");
    }
    if (frame < 330 || cy < 4 || scan) {
        r(3, 21, 8 + 3 * strlen(zones[z]), 9, NIGHT);
        txt(6, 24, 2, gleam[z], "%s", zones[z]);
    }
}
static void heading(const char *name) {
    r(0, 0, 256, 192, NIGHT);
    r(0, 0, 256, 24, PANEL);
    r(0, 23, 256, 1, AMBER);
    txt(8, 7, 5, PAPER, "%s", name);
    txt(174, 9, 3, AMBER, "%d CR", s.cash);
}
static void footer(const char *message) {
    r(0, 174, 256, 18, PANEL);
    txt(-1, 180, 3, toast ? AMBER : DIM, "%s", toast ? msg : message);
}
static void row(int y, int id, const char *name, const char *value) {
    int on = sel == id;
    r(8, y, 240, 15, on ? AMBER : PANEL);
    if (on)
        r(9, y + 2, 2, 11, NIGHT);
    txt(15, y + 5, 3, on ? NIGHT : PAPER, "%s", name);
    txt(162, y + 5, 3, on ? NIGHT : TEAL, "%s", value);
}
static unsigned art[100][240];
static int gotArt;
static void title(void) {
    if (!gotArt) {
        gotArt = -1;
        FILE *f = fopen("/opt/brickade/deeppocket/cover.bgra", "rb");
        if (f) {
            static unsigned line[960 * 4];
            int y = 0;
            for (; y < 100 && fread(line, sizeof line, 1, f) == 1; y++)
                for (int i = 0; i < 240; i++)
                    art[y][i] = line[960 + 4 * i + 1] & 0xffffff;
            if (y == 100)
                gotArt = 1;
            fclose(f);
        }
    }
    r(0, 0, 256, 192, NIGHT);
    if (gotArt == 1) {
        for (int y = 0; y < 100; y++)
            for (int x = 0; x < 240; x++)
                r(x + 8, y + 7, 1, 1, art[y][x]);
    } else {
        skyline(107, 0);
        rig(121, 68, 1, 0, 4, 0);
    }
    r(29, 89, 198, 29, 0x080b18);
    r(29, 88, 198, 2, AMBER);
    txt(-1, 96, 10, AMBER, "DEEP POCKET");
    const char *items[] = {"CONTINUE", "NEW GAME", "HOW TO PLAY"};
    for (int i = 0; i < (hasGame ? 3 : 2); i++) {
        int y = 124 + i * 16;
        if (sel == i)
            r(67, y, 122, 14, TEAL);
        txt(-1, y + 4, 3, sel == i ? NIGHT : PAPER, "%s", items[i + !hasGame]);
    }
    txt(-1, 179, 3, DIM, "COPPER CREEK   /   A SELECT");
}
static void village(void) {
    r(0, 0, 256, 192, NIGHT);
    skyline(58, 0);
    hut(12, 58, 48, 24, 0);
    hut(189, 58, 52, 30, 1);
    rig(121, 46, 1, 0, 2, 0);
    r(0, 59, 256, 16, PANEL);
    txt(8, 64, 3, PAPER, "COPPER CREEK");
    txt(158, 64, 3, AMBER, "%d CR", s.cash);
    char stop[32];
    if (s.returnStop)
        snprintf(stop, sizeof stop, "%d M", s.returnStop * 100);
    else
        strcpy(stop, "SURFACE");
    row(78, 0, "DESCEND", stop);
    row(94, 1, "WORKSHOP", "UPGRADES");
    row(110, 2, "SUPPLY SHOP", "GEAR");
    row(126, 3, "FIELD BOOK", "FINDS");
    row(142, 4, "HOW TO PLAY", "GUIDE");
    if (s.world[0].won)
        row(158, 5,
            s.active && site.won ? "NEW SEAM"
            : s.active           ? "MAIN MINE"
            : s.cycle            ? "BONUS MINE"
                                 : "NEW SEAM",
            "ENDLESS");
    footer(s.active                ? "X MAIN MINE    A SELECT"
           : sel == 0 && topStop() ? "LEFT/RIGHT LIFT   A GO"
                                   : "UP/DOWN CHOOSE    A SELECT");
}
static void workshop(void) {
    int garage = mode == GARAGE;
    heading(garage ? "WORKSHOP" : "SUPPLY SHOP");
    char val[32];
    for (int i = 0; i < (garage ? 6 : 3); i++) {
        int price = garage ? cost(i) : prices[i];
        if (price)
            snprintf(val, sizeof val, "%d CR", price);
        else
            strcpy(val, "MAX");
        int y = 30 + i * 19;
        row(y, i, garage ? part[i] : supply[i], val);
        if (garage) {
            for (int j = 0; j < 5; j++)
                r(96 + 10 * j, y + 5, 8, 5,
                  s.level[i] > j ? (i == sel ? NIGHT : TEAL)
                  : i == sel     ? 0xc77b30
                                 : LINE);
        } else
            txt(105, y + 5, 3, sel == i ? NIGHT : TEAL, "X%d", s.stock[i]);
    }
    if (!garage)
        rig(121, 114, 1, 0, 2, 0);
    txt(-1, 151, 3, PAPER, "%s", garage ? perk[sel] : effect[sel]);
    if (garage)
        txt(-1, 163, 2, DIM, "CURRENT LEVEL %d / 5", s.level[sel]);
    footer("A BUY    B BACK");
}
static void bag(void) {
    heading("CARGO");
    txt(10, 32, 3, AMBER, "%d / %d    VALUE %d CR", load(), capacity(), worth());
    for (int i = 0; i < 12; i++) {
        int x = 12 + 39 * (i % 6), y = 50 + i / 6 * 23;
        gem(x + 4, y, i, 1);
        txt(x + 14, y - 2, 3, s.bag[i] ? PAPER : LINE, "%d", s.bag[i]);
    }
    for (int i = 0; i < 3; i++) {
        char val[24];
        snprintf(val, sizeof val, "X%d", s.stock[i]);
        row(91 + i * 17, i, supply[i], val);
    }
    txt(-1, 148, 3, TEAL, "%s", effect[s.tool]);
    txt(-1, 162, 2, DIM, "L/R EQUIPMENT    SELECT FIELD BOOK");
    footer("A USE    X MAP    B RETURN");
}
static void book(void) {
    heading("FIELD BOOK");
    int offset = tab == 2 ? 10 : 0;
    txt(10, 31, 3, TEAL, tab ? "RELICS %d- %d     %d / 20 FOUND" : "MINERALS     %d / 12 FOUND",
        tab ? offset + 1 : bits(s.seen), offset + 10, bits(s.found));
    int count = tab ? 10 : 12;
    for (int i = 0; i < count; i++) {
        int id = i + offset, on = i == sel, known = tab ? s.found & (1 << id) : s.seen & (1 << id);
        int y = 44 + i * 10;
        r(9, y, 104, 9, on ? AMBER : PANEL);
        txt(13, y + 2, 3,
            on      ? NIGHT
            : known ? PAPER
                    : DIM,
            "%02d  %s", id + 1, known ? (tab ? finds[id] : ore[id].name) : "???");
    }
    int id = sel + offset;
    r(121, 44, 126, 99, PANEL);
    if (!tab && (s.seen & (1 << id))) {
        gem(182, 83, id, 6);
        txt(157, 125, 3, AMBER, "%d CR", ore[id].value);
    } else if (tab && (s.found & (1 << id))) {
        relic(182, 84, id, 6);
        txt(135, 125, 3, TEAL, "%s", zones[id / 4]);
        txt(-1, 155, 3, PAPER, "%s", story[id]);
    } else {
        txt(175, 70, 10, DIM, "?");
        if (tab)
            txt(135, 125, 3, TEAL, "%s", zones[id / 4]);
    }
    footer("L/R PAGE    UP/DOWN PICK    B BACK");
}
static void survey(void) {
    heading("SHAFT MAP");
    int start = clamp(cellY() - 34, 0, H - 68);
    r(8, 30, 160, 136, PANEL);
    for (int y = 0; y < 68; y++)
        for (int x = 0; x < W; x++) {
            int i = (start + y) * W + x;
            if (site.holes[i / 8] & (1 << (i % 8)))
                r(8 + x * 2, 30 + y * 2, 2, 2, gleam[zone(start + y)]);
            else if (!solid(x, start + y))
                r(8 + x * 2, 30 + y * 2, 2, 2, LINE);
        }
    for (int j = 1; j < STOPS; j++)
        if (site.lift[j]) {
            int i = site.lift[j] - 1, y = i / W - start;
            if (y >= 0 && y < 68)
                rim(6 + 2 * (i % W), 28 + 2 * y, 6, 6, TEAL);
        }
    star(8 + cellX() * 2, 30 + 2 * (int)clamp(cellY() - start, 0, 67),
         frame % 60 < 30 ? CORAL : PAPER);
    txt(175, 31, 3, DIM, "%d M", 2 * start);
    txt(175, 62, 3, CORAL, "ROVER %d M", depth());
    txt(175, 83, 3, TEAL, "LIFT %d M", 100 * topStop());
    txt(175, 104, 3, AMBER, "BEST %d M", site.deepest);
    txt(175, 159, 3, DIM, "%d M", 2 * (start + 67));
    footer("B CARGO");
}
static void guide(void) {
    const char *pages[][5] = {
        {"COPPER CREEK", "GRANDPA LEFT YOU THE MINE.", "HIS LAST NOTE READS",
         "FIND THE SEED AT 1000 M.", "BRING THE VALLEY BACK TO LIFE."},
        {"RUN THE RIG", "HOLD A + DIRECTION TO DRILL.", "FLY UP WITH B. BRAKE LONG FALLS.",
         "X SCANS FOR ORE AND RELICS.", "Y OPENS SUPPLIES AND THE MAP."},
        {"BRING IT HOME", "FLY ABOVE GROUND TO SELL AND REFILL.",
         "STRANDED? RESCUE COSTS HALF THE HAUL.", "BUY A BETTER DRILL FOR HARD ROCK.",
         "EVERY 100 M OPENS A NEW START POINT."}};
    r(0, 0, 256, 192, NIGHT);
    skyline(58, 0);
    hut(183, 58, 48, 26, 1);
    rig(81, 43, 1, 0, 2, 0);
    txt(-1, 68, 5, AMBER, "%s", pages[tab][0]);
    for (int i = 1; i < 5; i++)
        txt(-1, 79 + 15 * i, 3, PAPER, "%s", pages[tab][i]);
    for (int i = 0; i < 3; i++)
        r(109 + i * 14, 161, 10, 2, i == tab ? TEAL : LINE);
    footer(tab == 2 ? (mode == INTRO ? "A DESCEND    B TOWN" : "A BACK") : "A NEXT    B SKIP");
}
static void results(void) {
    if (mode == ENDING) {
        r(0, 0, 256, 192, NIGHT);
        skyline(83, 0);
        hut(16, 83, 40, 20, 0);
        rig(191, 69, -1, 0, 2, 0);
        r(124, 35, 8, 48, 0x803927);
        for (int j = 0; j < 45; j++) {
            unsigned h = hash(j);
            int x = 128 + (int)(h % 65) - 32, y = 19 + (h >> 8) % 22 + abs(x - 128) / 2;
            r(x - 6, y, 13, 12, h % 2 ? 0x299070 : TEAL);
            if ((frame / 22 + j) % 6 == 0)
                star(x, y, AMBER);
        }
        txt(-1, 95, 6, AMBER, "THE LAST SEED");
        txt(-1, 116, 3, PAPER, "THE FIRST TREE IN FORTY YEARS.");
        txt(-1, 130, 3, TEAL, "COPPER CREEK GROWS AGAIN.");
        txt(-1, 148, 3, AMBER, "1000 M    +%d CR    %d TRIPS", profit, s.trips);
        footer("A TOWN    ENDLESS SEAMS UNLOCKED");
        return;
    }
    if (mode == FIND) {
        heading("DISCOVERY");
        relic(124, 67, record, 6);
        txt(-1, 112, 5, AMBER, "%s", finds[record]);
        txt(-1, 132, 3, PAPER, "%s", story[record]);
        txt(-1, 151, 3, TEAL, "+%d CR    %d / 20 FOUND", 75 * (1 + record / 4), bits(s.found));
        footer("A CONTINUE");
        return;
    }
    heading(record ? "RESCUE" : "SHIFT REPORT");
    rig(128, 58, 1, 0, 3, 0);
    txt(-1, 91, 5, AMBER, "%d SOLD   +%d CR", sold, profit);
    txt(-1, 110, 3, PAPER, "TRIP %d    DEPTH %d M    BEST %d M", s.trips, tripDepth, site.deepest);
    if (record)
        txt(-1, 128, 3, CORAL, "%s    %d LOST", record == 1 ? "OUT OF POWER" : "HULL BREACH", lost);
    else if (newLift)
        txt(-1, 128, 3, TEAL, "NEW LIFT STOP   %d M", 100 * newLift);
    txt(-1, 149, 3, TEAL, "BATTERY AND HULL RESTORED");
    footer("A RETURN TO TOWN");
}
static void render(float fps, float worst) {
    switch (mode) {
    case TITLE:
        title();
        break;
    case MINE:
        scene();
        break;
    case TOWN:
        village();
        break;
    case GARAGE:
    case SHOP:
        workshop();
        break;
    case BAG:
        bag();
        break;
    case MAP:
        survey();
        break;
    case BOOK:
        book();
        break;
    case INTRO:
    case GUIDE:
        guide();
        break;
    case FIND:
    case REPORT:
    case ENDING:
        results();
        break;
    case RESET:
    case NEWSEAM:
        heading(mode == RESET ? "NEW GAME" : "ENDLESS");
        txt(-1, 75, 4, PAPER,
            mode == RESET ? "ERASE YOUR CURRENT GAME?" : "OPEN A FRESH BONUS MINE?");
        if (mode == RESET) {
            txt(62, 110, 4, sel ? DIM : AMBER, "KEEP");
            txt(154, 110, 4, sel ? CORAL : DIM, "ERASE");
        } else
            txt(-1, 110, 3, TEAL, "KEEP THE MAIN MINE AND YOUR GEAR.");
        footer(mode == RESET ? "LEFT/RIGHT CHOOSE   A CONFIRM   B BACK" : "A OPEN    B BACK");
        break;
    }
}
const struct ba_game game = {"deeppocket", "DEEP POCKET", 1,       sizeof s, init,
                             restart,      input,         tick,    render,   audio,
                             lifecycle,    capture,       restore, trace,    1};
