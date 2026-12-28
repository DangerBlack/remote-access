// Completa ogni settore usando solo input legali; con un argomento registra gli input su file.
#include "game.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#ifndef A20
#define A20 30
#endif
static Game g; static int n, limit = 6000, trace; static FILE *out; static bool was_jump;
#define X FX_INT(g.pos.x)
#define Y FX_INT(g.pos.y)
static void fail(const char *why)
{
    printf("  FALLITO settore %d: %s (frame %d, pos %d,%d, errore %d, memoria %d)\n", g.progress.sector + 1, why, n, X, Y, g.error, g.memory);
    for (int i = 0; i < MAX_BODIES; i++) { Body *b = &g.world.body[i]; if (b->active) printf("    corpo %d mat %d (%d,%d) s=%.2f m=%.2f\n", i, b->material, FX_INT(b->pos.x), FX_INT(b->pos.y), b->s / 1048576., b->mass / 65536.); }
    for (int i = 0; i < MAX_ENTITIES; i++) if (g.ent[i].type) printf("    ent %d tipo %d on %d stato %d\n", i, g.ent[i].type, g.ent[i].on, g.ent[i].state);
    exit(1);
}
static void step(Input in)
{
    in.jump_pressed = in.jump_held && !was_jump; was_jump = in.jump_held;
    if (out) fprintf(out, "%d,%d,%d,%d\n", in.left | in.right << 1 | in.jump_held << 2 | in.jump_pressed << 3 | in.touch << 4 | in.clear << 6, in.cycle, in.tx, in.ty);
    game_update(&g, &in); n++;
    if (trace && n % trace == 0) printf("    %d: %d,%d v=%.2f,%.2f\n", n, X, Y, g.vel.x / 4096., g.vel.y / 4096.);
    if (g.deaths) fail("morto");
    if (n > limit) fail("troppo lento");
}
static Input steer(int x) { int d = x - FX_INT(g.pos.x + g.vel.x * 8); return (Input){ .left = d < -2, .right = d > 2 }; }
static void hold(int x, int frames) { while (frames--) step(steer(x)); }
static void walk(int x) { int t = n + 600; while (abs(X - x) > 4) { if (n > t) fail("bloccato"); step(steer(x)); } }
static void jump_to(int x) { int t = n + 400; while (abs(X - x) > 5) { if (n > t) fail("salto fallito"); Input in = steer(x); in.jump_held = (n / 24) & 1; step(in); } }
static void hop(int x) { for (int i = 0; i < 26; i++) { Input in = steer(x); in.jump_held = i > 0; step(in); } } // un solo salto
static void land(int x) { int t = n + 400; do { if (n > t) fail("atterraggio"); step(steer(x)); } while (!g.on_ground); }
static void bounce(int x, int times) { int t = n + 1500; while (times) { if (n > t) fail("niente rimbalzo"); step(steer(x)); if (g.events & EV_BOUNCE) times--; } }
static void touch(int x, int y, int at) { Input in = steer(at); in.touch = true; in.tx = x - g.cam_x; in.ty = y; if (in.tx < 0 || in.tx > 255) fail("tratto fuori schermo"); step(in); }
static void done(int at) { step(steer(at)); if (g.error_timer) fail("forma rifiutata"); step(steer(at)); }
static void bar(int x0, int y0, int x1, int y1, int at) { touch(x0, y0, at); touch(x0, y0, at); touch(x1, y1, at); touch(x1, y1, at); done(at); }
static void box(int cx, int cy, int w, int h, int at)
{
    int p[5][2] = { { -1, -1 }, { 1, -1 }, { 1, 1 }, { -1, 1 }, { -1, -1 } };
    for (int k = 0; k < 4; k++) for (int i = 0; i < 4; i++)
        touch(cx + (p[k][0] * (4 - i) + p[k + 1][0] * i) * w / 8, cy + (p[k][1] * (4 - i) + p[k + 1][1] * i) * h / 8, at);
    done(at);
}
static void ball(int cx, int cy, int r, int at)
{
    static const int c[16] = { 100, 92, 71, 38, 0, -38, -71, -92, -100, -92, -71, -38, 0, 38, 71, 92 };
    for (int i = 0; i < 16; i++) touch(cx + c[i] * r / 100, cy + c[(i + 12) % 16] * r / 100, at);
    done(at);
}
static void pick(Material m) { for (int i = 0; i < 6 && g.material != m; i++) { Input in = { .cycle = 1 }; step(in); } if (g.material != m) fail("materiale mancante"); }
static void clear(void) { step((Input){ .clear = true }); step((Input){ 0 }); }
static void tap(int x, int y, int at) { int m = g.memory; touch(x, y, at); touch(x, y, at); step(steer(at)); if (g.memory <= m) fail("tocco a vuoto"); }
static void need(bool ok, const char *what) { if (!ok) fail(what); }
static void mirror(int e, int at) // aspetta la mira e le mette davanti uno specchio di gomma
{
    int t = n + 900;
    while (g.ent[e].state != TURRET_AIM) { if (n > t) fail("la torretta non mira"); step(steer(at)); }
    at = X; hold(at, 10);
    double dx = (g.ent[e].pos.x - g.pos.x) / 4096., dy = (g.ent[e].pos.y - g.pos.y) / 4096., l = vlen((Vec){ dx * 4096, dy * 4096 }) / 4096.;
    dx /= l; dy /= l;
    pick(M_RUBBER);
    double cx = X + dx * 24, cy = Y + dy * 24;
    bar(cx - dy * 14, cy + dx * 14, cx + dy * 14, cy - dx * 14, at);
    while (g.ent[e].state != TURRET_DEAD) { if (n > t) fail("specchio inutile"); step(steer(at)); }
    tap(cx, cy, at);
}
static void finish(void) { int t = n + 900; while (!g.won) { if (n > t) fail("uscita irraggiungibile"); Input in = steer((g.map_w - 4) * 8); in.jump_held = (n / 30) & 1; step(in); } }

