/*
 * engine/access/touch.c -- a phone's screen as a controller for a blind player.
 *
 * The screen reader stays on and hands the game's screen its touches (iOS:
 * Direct Touch, host/ios_view.m).  Nothing has to be found: a gesture works
 * anywhere on the screen, and the number of fingers says what it is for.
 *
 *   one finger     swipe: a step, or the D-pad     tap: directions to the chosen thing (or walk there)
 *                                                  double tap: A
 *   two fingers    swipe: the list of things       double tap: B
 *   three fingers  swipe: the lines of the screen  tap: SELECT    double tap: START
 *   four fingers                                   tap: what the gestures do here
 *
 * A stroke runs from the first finger down to the last one up, and is told by
 * how far its fingers moved on average, how long it took and how many there
 * were.  A tap waits for a second one before it counts as single.
 *
 * Only on a touch device (EIDOS_TOUCH_DEVICE=1) with speech on: anybody else has
 * the on-screen controller as ever.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "acc_binds.h"
#include "access.h"
#include "hooks.h"
#include "input.h"
#include "nav_int.h"
#include "settings.h"
#include "ui_lang.h"

/* Of the screen's shorter side, in thousandths; times in milliseconds. */
#define SWIPE_FAR    60
#define SWIPE_LONG 1000
#define TAP_WOBBLE   40
#define TAP_LONG    350
#define TAP_AGAIN   300
#define TAP3_LONG   500                 /* three fingers land less evenly */
#define TAP3_AGAIN  550
#define STALE      5000                 /* the system took the fingers and never said so */

#define PRESS        70                 /* a button is held this long, */
#define PAUSE        50                 /* and up this long before the next */
#define STEP_LONG   500                 /* a direction on the map: until the step begins, at most */

#define FINGERS 10
#define QUEUE    4

typedef struct Finger { uint64_t id; int sx, sy, x, y, down; } Finger;

static struct {
    Finger f[FINGERS];
    int n, down, most;                  /* seen in this stroke; down now; down at once */
    int side;                           /* the screen's shorter side */
    u32 start;
    int tap;                            /* a tap that may become a double one: its fingers */
    u32 tap_end;
} g_st;

static struct {
    u32 key[QUEUE];
    int n;
    u32 since;                          /* the first one has been down since; 0: not yet */
    u32 up;                             /* and the last one came up at */
    AccTile from;
    int step;                           /* it is a step on the map */
} g_q;

int acc_touch(void)
{
    static int phone = -1;

    if (phone < 0) {
        const char *t = getenv("EIDOS_TOUCH_DEVICE");

        phone = t != NULL && t[0] == '1';
    }
    return phone && acc_on();
}

static void press(u32 key)
{
    if (g_q.n < QUEUE) {
        g_q.key[g_q.n++] = key;
    }
}

/* A command is a key of the keyboard: what it does is written once. */
static void command(int key, unsigned mods)
{
    acc_key_event(key, mods);
}

/* ---- what a gesture does -------------------------------------------- */

enum { UP, DOWN, LEFT, RIGHT };

static void swipe(int way, int fingers)
{
    static const u32 dpad[4] = { BW_KEY_UP, BW_KEY_DOWN, BW_KEY_LEFT, BW_KEY_RIGHT };
    const unsigned at = acc_places();
    const int walk = (at & ACC_AT_WALK) != 0, list = walk || (at & ACC_AT_FLY) != 0;

    if (fingers == 1) {
        press(dpad[way]);
    } else if (fingers == 2 && list) {
        command(way == LEFT || way == UP ? SC_J : SC_L, way == UP || way == DOWN ? ACC_MOD_SHIFT : 0);
    } else if (fingers == 2 && (at & ACC_AT_BATTLE) != 0 && (way == UP || way == DOWN)) {
        command(SC_H, way == DOWN ? ACC_MOD_SHIFT : 0);
    } else if (fingers == 2) {
        static const u32 other[4] = { BW_KEY_X, BW_KEY_Y, BW_KEY_L, BW_KEY_R };

        press(other[way]);
    } else if (fingers == 3 && walk && (way == LEFT || way == RIGHT)) {
        command(SC_P, 0);
    } else if (fingers == 3) {
        command(way == UP || way == LEFT ? ACC_KEY_COMMA : ACC_KEY_PERIOD, way == LEFT || way == RIGHT ? ACC_MOD_SHIFT : 0);
    }
}

