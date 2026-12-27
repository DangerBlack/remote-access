// Completa ogni settore usando solo input legali; con un argomento registra gli input su file.
#include "game.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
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
    if (out) fprintf(out, "%d,%d,%d,%d\n", in.left | in.right << 1 | in.jump_held << 2 | in.jump_pressed << 3 | in.touch << 4 | in.pin << 5 | in.clear << 6, in.cycle, in.tx, in.ty);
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
static void pin(bool on) { if (g.pin_tool != on) step((Input){ .pin = true }); if (g.pin_tool != on) fail("perno mancante"); }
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
    pick(M_RUBBER); pin(false);
    double cx = X + dx * 24, cy = Y + dy * 24;
    bar(cx - dy * 14, cy + dx * 14, cx + dy * 14, cy - dx * 14, at);
    while (g.ent[e].state != TURRET_DEAD) { if (n > t) fail("specchio inutile"); step(steer(at)); }
    tap(cx, cy, at);
}
static void finish(void) { int t = n + 900; while (!g.won) { if (n > t) fail("uscita irraggiungibile"); Input in = steer((g.map_w - 4) * 8); in.jump_held = (n / 30) & 1; step(in); } }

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
static void s04(void)
{
    walk(100); need(g.progress.pin, "perno"); hold(140, 40); pick(M_METAL); pin(true);
    bar(194, 108, 246, 108, 150); hold(150, 60); need(g.group_on[0], "circuito sospeso");
    walk(370); hold(370, 30); pin(false); clear(); pick(M_METAL); ball(415, 145, 13, 370); hold(370, 50);
    { int t = n + 500; while (!g.group_on[1]) { if (n > t) fail("la palla non arriva"); step(steer(470)); } }
    pick(M_RUBBER); bar(395, 155, 435, 155, 360); hop(410); bounce(415, 5); land(470); need(Y < 100, "sul tunnel");
    walk(660); hold(660, 20); pick(M_RUBBER); clear(); bar(720, 155, 762, 155, 690); walk(706); hop(740); bounce(742, 5); land(790); need(Y < 90, "muro");
    clear(); hold(790, 40); pick(M_METAL); pin(true); bar(900, 62, 900, 122, 790); hold(790, 40); need(g.group_on[2], "circuito verticale"); finish();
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
    walk(90); need(g.progress.materials & 16, "aerogel"); hold(190, 80); pick(M_AEROGEL);
    box(216, 158, 36, 12, 190); hop(214); { int t = n + 300; while (Y > 42) { if (n > t) fail("ascensore"); step(steer(222)); } }
    jump_to(262); need(Y < 50, "in cima"); clear(); walk(290); hold(290, 30);
    walk(345); hold(345, 60); box(420, 100, 20, 14, 360); hold(360, 20); box(468, 100, 20, 14, 360); hold(360, 100);
    walk(440); hold(440, 10); box(516, 100, 20, 14, 440); hold(440, 100); walk(575); clear();
    pick(M_METAL); hold(575, 20); box(676, 60, 24, 24, 575); hold(575, 60); need(g.group_on[0], "mensola");
    walk(735); { int t = n + 200; while (X < 815) { if (n > t) fail("porta"); step(steer(830)); } } hold(830, 40); clear();
    pick(M_METAL); pin(true); bar(806, 76, 806, 112, 830); pin(false); pick(M_AEROGEL); walk(860); hold(860, 20);
    box(888, 158, 36, 12, 860); hop(886); { int t = n + 300; while (Y > 56) { if (n > t) fail("secondo ascensore"); step(steer(894)); } } finish();
}
static void s07(void)
{
    pick(M_METAL); box(124, 140, 24, 24, 60); hold(60, 40); pin(true); hop(125); jump_to(165); bar(194, 100, 246, 100, 165); hold(165, 40);
    need(g.group_on[0], "tre lucchetti"); pin(false); walk(388); hold(388, 40); clear();
    pick(M_AEROGEL); box(500, 100, 20, 14, 388); hold(388, 100); pick(M_RUBBER); bar(425, 150, 465, 150, 388); hop(445); bounce(445, 3); hold(500, 14);
    bar(500, 145, 555, 145, 520); bounce(535, 1); land(625); walk(640); hold(640, 30); clear();
    pick(M_METAL); ball(675, 145, 13, 640); hold(640, 40); { int t = n + 500; while (!g.ent[3].on) { if (n > t) fail("la palla non arriva"); step(steer(720)); } }
    pick(M_RUBBER); bar(650, 155, 690, 155, 620); hop(665); bounce(670, 5); land(725); need(Y < 100, "sul tunnel"); walk(740); hold(740, 10); mirror(4, 740);
    finish();
}
static void launch(int stand, int px, int py, int size, int target) // peso sul lato opposto della leva
{
    pick(M_METAL); pin(false); walk(stand); hold(stand, 40); int before = Y;
    box(px, py, size, size, stand); { int t = n + 150; while (g.vel.y > -FX(1)) { if (n > t) fail("nessun lancio"); step(steer(stand)); } }
    hold(target, 12); land(target); need(Y < before - 25, "lancio troppo basso");
}
static void s08(void)
{
    walk(140); jump_to(216); launch(216, 172, 50, 24, 262); walk(280); clear(); walk(350); hold(350, 30);
    pick(M_METAL); pin(true); bar(388, 154, 452, 154, 350); pin(false); jump_to(440); launch(444, 396, 50, 24, 490);
    walk(515); clear(); walk(560); hold(560, 30); pick(M_METAL); box(620, 100, 24, 24, 560); hold(560, 50); jump_to(700);
    pin(true); bar(691, 100, 741, 100, 700); hold(700, 50); need(g.group_on[0], "peso e circuito"); pin(false); jump_to(798); hold(798, 30); clear();
    pick(M_METAL); pin(true); bar(836, 154, 900, 154, 798); pin(false); jump_to(888); launch(892, 844, 50, 24, 938); finish();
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
    pin(false); pick(M_RUBBER); walk(from); hold(from, 30); bar(x0, y, x1, y, from); jump_to((x0 + x1) / 2); bounce((x0 + x1) / 2, times); land(target);
}
static void clear_rubber(void) { for (int i = 0; i < MAX_BODIES; i++) { Body *b = &g.world.body[i]; int x = FX_INT(b->pos.x) - g.cam_x; if (b->active && b->owned && b->material == M_RUBBER && x > 0 && x < 256) tap(x + g.cam_x, FX_INT(b->pos.y), X); } }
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
    tap(188, 135, 272); tap(235, 135, 272); walk(304); bar(335, 155, 385, 155, 304); hop(355); bounce(360, 3); hold(400, 14);
    land(430); clear_rubber(); walk(424); hold(422, 12); bar(437, 155, 462, 155, 422); jump_to(440); bounce(443, 5); land(480); need(Y < 125, "muro");
    { int t = n + 200; while (X < 560) { if (n > t) fail("ghiaccio sciolto"); step(steer(580)); } } printf("  al ghiaccio restavano %d frame\n", g.world.body[0].timer); clear();
    pick(M_AEROGEL); walk(575); hold(575, 30); box(644, 100, 20, 14, 575); hold(575, 90); walk(656); mirror(5, 700); mirror(6, 790); clear(); finish();
}
static void s13(void)
{
    pick(M_RUBBER); double c = 0.866, s = 0.5; hold(60, 10); bar(170 - 24 * c, 140 - 24 * s, 170 + 24 * c, 140 + 24 * s, 70);
    pick(M_METAL); ball(170, 36, 11, 70); { int t = n + 500; while (!g.group_on[0]) { if (n > t) fail("la palla non arriva"); step(steer(70)); } }
    tap(170, 139, 110); over(135, 175, 155, 110, 5, 215);
    walk(355); hold(355, 30); pick(M_METAL); clear(); box(452, 60, 24, 24, 355); hold(355, 50); need(g.ent[1].state == TURRET_DEAD, "schiacciata"); clear();
    walk(580); hold(580, 40); pick(M_RUBBER); bar(682 - 24 * c, 128 - 24 * s, 682 + 24 * c, 128 + 24 * s, 590);
    pick(M_METAL); ball(682, 34, 10, 590); { int t = n + 500; while (!g.group_on[2]) { if (n > t) fail("seconda palla"); step(steer(590)); } }
    tap(682, 128, 620); over(642, 682, 155, 620, 5, 725); clear(); walk(800); finish();
}
static void s14(void)
{
    jump_to(120); land(120); pick(M_ICE); box(164, 140, 18, 18, 120); pick(M_METAL); pin(true); bar(152, 36, 200, 36, 120); hold(120, 30); need(g.group_on[0], "ghiaccio e circuito");
    pin(false); pick(M_RUBBER); bar(136, 135, 192, 135, 120); jump_to(160); bounce(165, 2); land(240); { int t = n + 300; while (X < 325) { if (n > t) fail("porta"); step(steer(345)); } }
    walk(350); hold(350, 30); clear(); pick(M_METAL); pin(true); bar(388, 154, 452, 154, 350); pin(false); jump_to(440); launch(444, 396, 50, 24, 490);
    walk(515); clear(); mirror(4, 545); walk(700); mirror(7, 778); walk(750);
    pick(M_METAL); box(780, 145, 17, 17, 750); bar(797, 160, 857, 160, 750); hold(750, 40); need(g.group_on[2], "kernel"); finish();
}
static void (*const scripts[])(void) = { s01, s02, s03, s04, s05, s06, s07, s08, s09, s10, s11, s12, s13, s14 };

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
        printf("settore %d %-9s completato in %4d frame, RAM %s\n", i + 1, levels[i].name, n, g.progress.ram ? "presa" : "-"); total += n;
    }
    return 0;
}