static void until(const bool *what, bool value, int at, int frames, const char *why);
static void rush(int x, int frames, const char *why);
static void leap(int from, int to);
static void s01(void)
{
    walk(100); bar(125, 155, 171, 155, 100); hop(148); bounce(150, 4); land(210); need(Y < 90, "cengia");
    walk(240); hold(240, 60); bar(280, 130, 328, 130, 240); bounce(304, 1); hold(330, 12);
    bar(368, 145, 428, 145, 400); bounce(400, 1); land(475); need(Y < 100, "oltre la fossa");
    jump_to(565); clear(); hold(565, 30); mirror(0, 565); clear(); finish();
}
static void s02(void)
{
    walk(100); need(g.progress.materials & 2, "libreria"); walk(140);
    box(188, 140, 20, 20, 140); hold(140, 60); need(g.group_on[0], "pulsante");
    hop(200); hop(230); walk(305); hold(305, 40);
    hop(328); land(328); need(Y < 140, "gradino"); box(370, 140, 20, 20, 328); hold(328, 60);
    walk(344); hold(344, 10); walk(540); int t = n + 200; while (X < 570 && n < t) step(steer(590)); hold(X, 20);
    hop(X); jump_to(640); need(Y < 125, "sopra il laser");
    walk(664); pick(M_POLYMER); hold(664, 60); box(732, 100, 20, 20, 664); hold(664, 80);
    walk(690); hold(690, 30); walk(790); mirror(5, 790); clear(); pick(M_POLYMER);
    box(732, 100, 20, 20, 790); hold(790, 30); box(844, 100, 20, 20, 800); hold(800, 80); need(g.group_on[1], "due pulsanti");
    finish();
}
static void s03(void)
{
    walk(100); walk(140); box(192, 130, 24, 24, 140); hold(140, 60); need(g.group_on[0], "pulsante pesante");
    jump_to(325); hold(325, 40); bar(367, 120, 431, 120, 325); hold(325, 80); need(g.group_on[1], "circuito");
    jump_to(525); hold(525, 30); clear();
    walk(595); hold(595, 20); box(700, 50, 28, 28, 595); hold(595, 50); need(g.ent[3].state == TURRET_DEAD, "schiacciata");
    clear(); pick(M_RUBBER); walk(610); bar(630, 155, 671, 155, 610); hop(650); bounce(652, 5); land(700); need(Y < 110, "blocco");
    jump_to(810); pick(M_METAL); box(860, 130, 24, 24, 810); hold(810, 50); bar(888, 150, 936, 150, 820); hold(820, 50);
    need(g.group_on[3], "pulsante e circuito"); finish();
}
// Mensola di gomma e sopra una barra di metallo, tra i due contatti sospesi.
static void shelf(int half, int len, int y, int at) { pick(M_RUBBER); bar(220 - half, y + 6, 220 + half, y + 6, at); pick(M_METAL); bar(220 - len / 2, y, 220 + len / 2, y, at); hold(at, 60); }
static void s04(void)
{
    walk(100); hold(140, 40); shelf(14, 52, 108, 150); need(g.group_on[0], "circuito sospeso");
    walk(370); hold(370, 30); clear(); pick(M_METAL); ball(415, 145, 13, 370); hold(370, 50);
    { int t = n + 500; while (!g.group_on[1]) { if (n > t) fail("la palla non arriva"); step(steer(470)); } }
    pick(M_RUBBER); bar(395, 155, 435, 155, 360); hop(410); bounce(415, 5); land(470);
    walk(660); hold(660, 20); clear(); pick(M_RUBBER); bar(720, 155, 762, 155, 690); walk(706); hop(740); bounce(742, 5); land(790);
    clear(); hold(790, 40); pick(M_RUBBER); bar(884, 122, 916, 122, 790); pick(M_METAL);
    box(900, 98, 24, 40, 790); hold(790, 60); need(g.group_on[2], "circuito verticale"); finish();
}
static void s05(void)
{
    walk(90); need(g.progress.materials & 8, "ghiaccio"); walk(118); jump_to(144); land(144); need(Y < 140, "blocco laser");
    pick(M_ICE); box(204, 140, 20, 20, 140); hold(140, 50); need(g.group_on[0], "raggio e pulsante");
    pick(M_RUBBER); bar(175, 138, 230, 138, 140); hop(180); bounce(202, 4); land(272); need(Y < 140, "ricevitore");
    { int t = n + 300; while (X < 375) { if (n > t) fail("porta chiusa"); step(steer(390)); } }
    walk(425); hold(425, 30); clear(); pick(M_METAL); bar(446, 158, 507, 158, 415); hold(415, 40); walk(555);
    clear(); mirror(4, 600); clear();
    walk(665); hold(665, 20); bar(676, 155, 700, 155, 655); hop(688); bounce(688, 3); land(725); clear(); mirror(5, 735); clear(); finish();
}
static void s06(void)
{
    walk(90); hold(190, 80); pick(M_AEROGEL);
    box(216, 158, 36, 12, 190); hop(214); { int t = n + 300; while (Y > 42) { if (n > t) fail("ascensore"); step(steer(222)); } }
    jump_to(262); clear(); walk(290); hold(290, 30);
    walk(345); hold(345, 60); box(420, 100, 20, 14, 360); hold(360, 20); box(468, 100, 20, 14, 360); hold(360, 100);
    walk(440); hold(440, 10); box(516, 100, 20, 14, 440); hold(440, 100); walk(575); clear();
    hold(590, 40); pick(M_METAL); bar(648, 138, 704, 138, 590); hold(590, 30); pick(M_AEROGEL); box(676, 157, 32, 18, 590); until(&g.group_on[0], true, 590, 400, "la barra non sale"); hold(590, 30);
    leap(600, 625); leap(645, 700);
    walk(735); { int t = n + 200; while (X < 815) { if (n > t) fail("porta"); step(steer(830)); } } hold(835, 40); clear();
    pick(M_POLYMER); box(804, 146, 18, 40, 835); hold(835, 30); box(804, 104, 18, 40, 835); hold(835, 40);
    pick(M_AEROGEL); walk(860); hold(860, 20); box(888, 158, 36, 12, 860); hop(886); { int t = n + 300; while (Y > 56) { if (n > t) fail("secondo ascensore"); step(steer(894)); } } finish();
}
static void s07(void)
{
    pick(M_METAL); box(124, 140, 18, 18, 60); hold(60, 40); hop(125); jump_to(165); shelf(12, 50, 100, 165); need(g.group_on[0], "due lucchetti");
    walk(388); hold(388, 40); clear();
    pick(M_AEROGEL); box(500, 100, 20, 14, 388); hold(388, 100); pick(M_RUBBER); bar(425, 150, 465, 150, 388); hop(445); bounce(445, 3); hold(500, 14);
    bar(500, 145, 555, 145, 520); bounce(535, 1); land(625); walk(640); hold(640, 30); clear();
    walk(688); hold(688, 10); pick(M_METAL); box(716, 140, 24, 24, 688); hold(688, 20); pick(M_ICE); box(660, 145, 18, 18, 688); hold(688, 20); need(g.group_on[1] && g.group_on[2], "miccia");
    jump_to(765); rush(930, 300, "porta"); until(&g.group_on[1], false, 936, 800, "ghiaccio eterno"); hold(936, 5); finish();
}
static void launch(int stand, int px, int py, int size, int target) // peso sul lato opposto della leva
{
    pick(M_METAL); walk(stand); hold(stand, 40); int before = Y;
    box(px, py, size, size, stand); { int t = n + 150; while (g.vel.y > -FX(1)) { if (n > t) fail("nessun lancio"); step(steer(stand)); } }
    hold(target, 12); land(target); need(Y < before - 25, "lancio troppo basso");
}
static int crate(int mat) { for (int i = 0; i < MAX_BODIES; i++) if (g.world.body[i].active && !g.world.body[i].owned && !g.world.body[i].pinned && g.world.body[i].material == mat) return i; fail("cassa assente"); return 0; }
static void s08(void)
{
    walk(140); jump_to(216); launch(216, 172, 50, 24, 262); walk(280); clear(); walk(350); hold(350, 30);
    jump_to(440); launch(448, 402, 50, 32, 490);
    walk(515); clear(); walk(560); hold(560, 30); pick(M_METAL); box(620, 100, 18, 18, 560); hold(560, 50); jump_to(628);
    int c = crate(M_POLYMER); { int t = n + 400; while (FX_INT(g.world.body[c].pos.x) < 708) { if (n > t) fail("spinta"); step((Input){ .right = true }); } }
    hold(X - 8, 20); jump_to(FX_INT(g.world.body[c].pos.x)); jump_to(757); hold(757, 30);
    int cx = FX_INT(g.world.body[c].pos.x);
    pick(M_POLYMER); box(cx, 134, 24, 17, 757); hold(757, 40); pick(M_METAL); bar(690, 120, 742, 120, 757); hold(757, 60); need(g.group_on[0], "peso e circuito"); finish();
}
static void s09(void)
{
    walk(110); pick(M_POLYMER); box(155, 140, 24, 24, 110); hold(110, 40); need(!g.group_on[0], "uno non deve bastare"); box(180, 140, 24, 24, 110); hold(110, 50); need(g.group_on[0], "somma dei pesi");
    jump_to(290); hold(290, 30); clear(); pick(M_METAL); bar(338, 160, 388, 160, 290); hold(290, 30); walk(310); hold(310, 30); bar(382, 150, 436, 150, 310); hold(310, 40);
    need(g.group_on[1], "catena"); walk(530); hold(530, 30); clear();
    box(604, 150, 26, 28, 540); hold(540, 40); box(604, 121, 20, 32, 540); hold(540, 60); need(g.group_on[2], "pila");
    pick(M_RUBBER); bar(550, 155, 584, 155, 535); hop(566); bounce(566, 4); land(660); jump_to(735); clear();
    walk(765); hold(765, 20); pick(M_METAL); bar(786, 160, 838, 160, 765); hold(765, 20); walk(800); hold(800, 40); box(876, 120, 22, 22, 800); hold(800, 50); need(g.group_on[3], "tutto insieme"); finish();
}
static void s10(void)
{
    pick(M_METAL); walk(110); box(196, 80, 24, 24, 110); hold(110, 60); need(g.group_on[0], "peso sulla griglia"); walk(330); hold(330, 30); clear();
    pick(M_METAL); bar(396, 100, 440, 100, 350); hold(350, 20); bar(444, 100, 480, 100, 350); hold(350, 40); jump_to(505); hold(505, 40); clear();
    walk(566); hold(566, 40); box(672, 110, 24, 24, 566); hold(566, 50); need(g.group_on[1], "oltre lo scanner");
    mirror(5, 634); jump_to(690); { int t = n + 200; while (X < 800) { if (n > t) fail("porta"); step(steer(820)); } } clear();
    walk(890); hold(890, 30); pick(M_AEROGEL); box(932, 80, 20, 14, 890); hold(890, 80); finish();
}
static void over(int x0, int x1, int y, int from, int times, int target) // supera un ostacolo con una barra di gomma
{
    pick(M_RUBBER); walk(from); hold(from, 30); bar(x0, y, x1, y, from); jump_to((x0 + x1) / 2); bounce((x0 + x1) / 2, times); land(target);
}

