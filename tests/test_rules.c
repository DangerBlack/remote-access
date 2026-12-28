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
static void start(int sector) { game_init(&g, (Progress){ .sector = sector, .materials = 31 }); idle(20); }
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

    start(0); g.hitstop = 5; int m0 = g.material; game_update(&g, &(Input){ .cycle = 1 }); check((int)g.material != m0, "L/R validi durante la pausa del colpo");

    start(8); g.material = M_POLYMER; int py = 150; square(164, py, 24); idle(60); bool one = g.group_on[0]; square(164, py - 26, 24); idle(90);
    check(!one && g.group_on[0], "due cubi impilati pesano come affiancati");

    start(2); g.material = M_RUBBER; square(192, 130, 40); idle(80); check(!g.group_on[0], "pulsante rosso: la gomma non basta");
    start(2); g.material = M_METAL; square(192, 130, 24); idle(80); check(g.group_on[0], "pulsante rosso: il metallo basta");

    // Aerogel: solleva in proporzione alla grandezza, e non perde il carico per strada.
    for (int big = 0; big < 2; big++) {
        start(5); for (int y = 2; y < 21; y++) for (int x = 1; x < 40; x++) g.map[y][x] = T_EMPTY;
        g.pos.x = FX(40); idle(30); g.material = M_AEROGEL; square(140, 150, big ? 34 : 14); g.material = M_METAL; pen(114, 120); pen(114, 120); pen(166, 120); pen(166, 120); idle(400);
        int y = 0; for (int i = 0; i < MAX_BODIES; i++) if (g.world.body[i].active && g.world.body[i].owned && g.world.body[i].material == M_METAL) y = FX_INT(g.world.body[i].pos.y);
        if (big) check(y > 0 && y < 24, "l'aerogel grande porta la barra di metallo al soffitto"); else check(y > 130, "quello piccolo non ce la fa");
    }

    // Impianti
    #define AT(e, dx) (g.pos = (Vec){ g.ent[e].pos.x + FX(dx), g.ent[e].pos.y - FX(4) - FX(8) }, g.vel = (Vec){ 0, 0 })
    start(14); int free0 = 0; for (int i = 0; i < MAX_BODIES; i++) free0 += g.world.body[i].active;
    for (int k = 0; k < 6; k++) { AT(0, 8); idle(70); AT(0, -40); idle(20); }
    int now = 0; for (int i = 0; i < MAX_BODIES; i++) now += g.world.body[i].active;
    check(now == free0 + 1 && g.memory == g.memory_max, "sei pressioni: una sola palla, memoria intatta");
    check(g.group_on[1], "la palla caduta tiene il pulsante rosso");
    int ball = g.ent[1].body - 1; game_update(&g, &(Input){ .clear = true }); check(g.world.body[ball].active, "SELECT non cancella la palla dell'impianto");
    g.pos.x = g.world.body[ball].pos.x; g.pos.y = FX(100); pen(FX_INT(g.world.body[ball].pos.x), FX_INT(g.world.body[ball].pos.y)); idle(2); check(g.world.body[ball].active, "nemmeno il pennino la cancella");
    start(17); AT(0, 8); idle(3); g.pos.x = FX(120); idle(1); int lit = 0; while (g.group_on[0] && lit < 1000) { idle(1); lit++; }
    printf("  pulsante a tempo: acceso %d frame dopo il rilascio\n", lit); check(lit > 200 && lit < 215, "durata del pulsante a tempo");
    start(17); g.material = M_METAL; square(80, 150, 24); idle(60); check(!g.group_on[0], "il pulsante bianco ignora i pesi");
    int top[2]; for (int m = 0; m < 2; m++) { start(18); memset(g.jams, 0, sizeof g.jams); g.material = m ? M_METAL : M_POLYMER; square(132, 120, 20); idle(120); top[m] = FX_INT(g.world.body[0].pos.y); }
    printf("  nel vento: polimero a y=%d, metallo a y=%d\n", top[0], top[1]); check(top[0] < 80 && top[1] > 150, "l'aria solleva il polimero, non il metallo");
    start(16); int crate = -1; for (int i = 0; i < MAX_BODIES && crate < 0; i++) if (game_loose_body(&g, i)) crate = i;
    int32_t home = g.world.body[crate].pos.x; g.world.body[crate].pos.x = FX(276); idle(5); game_update(&g, &(Input){ .clear = true }); check(g.world.body[crate].pos.x == home, "SELECT rimette a posto le casse");

    // L'icona barrata non deve mentire: se è libera, da qualche parte nell'inquadratura si può disegnare
    start(7); bool all = true; for (int c = 0; c <= g.map_w * TILE - SCREEN_W; c += 8) { g.cam_x = c; all &= !game_usable(&g, M_RUBBER) && game_usable(&g, M_METAL); } check(all, "settore 8: gomma disturbata in tutte le stanze");
    start(29); g.cam_x = 41 * TILE - 128; check(game_usable(&g, M_RUBBER) && !game_jammed(&g, FX(41 * TILE - 20), M_RUBBER) && game_jammed(&g, FX(41 * TILE + 20), M_RUBBER), "al confine l'icona resta libera, il divieto vale solo di là");
    start(0); g.progress.materials = 31; g.material = M_AEROGEL; square(150, 60, 24); int up = -1; for (int i = 0; i < MAX_BODIES; i++) if (g.world.body[i].active && g.world.body[i].owned) up = i;
    check(up >= 0, "aerogel creato"); if (up >= 0) { int32_t y0 = g.world.body[up].pos.y; idle(50); int32_t y1 = g.world.body[up].pos.y; idle(60); check(y1 == y0 && g.world.body[up].pos.y < y0 - FX(10), "l'aerogel sta fermo un secondo, poi sale"); }
    start(5); g.cam_x = 98 * TILE - 128; g.pos.x = FX(98 * TILE + 20); check(!game_usable(&g, M_RUBBER) && game_usable(&g, M_METAL), "dentro l'area disturbata l'icona è barrata, solo per quel materiale");
    start(27); int blasts[2] = { 0 }, found = 0; // due torrette: ognuna esplode una volta sola, quando muore lei
    for (int i = 0; i < MAX_ENTITIES && found < 2; i++) {
        if (g.ent[i].type != E_TURRET) continue;
        g.bullets[0] = (Bullet){ .active = true, .reflected = true, .life = 9, .pos = g.ent[i].pos };
        for (int f = 0; f < 60; f++) { idle(1); if (g.events & EV_TURRET_DEAD) for (int k = 0; k < MAX_ENTITIES; k++) blasts[found] += g.ent[k].type == E_TURRET && g.ent[k].state == TURRET_DEAD && g.ent[k].timer; }
        found++;
    }
    check(found == 2 && blasts[0] == 1 && blasts[1] == 1, "una torretta distrutta non fa riesplodere le altre");
    start(19); g.pos = (Vec){ FX(305), FX(160) }; g.cam_x = 177; g.material = M_RUBBER; idle(20); // settore 20: varco di 40 px tra porta e viola
    { int had = g.owned, x0 = 270, x1 = 350; for (int x = x0; x <= x1; x += 8) game_update(&g, &(Input){ .touch = true, .tx = x - g.cam_x, .ty = 120 }); idle(2);
      int l = 0, r = 0; for (int k = 0; k < MAX_BODIES; k++) if (g.world.body[k].active && g.world.body[k].owned) { l = FX_INT(g.world.body[k].pos.x - g.world.body[k].hw); r = FX_INT(g.world.body[k].pos.x + g.world.body[k].hw); }
      printf("  barra tra porta e viola: da %d a %d\n", l, r); check(g.owned == had + 1 && l >= 287 && r <= 328 && r - l > 30, "la barra si accorcia al bordo del viola e delle porte");
      had = g.owned; for (int x = 340; x <= 348; x += 1) for (int k = 0; k < 2; k++) game_update(&g, &(Input){ .touch = true, .tx = 340 + (x - 340) * 3 - g.cam_x, .ty = 150 }); idle(1); check(g.owned == had && g.error == ERR_READONLY, "tutta dentro il viola resta vietata"); }
    return bad != 0;
}
