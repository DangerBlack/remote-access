// Regole emerse dalle review: ogni caso era un difetto reale.
#include "game.h"
#include <stdio.h>
#include <string.h>
static Game g; static int bad;
static void check(bool ok, const char *what) { printf("  %s %s\n", ok ? "ok     " : "FALLITO", what); bad += !ok; }
static void idle(int n) { while (n--) game_update(&g, &(Input){ 0 }); }
static void pen(int x, int y) { game_update(&g, &(Input){ .touch = true, .tx = x - g.cam_x, .ty = y }); }
static void square(int cx, int cy, int s)
{
    int p[5][2] = { { -1, -1 }, { 1, -1 }, { 1, 1 }, { -1, 1 }, { -1, -1 } };
    for (int k = 0; k < 4; k++) for (int i = 0; i < 4; i++) pen(cx + (p[k][0] * (4 - i) + p[k + 1][0] * i) * s / 8, cy + (p[k][1] * (4 - i) + p[k + 1][1] * i) * s / 8);
    idle(1);
}
static void start(int sector) { game_init(&g, (Progress){ .sector = sector, .materials = 31, .pin = true }); idle(20); }
static bool hold_pen;
static void kill(void) { int d = g.deaths; for (int y = 0; y < MAP_H; y++) for (int x = 0; x < g.map_w; x++) if (g.map[y][x] == T_HAZARD) { g.pos = (Vec){ FX(x * 8 + 4), FX(y * 8) }; g.vel.y = FX(2); for (int i = 0; i < 60 && g.deaths == d; i++) { if (hold_pen) pen(g.cam_x + 140, 60); else idle(1); } return; } }
static int px(void) { return FX_INT(g.pos.x); }

int main(void)
{
    int stuck = 0, tries = 0; // rinascita con una forma sul checkpoint
    for (int dx = -24; dx <= 24; dx += 4) for (int dy = -20; dy <= 8; dy += 4) for (int m = 0; m < M_COUNT; m++) {
        start(0); g.material = m;
        int cx = px() + dx, cy = FX_INT(g.pos.y) + dy;
        g.checkpoint = g.pos; g.pos.x += FX(80); idle(20);
        square(cx, cy, 24); idle(20); kill();
        if (!g.deaths) { check(false, "morte non avvenuta"); return 1; }
        idle(30); game_update(&g, &(Input){ .clear = true }); idle(5);
        int x0 = px(); for (int i = 0; i < 40; i++) game_update(&g, &(Input){ .right = true });
        tries++; stuck += px() < x0 + 20;
    }
    printf("  rinascite provate %d, bloccate %d\n", tries, stuck); check(!stuck, "rinascita mai incastrata");

    start(0); int owned = g.owned; pen(100, 60); pen(140, 60); hold_pen = true; kill(); hold_pen = false; check(g.deaths == 1, "morto durante il tratto"); pen(60, 60); idle(2);
    check(g.owned == owned, "il tratto non sopravvive alla morte");

    start(0); pen(100, 60); pen(110, 60); idle(1); check(g.error == ERR_SHORT, "tratto corto: messaggio giusto");
    start(0); g.pin_tool = true; square(150, 60, 24); check(g.error == ERR_PIN_BAR, "forma chiusa col perno: messaggio giusto");

    start(0); g.hitstop = 5; int m0 = g.material; game_update(&g, &(Input){ .cycle = 1 }); check((int)g.material != m0, "L/R validi durante la pausa del colpo");

    start(8); g.material = M_POLYMER; int py = 150; square(164, py, 24); idle(60); bool one = g.group_on[0]; square(164, py - 26, 24); idle(90);
    check(!one && g.group_on[0], "due cubi impilati pesano come affiancati");

    start(2); g.material = M_RUBBER; square(192, 130, 40); idle(80); check(!g.group_on[0], "pulsante rosso: la gomma non basta");
    start(2); g.material = M_METAL; square(192, 130, 24); idle(80); check(g.group_on[0], "pulsante rosso: il metallo basta");
    return bad != 0;
}