static void s11(void)
{
    pick(M_METAL); hold(40, 5); for (int i = 0; i < 2; i++) box(124 + i * 48, 145, 17, 17, 60);
    hold(60, 40); jump_to(200); hold(200, 30); for (int i = 2; i < 4; i++) box(124 + i * 48, 145, 17, 17, 190);
    hold(190, 50); need(g.group_on[0], "quattro pesi"); jump_to(378); hold(378, 40); clear();
    pick(M_METAL); bar(446, 160, 504, 160, 390); hold(390, 40); walk(400); hold(400, 20); box(540, 140, 17, 17, 400); hold(400, 50); need(g.group_on[1], "circuito e pesi");
    { int t = n + 300; while (X < 560) { if (n > t) fail("porta"); Input in = steer(575); in.jump_held = X > 505 && (n / 24) & 1; step(in); } }
    mirror(7, X); jump_to(645); clear(); hold(645, 30);
    pick(M_METAL); box(684, 145, 17, 17, 645); hold(645, 40); need(g.group_on[2], "peso"); jump_to(705); hold(705, 30);
    pick(M_RUBBER); bar(735, 150, 775, 150, 705); jump_to(752); bounce(755, 2); hold(790, 14); bar(800, 150, 848, 150, 810); bounce(824, 1); land(865); finish();
}
static void s12(void)
{
    jump_to(120); land(120); pick(M_ICE); box(164, 140, 18, 18, 120); box(220, 140, 18, 18, 120); hold(120, 40); need(g.group_on[0], "ghiaccio");
    pick(M_RUBBER); bar(140, 135, 196, 135, 120); jump_to(168); bounce(170, 2); hold(215, 10); bar(200, 135, 250, 135, 225); bounce(226, 2); land(272);
    { int t = n + 200; while (X < 385) { if (n > t) fail("ghiaccio sciolto"); step(steer(405)); } } printf("  al ghiaccio restavano %d frame\n", g.world.body[0].timer); clear();
    pick(M_RUBBER); bar(439, 155, 489, 155, 408); hop(459); bounce(464, 3); hold(504, 14); land(534); clear();
    pick(M_AEROGEL); walk(575); hold(575, 30); box(644, 100, 20, 14, 575); hold(575, 90); walk(656); mirror(5, 700); mirror(6, 790); clear(); finish();
}
static void s13(void)
{
    pick(M_RUBBER); double c = 0.866, s = 0.5; hold(60, 10); bar(170 - 24 * c, 140 - 24 * s, 170 + 24 * c, 140 + 24 * s, 70);
    pick(M_METAL); ball(170, 36, 11, 70); { int t = n + 500; while (!g.group_on[0]) { if (n > t) fail("la palla non arriva"); step(steer(70)); } }
    tap(170, 139, 110); over(135, 175, 155, 110, 5, 215);
    walk(355); hold(355, 30); pick(M_METAL); clear(); box(452, 60, 24, 24, 355); hold(355, 50); need(g.ent[1].state == TURRET_DEAD, "schiacciata"); clear();
    finish();
}
static void s14(void)
{
    walk(240); walk(190); pick(M_METAL); box(164, 140, 18, 18, 184); shelf(11, 50, 100, 184); pick(M_ICE); box(108, 145, 18, 18, 184); hold(184, 20); need(g.group_on[0] && g.group_on[1], "miccia e circuito");
    leap(320, 362); rush(404, 300, "porta"); until(&g.group_on[0], false, 412, 800, "ghiaccio eterno"); hold(412, 5); walk(508); rush(665, 180, "corsa"); walk(700); mirror(8, 778); clear(); walk(750);
    pick(M_METAL); box(780, 145, 17, 17, 750); bar(797, 160, 857, 160, 750); hold(750, 40); need(g.group_on[2], "kernel"); finish();
}
static void poly(int cx, int cy, int k, const int (*p)[2], int at) // tratto chiuso con k vertici
{
    for (int i = 0; i < k; i++) for (int j = 0; j < 4; j++) { const int *a = p[i], *b = p[(i + 1) % k]; touch(cx + a[0] + (b[0] - a[0]) * j / 4, cy + a[1] + (b[1] - a[1]) * j / 4, at); }
    touch(cx + p[0][0], cy + p[0][1], at); done(at);
}
static void ramp(int cx, int cy, int w, int h, int side, int at) { int p[3][2] = { { -side * w / 2, -h / 2 }, { w / 2, h / 2 }, { -w / 2, h / 2 } }; poly(cx, cy, 3, p, at); } // side: verso cui scende
static void until(const bool *what, bool value, int at, int frames, const char *why) { int t = n + frames; while (*what != value) { if (n > t) fail(why); step(steer(at)); } }
static void rush(int x, int frames, const char *why) { int t = n + frames; while (X < x) { if (n > t) fail(why); Input in = steer(x + 20); in.jump_held = g.vel.x < FX(0.5) && (n / 14) & 1; step(in); } } // corre, saltando se si ferma
static void leap(int from, int to) // corre a destra e salta a from
{
    int t = n + 500;
    while (X < from) { if (n > t) fail("rincorsa"); step((Input){ .right = true }); }
    for (int i = 0; i < 26; i++) step((Input){ .right = true, .jump_held = true });
    while (!g.on_ground) { if (n > t) fail("volo"); step((Input){ .right = true }); }
    need(X >= to, "salto corto");
}
static void s15(void)
{
    walk(92); until(&g.group_on[1], true, 92, 200, "la palla non preme"); jump_to(230); walk(335);
    hold(400, 60); pick(M_POLYMER); bar(441, 165, 487, 165, 425); hold(425, 40); walk(366); hold(366, 60);
    { int t = n + 700; while (!g.group_on[3]) { if (n > t) fail("palla non a posto"); step(steer(500)); } }
    jump_to(560); walk(590); clear(); walk(652); until(&g.group_on[6], true, 652, 250, "torretta viva"); finish();
}
static void s16(void)
{
    walk(50); hold(50, 10); pick(M_METAL); ramp(176, 150, 38, 34, 1, 50); hold(50, 40); walk(76); until(&g.group_on[1], true, 76, 400, "la palla non passa");
    jump_to(215); jump_to(262); clear(); { int t = n + 300; while (X < 405) { if (n > t) fail("uscita conca"); Input in = steer(420); in.jump_held = n / 20 & 1; step(in); } } clear();
    walk(440); hold(440, 30); pick(M_POLYMER); box(506, 152, 36, 28, 440); hold(440, 30); jump_to(506); jump_to(545); need(Y < 115, "sul muro"); clear();
    jump_to(610); hold(610, 20); pick(M_METAL); ramp(728, 153, 40, 28, 1, 620); hold(620, 30); walk(652); until(&g.group_on[3], true, 652, 500, "palla di gomma"); jump_to(790); clear(); finish();
}
static void s17(void)
{
    until(&g.group_on[0], true, 250, 400, "cassa sul pulsante"); jump_to(262); walk(330); hold(350, 20);
    { int t = n + 500; while (X < 449) { if (n > t) fail("cassa"); step(steer(490)); } } hold(X, 20); jump_to(518); need(X > 500 && Y < 115, "sul muro"); hold(518, 5); rush(700, 200, "porta a tempo");
    { int t = n + 400; while (!g.group_on[3]) { if (n > t) fail("scudo"); step(steer(860)); } } jump_to(860); finish();
}
static void s18(void)
{
    pick(M_POLYMER); hold(130, 20); box(160, 148, 24, 30, 130); hold(120, 40); walk(84); hold(84, 5); rush(335, 260, "porta a tempo"); clear(); hold(345, 20);
    pick(M_RUBBER); bar(426, 155, 458, 155, 370); walk(376); hold(376, 5); jump_to(430); bounce(442, 3); land(490); until(&g.group_on[1], true, 495, 60, "due pulsanti"); rush(640, 150, "porta doppia"); clear();
    walk(684); hold(684, 5); rush(815, 200, "laser"); mirror(7, 822); clear(); finish();
}
static void s19(void)
{
    walk(130); { int t = n + 200; while (Y > 50) { if (n > t) fail("aria"); step(steer(132)); } } land(190);
    walk(240); hold(240, 40); pick(M_METAL); box(284, 60, 24, 24, 240); hold(240, 60); jump_to(320); walk(372);
    { int t = n + 200; while (Y > 45) { if (n > t) fail("aria 2"); step(steer(372)); } } land(430); clear(); walk(500); hold(560, 30);
    pick(M_POLYMER); box(603, 100, 14, 40, 560); hold(560, 50); box(603, 130, 14, 40, 560); hold(560, 100);
    { int t = n + 200; while (Y > 38) { if (n > t) fail("aria 3"); step(steer(624)); } } land(670); need(Y < 60, "terzo gradone"); clear(); hold(700, 40); hold(724, 90);
    leap(764, 880); finish();
}
static void s20(void)
{
    walk(120); hold(120, 40); pick(M_METAL); box(178, 46, 24, 24, 120); hold(120, 60); need(g.group_on[0], "finestra"); jump_to(230); walk(320); hold(320, 40); clear();
    { double c = cos(A20 * M_PI / 180), s = sin(A20 * M_PI / 180); walk(330); pick(M_RUBBER); bar(388 - 24 * c, 104 - 24 * s, 388 + 24 * c, 104 + 24 * s, 335); pick(M_METAL); ball(388, 40, 10, 335); }
    { int t = n + 200; while (!g.group_on[1]) { if (n > t) fail("sponda finestra"); step(steer(335)); } }
    tap(388, 104, 335); walk(400); leap(417, 460); jump_to(545); walk(640); walk(712); mirror(2, 712); finish();
}
static void s21(void)
{
    pick(M_RUBBER); double c = 0.866, s = 0.5; walk(60); hold(60, 10); bar(172 - 24 * c, 140 - 24 * s, 172 + 24 * c, 140 + 24 * s, 60);
    walk(84); until(&g.group_on[1], true, 84, 500, "la palla non arriva"); tap(172, 140, 110);
    over(135, 175, 155, 110, 5, 215); walk(375); clear(); walk(412); until(&g.group_on[3], true, 412, 400, "la palla nel vento"); leap(474, 520); rush(720, 300, "griglia"); mirror(7, 722); finish();
}
static void s22(void)
{
    walk(60); hold(60, 10); pick(M_METAL); box(92, 140, 24, 24, 60); hold(60, 40); jump_to(120); walk(200); walk(345); clear(); walk(395); { int t = n + 200; while (Y > 60) { if (n > t) fail("su"); step(steer(400)); } }
    { int t = n + 300; while (X < 610) { if (n > t) fail("corrente"); step((Input){ .right = true }); } } land(615); walk(660); hold(690, 30); walk(696); { int t = n + 170; while (Y > 60) { if (n > t) fail("corrente a tempo"); step(steer(772)); } } land(820); finish();
}
static void shove(const bool *what, int at, int frames, const char *why) { int t = n + frames; while (!*what) { if (n > t) fail(why); step(steer(at)); } } // spinge verso at finché scatta
static void ride(int x, int y, int frames) { int t = n + frames; while (Y > y) { if (n > t) fail("aria"); step(steer(x)); } }
static void s23(void)
{
    walk(84); hold(84, 50); shove(&g.group_on[1], 290, 400, "palla oltre lo scanner"); jump_to(300); walk(372); hold(372, 50);
    { int t = n + 400; Entity *e = &g.ent[5]; while (FX_INT(e->pos2.y) < 150) { if (n > t) fail("buca"); step(steer(478)); } } hold(X, 10); jump_to(540); walk(570); clear();
    pick(M_RUBBER); bar(585, 155, 614, 155, 565); hop(590); bounce(598, 4); land(632); need(Y < 100, "gradone"); hold(632, 50); shove(&g.group_on[4], 690, 400, "torretta sotto"); finish();
}
static void s24(void)
{
    walk(76); rush(150, 90, "gradino"); leap(168, 216); rush(270, 60, "corsa"); until(&g.group_on[0], true, 276, 30, "doppio"); rush(365, 130, "porta"); hold(375, 20);
    walk(404); ride(484, 62, 200); land(538); until(&g.group_on[2], true, 538, 30, "secondo"); rush(665, 150, "porta 2"); hold(676, 20);
    mirror(6, 716); walk(700); hold(700, 5); rush(870, 200, "raggio"); finish();
}
static void s25(void)
{
    walk(90); ride(126, 66, 200); land(170); walk(215); pick(M_RUBBER); bar(262, 110, 318, 110, 215); hold(215, 10); leap(222, 200); clear(); leap(428, 552); need(Y < 125, "piattaforma"); walk(630); hold(630, 20);
    pick(M_AEROGEL); box(682, 118, 38, 18, 645); pick(M_METAL); box(694, 97, 17, 17, 645); hop(672);
    { int t = n + 500; while (!g.group_on[1]) { if (n > t) fail("montacarichi"); step((Input){ .right = Y < 60 || X < 670 }); } } jump_to(735); { int t = n + 200; while (X < 765) { if (n > t) fail("in cima"); Input in = { .right = true, .jump_held = (n / 20) & 1 }; step(in); } } clear(); land(780); mirror(3, 790); finish();
}
static void s26(void)
{
    walk(84); hold(84, 50); shove(&g.group_on[1], 200, 400, "buca"); jump_to(245); jump_to(330); clear();
    { double c = 0.866, s = 0.5; walk(350); pick(M_RUBBER); bar(436 - 24 * c, 135 - 24 * s, 436 + 24 * c, 135 + 24 * s, 350); walk(372); until(&g.group_on[3], true, 372, 300, "sponda"); } clear();
    rush(640, 300, "porta"); walk(676); hold(676, 50); shove(&g.ent[8].on, 752, 400, "buca 2"); jump_to(785); hold(780, 20);
    pick(M_METAL); box(816, 140, 20, 24, 780); hold(780, 40); need(g.group_on[6], "circuito e peso"); finish();
}
static void climb(int button, int tower, int step_x, int top) // gradino, colonna sotto l'erogatore, muro
{
    pick(M_POLYMER); int wait = button - 26; hold(wait, 20);
    pick(M_METAL); box(tower, 156, 32, 23, wait); hold(wait, 30); pick(M_POLYMER); box(step_x, 156, 20, 22, wait); hold(wait, 30);
    hold(button, 30); hold(button, 170); jump_to(step_x); hold(step_x, 20); jump_to(tower); hold(tower, 20); need(Y < 118, "colonna");
    int c = -1; for (int i = 0; i < MAX_BODIES; i++) { Body *b = &g.world.body[i]; if (b->active && b->material == M_METAL && !b->owned && abs(FX_INT(b->pos.x) - tower) < 24 && FX_INT(b->pos.y) < 145) c = i; }
    need(c >= 0, "cassa sulla colonna"); int cx = FX_INT(g.world.body[c].pos.x);
    hold(cx - 11, 30); need(Y < 118, "sul bordo"); int t = n + 60; while (X < cx + 12) { if (n > t) fail("rincorsa"); step((Input){ .right = true }); }
    for (int i = 0; i < 26; i++) step((Input){ .right = true, .jump_held = true });
    hold(top, 60); need(Y < 108, "muro");
}
static void s27(void)
{
    walk(92); jump_to(216); hold(216, 25); { int t = n + 150; while (g.vel.y > -FX(1)) { if (n > t) fail("nessun lancio"); step(steer(216)); } } hold(262, 12); land(262);
    walk(348); climb(348, 404, 376, 490); clear();
leap(520, 580); need(!g.group_on[3], "pulsante calpestato"); rush(700, 300, "pozzo"); hold(702, 40);
    pick(M_POLYMER); box(656, 146, 18, 40, 702); hold(702, 30); box(656, 104, 18, 40, 702); hold(702, 40);
    hold(680, 30); pick(M_METAL); box(614, 130, 18, 18, 680); ride(704, 52, 300); land(740); finish();
}
static void s28(void)
{
    walk(130); mirror(0, 130); mirror(1, 130); walk(350); mirror(5, 366); walk(372); until(&g.group_on[2], true, 372, 200, "schiacciata"); rush(600, 200, "porta"); walk(620); rush(755, 200, "laser"); mirror(10, 760); finish();
}
static void s29(void)
{
    jump_to(120); land(120); pick(M_ICE); box(160, 140, 26, 26, 120); box(204, 140, 26, 26, 120); hold(120, 40); need(g.group_on[0], "ghiaccio"); hop(160); land(160); hop(204); land(204); hop(238); land(240); rush(330, 200, "porta"); hold(345, 20); clear();
    pick(M_POLYMER); box(382, 152, 32, 28, 345); hold(345, 30); jump_to(378); jump_to(415); need(Y < 115, "gradino"); clear(); walk(465); hold(465, 20); box(490, 140, 18, 18, 465); box(556, 140, 18, 18, 465); hold(465, 50); need(g.group_on[1], "pesi"); leap(466, 500); leap(532, 560); rush(612, 100, "porta 2"); clear();
    pick(M_AEROGEL); walk(620); hold(620, 30); box(676, 156, 32, 20, 620); box(716, 156, 32, 20, 620); until(&g.group_on[2], true, 620, 500, "la lastra non sale"); hold(620, 20);
    rush(790, 500, "porta 3"); hold(795, 40); clear(); box(828, 100, 20, 14, 795); box(868, 100, 20, 14, 795); hold(795, 90); finish();
}
static void s30(void)
{
    walk(40); hold(40, 10); pick(M_METAL); ramp(156, 152, 40, 30, 1, 40); walk(76); until(&g.group_on[1], true, 76, 400, "rampa e buca"); jump_to(245); jump_to(285); clear(); rush(355, 150, "porta");
    climb(372, 428, 400, 514);
    walk(520); clear(); mirror(6, 560); walk(715); walk(732); hold(732, 4); ride(796, 66, 160); { int t = n + 200; while (X < 915) { if (n > t) fail("vento"); step((Input){ .right = true }); } } finish();
}
static void (*const scripts[])(void) = { s01, s02, s03, s04, s05, s06, s07, s08, s09, s10, s11, s12, s13, s14, s15, s16, s17, s18, s19, s20, s21, s22, s23, s24, s25, s26, s27, s28, s29, s30 };

int main(int argc, char **argv)
{
    int only = argc > 1 ? atoi(argv[1]) : 0;
    if (argc > 2) trace = atoi(argv[2]);
    int total = 0;
    for (int i = 0; i < level_count && i < (int)(sizeof scripts / sizeof *scripts); i++) {
        if (only && only != i + 1) continue;
        Progress p = { .sector = i };
        char name[64]; snprintf(name, sizeof name, "build/run%02d.txt", i + 1); out = fopen(name, "w");
        game_init(&g, p); n = 0; was_jump = false;
        for (int k = 0; k < 20; k++) step((Input){ 0 });
        scripts[i](); fclose(out); out = NULL;
        printf("settore %d %-13s completato in %4d frame, RAM %s\n", i + 1, levels[i].name, n, g.progress.ram ? "presa" : "-"); total += n;
    }
    return 0;
}