static void help(void)
{
    const unsigned at = acc_places();
    const int walk = (at & ACC_AT_WALK) != 0;

    acc_say(ACC_NOW, ui_tr("Double tap: A. Two-finger double tap: B. Swipe: move."));
    if (walk) {
        acc_say(ACC_QUEUE, eidos_settings_get(EIDOS_OPT_TOUCH_TAP) != 0
                           ? ui_tr("Tap: walk to the chosen thing, and again to stop.")
                           : ui_tr("Tap: directions to the chosen thing, and again to stop."));
        acc_say(ACC_QUEUE, ui_tr("Two-finger swipe left and right: the things around you. Up and down: the kind of thing."));
        acc_say(ACC_QUEUE, ui_tr("Three-finger double tap: the menu. Three-finger swipe right: where you are."));
        return;
    }
    if ((at & ACC_AT_BATTLE) != 0) {
        acc_say(ACC_QUEUE, ui_tr("Two-finger swipe up: your side. Down: the foe's side."));
    } else {
        acc_say(ACC_QUEUE, ui_tr("Two-finger swipe left and right: L and R. Up and down: X and Y."));
    }
    acc_say(ACC_QUEUE, ui_tr("Three-finger swipe down and up: the next line, the line before."));
    acc_say(ACC_QUEUE, ui_tr("Three-finger double tap: START. Three-finger tap: SELECT."));
}

static void tap(int fingers, int twice)
{
    const unsigned at = acc_places();
    const int walk = (at & ACC_AT_WALK) != 0;

    if (fingers == 1 && twice) {
        press(BW_KEY_A);
    } else if (fingers == 1 && walk) {
        command(SC_K, eidos_settings_get(EIDOS_OPT_TOUCH_TAP) != 0 ? ACC_MOD_SHIFT : 0);
    } else if (fingers == 1 && (at & ACC_AT_MENU) != 0) {
        command(SC_M, ACC_MOD_SHIFT);           /* the money */
    } else if (fingers == 2 && twice) {
        press(BW_KEY_B);
    } else if (fingers == 3) {
        /* on the walk the menu is X's, and START does nothing */
        press(twice ? (walk ? BW_KEY_X : BW_KEY_START) : (walk ? BW_KEY_Y : BW_KEY_SELECT));
    } else if (fingers >= 4) {
        help();
    }
}

/* Anything stops a walk; what was meant to stop it does nothing else. */
static int stops_a_walk(int fingers, int is_swipe)
{
    if (nav_route_mode() != NAV_WALK || (fingers == 2 && is_swipe)) {
        return 0;                       /* (the list stops it by itself) */
    }
    nav_route_any_key();
    return 1;
}

/* ---- telling them apart --------------------------------------------- */

static u32 again(int fingers) { return fingers >= 3 ? TAP3_AGAIN : TAP_AGAIN; }

static void single(void)
{
    const int n = g_st.tap;

    g_st.tap = 0;
    if (n != 0 && !stops_a_walk(n, 0)) {
        tap(n, 0);
    }
}

static void finished(u32 now)
{
    const u32 took = now - g_st.start;
    long dx = 0, dy = 0;
    int i, far = 0;

    for (i = 0; i < g_st.n; i++) {
        const int x = g_st.f[i].x - g_st.f[i].sx, y = g_st.f[i].y - g_st.f[i].sy;
        const int m = abs(x) > abs(y) ? abs(x) : abs(y);

        dx += x;
        dy += y;
        far = m > far ? m : far;
    }
    dx = dx * 1000 / (g_st.n * g_st.side);
    dy = dy * 1000 / (g_st.n * g_st.side);
    if (far * 1000 / g_st.side <= TAP_WOBBLE && took <= (g_st.most >= 3 ? TAP3_LONG : TAP_LONG)) {
        if (g_st.tap == g_st.most && g_st.start - g_st.tap_end <= again(g_st.most)) {
            g_st.tap = 0;
            if (!stops_a_walk(g_st.most, 0)) {
                tap(g_st.most, 1);
            }
            return;
        }
        single();
        g_st.tap = g_st.most;
        g_st.tap_end = now;
        return;
    }
    single();
    if ((labs(dx) >= SWIPE_FAR || labs(dy) >= SWIPE_FAR) && took <= SWIPE_LONG && !stops_a_walk(g_st.most, 1)) {
        swipe(labs(dx) > labs(dy) ? (dx > 0 ? RIGHT : LEFT) : (dy > 0 ? DOWN : UP), g_st.most);
    }
}

void acc_finger(uint64_t id, int kind, int x, int y, int side, uint32_t now)
{
    Finger *f = NULL;
    int i;

    if (!acc_touch() || side <= 0) {
        return;
    }
    if (g_st.down > 0 && now - g_st.start > STALE) {
        g_st.down = 0;
    }
    if (kind == 0 && g_st.down == 0) {
        g_st.n = g_st.most = 0;
        g_st.start = now;
        g_st.side = side;
    }
    for (i = 0; i < g_st.n; i++) {
        if (g_st.f[i].id == id && g_st.f[i].down) {
            f = &g_st.f[i];
        }
    }
    if (kind == 0 && f == NULL && g_st.n < FINGERS) {
        f = &g_st.f[g_st.n++];
        f->id = id;
        f->sx = x;
        f->sy = y;
        f->down = 1;
        g_st.most = ++g_st.down > g_st.most ? g_st.down : g_st.most;
    }
    if (f == NULL) {
        return;
    }
    f->x = x;
    f->y = y;
    if (kind == 2) {
        f->down = 0;
        if (--g_st.down == 0) {
            finished(now);
        }
    }
}

void acc_fingers_lost(void)
{
    memset(&g_st, 0, sizeof g_st);
    memset(&g_q, 0, sizeof g_q);
}

/* ---- the buttons ---------------------------------------------------- */

void acc_touch_held(uint32_t now, uint32_t *keys)
{
    const AccPlayer *p = nav_player();
    const u32 dirs = BW_KEY_UP | BW_KEY_DOWN | BW_KEY_LEFT | BW_KEY_RIGHT;
    int done;

    if (!acc_touch()) {
        return;
    }
    if (g_st.tap != 0 && g_st.down == 0 && now - g_st.tap_end > again(g_st.tap)) {
        single();
    }
    if (g_q.n == 0 || (g_q.since == 0 && now - g_q.up < PAUSE)) {
        return;
    }
    if (g_q.since == 0) {
        g_q.since = now != 0 ? now : 1;
        g_q.step = p != NULL && p->free && (g_q.key[0] & dirs) != 0;
        if (g_q.step) {
            g_q.from = p->at;
        }
    }
    /* a step: a short press only turns the player, so until the step begins */
    done = !g_q.step ? now - g_q.since >= PRESS
           : now - g_q.since >= STEP_LONG || p == NULL || p->moving || p->at.x != g_q.from.x || p->at.z != g_q.from.z;
    if (done) {
        g_q.up = now;
        g_q.since = 0;
        g_q.n--;
        memmove(g_q.key, g_q.key + 1, sizeof g_q.key - sizeof g_q.key[0]);
        return;
    }
    *keys |= g_q.key[0];
}

/* A button's gesture, for the hints; NULL: it has none here. */
const char *acc_touch_name(u32 mask)
{
    const int walk = (acc_places() & ACC_AT_WALK) != 0;

    switch (mask) {
    case BW_KEY_A:      return ui_tr("double tap");
    case BW_KEY_B:      return ui_tr("two-finger double tap");
    case BW_KEY_START:  return ui_tr("three-finger double tap");
    case BW_KEY_SELECT: return ui_tr("three-finger tap");
    case BW_KEY_X:      return walk ? ui_tr("three-finger double tap") : ui_tr("two-finger swipe up");
    case BW_KEY_Y:      return walk ? ui_tr("three-finger tap") : ui_tr("two-finger swipe down");
    case BW_KEY_L:      return ui_tr("two-finger swipe left");
    case BW_KEY_R:      return ui_tr("two-finger swipe right");
    case BW_KEY_UP:     return ui_tr("swipe up");
    case BW_KEY_DOWN:   return ui_tr("swipe down");
    case BW_KEY_LEFT:   return ui_tr("swipe left");
    case BW_KEY_RIGHT:  return ui_tr("swipe right");
    default:            return NULL;
    }
}
