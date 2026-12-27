// Riconoscimento dei tratti e fisica dei poligoni.
#include "game.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static Game g; static int bad;
static void check(bool ok, const char *what) { if (!ok) { printf("  FALLITO %s\n", what); bad++; } }
static void idle(int n) { while (n--) game_update(&g, &(Input){ 0 }); }
static double noise(double a) { return a * (rand() / (double)RAND_MAX * 2 - 1); }
// Traccia un poligono con una mano più o meno tremante, passando per punti intermedi.
static const Body *draw(const double (*p)[2], int n, double cx, double cy, double wobble)
{
    double px = 0, py = 0;
    for (int k = 0; k <= n; k++) {
        double x = p[k % n][0] + noise(wobble), y = p[k % n][1] + noise(wobble);
        int steps = k ? (int)(hypot(x - px, y - py) / 4) + 1 : 1;
        for (int i = 1; i <= steps; i++) {
            double t = k ? i / (double)steps : 1;
            game_update(&g, &(Input){ .touch = true, .tx = (int)(cx + (k ? px + (x - px) * t : x) + noise(wobble / 3)) - g.cam_x, .ty = (int)(cy + (k ? py + (y - py) * t : y) + noise(wobble / 3)) });
        }
        px = x; py = y;
    }
    idle(1);
    for (int i = 0; i < MAX_BODIES; i++) if (g.world.body[i].active && g.world.body[i].owned) return &g.world.body[i];
    return NULL;
}
static void start(int m) { game_init(&g, (Progress){ .sector = 0, .materials = 31, .pin = true }); g.pos.x = FX(40); idle(20); g.material = m; }

typedef struct { const char *name; int n; double p[16][2]; int sides, circle; } Shape;
static Shape shapes[] = { // sides 0 = rettangolo o cerchio
    { "triangolo", 3, { { 0, -15 }, { 16, 14 }, { -16, 14 } }, 3, 0 },
    { "rampa", 3, { { 18, -12 }, { 18, 12 }, { -18, 12 } }, 3, 0 },
    { "rombo", 4, { { 0, -16 }, { 16, 0 }, { 0, 16 }, { -16, 0 } }, 4, 0 },
    { "trapezio", 4, { { -8, -12 }, { 8, -12 }, { 18, 12 }, { -18, 12 } }, 4, 0 },
    { "casa", 5, { { 0, -18 }, { 14, -4 }, { 14, 14 }, { -14, 14 }, { -14, -4 } }, 5, 0 },
    { "L", 6, { { -15, -15 }, { -3, -15 }, { -3, 3 }, { 15, 3 }, { 15, 15 }, { -15, 15 } }, 5, 0 },
    { "stella", 10, { { 0, -18 }, { 4, -6 }, { 17, -6 }, { 7, 2 }, { 11, 15 }, { 0, 7 }, { -11, 15 }, { -7, 2 }, { -17, -6 }, { -4, -6 } }, 5, 0 },
    { "quadrato", 4, { { -13, -13 }, { 13, -13 }, { 13, 13 }, { -13, 13 } }, 0, 0 },
    { "rettangolo", 4, { { -18, -8 }, { 18, -8 }, { 18, 8 }, { -18, 8 } }, 0, 0 },
    { "cerchio", 16, { { 0 } }, 0, 1 },
};

int main(void)
{
    for (int i = 0; i < 16; i++) { shapes[9].p[i][0] = 14 * cos(i * M_PI / 8); shapes[9].p[i][1] = 14 * sin(i * M_PI / 8); }
    printf("riconoscimento su 200 tratti per forma, tremolio 0 / 1,5 / 3 px:\n");
    for (unsigned s = 0; s < sizeof shapes / sizeof *shapes; s++) {
        printf("  %-11s", shapes[s].name);
        for (int w = 0; w < 3; w++) {
            int ok = 0, seen[8] = { 0 };
            for (int t = 0; t < 200; t++) {
                start(M_POLYMER);
                const Body *b = draw(shapes[s].p, shapes[s].n, 150, 90, w * 1.5);
                int got = !b ? 7 : b->circle ? 1 : b->sides;
                seen[got]++;
                ok += b && b->circle == shapes[s].circle && b->sides == shapes[s].sides;
            }
            printf(" %3d%%", ok / 2);
            if (w == 2) printf("   (a 3 px: rett %d, cerchio %d, 3 lati %d, 4: %d, 5: %d, 6: %d, rifiutati %d)", seen[0], seen[1], seen[3], seen[4], seen[5], seen[6], seen[7]);
            if (w == 0) check(ok == 200, shapes[s].name);
        }
        puts("");
    }
    // Massa e baricentro del triangolo rispetto ai valori esatti.
    Body b; Vec tri[3] = { { FX(900), FX(100) }, { FX(924), FX(124) }, { FX(900), FX(124) } };
    check(body_init_poly(&b, tri, 3, FX(1)) && abs(b.pos.x - FX(908)) < 8 && abs(b.pos.y - FX(116)) < 8 && abs(b.mass - V16(288 / 256.)) < 64, "massa e baricentro");
    double inertia = 1.125 * (24 * 24 + 24 * 24) / 36 * 2 / 2; // triangolo rettangolo: m (a² + b²) / 18 per i cateti
    inertia = 1.125 * (24 * 24 + 24 * 24) / 18;
    check(fabs(16777216. / b.inv_i / inertia - 1) < .02, "inerzia");

    static World w; int fails = 0;
    #define RESET() do { memset(&w, 0, sizeof w); for (int x = 0; x < MAP_W; x++) w.solid[21][x] = w.solid[22][x] = w.solid[23][x] = 1; } while (0)
    RESET(); Vec ramp[3] = { { FX(200), FX(120) }, { FX(200), FX(150) }, { FX(150), FX(150) } };
    body_init_poly(&w.body[0], ramp, 3, FX(3)); w.body[0].friction = FX(.7); for (int i = 0; i < 300; i++) world_step(&w);
    double x0 = w.body[0].pos.x / 4096.; printf("rampa ferma: baricentro (%.1f, %.1f), rotazione %.4f\n", x0, w.body[0].pos.y / 4096., w.body[0].s / 1048576.);
    check(fabs(w.body[0].pos.y / 4096. - 158) < 1 && abs(w.body[0].s) < 20000, "rampa ferma sul pavimento");
    body_init(&w.body[1], true, FX(8), 0, (Vec){ FX(190), FX(100) }, FX(1)); for (int i = 0; i < 200; i++) world_step(&w);
    printf("palla sulla rampa: scesa a x=%.1f\n", w.body[1].pos.x / 4096.); check(w.body[1].pos.x < FX(140), "la palla rotola giù dalla rampa");
    RESET(); body_init(&w.body[0], false, FX(12), FX(12), (Vec){ FX(100), FX(155) }, FX(3));
    Vec cap[3] = { { FX(100), FX(100) }, { FX(112), FX(124) }, { FX(88), FX(124) } }; body_init_poly(&w.body[1], cap, 3, FX(1));
    for (int i = 0; i < 400; i++) world_step(&w);
    printf("triangolo su cubo: y=%.1f s=%.3f\n", w.body[1].pos.y / 4096., w.body[1].s / 1048576.); check(fabs(w.body[1].pos.y / 4096. - 136) < 1.5, "triangolo in cima a un cubo");
    srand(7); int escaped = 0; double worst = 0; // caos con forme miste
    for (int r = 0; r < 120; r++) {
        RESET(); for (int x = 0; x < 30; x++) w.solid[4][x] = 1; for (int y = 0; y < 24; y++) w.solid[y][0] = w.solid[y][29] = 1;
        for (int k = 0; k < 6; k++) w.solid[12 + rand() % 8][4 + rand() % 20] = 1;
        for (int i = 0; i < 12; i++) {
            double cx = 40 + rand() % 150, cy = 65 + rand() % 60, rad = 9 + rand() % 11, a = rand() % 628 / 100.; int n = 3 + rand() % 4; Vec p[6];
            for (int k = 0; k < n; k++) p[k] = (Vec){ FX(cx + rad * cos(a + k * 2 * M_PI / n)), FX(cy + rad * sin(a + k * 2 * M_PI / n)) };
            if (i % 3) body_init_poly(&w.body[i], p, n, FX(.3 + rand() % 3)); else body_init(&w.body[i], i % 2, FX(rad * .7), FX(rad * .5), (Vec){ FX(cx), FX(cy) }, FX(1));
            w.body[i].bounce = rand() % 3 ? 0 : FX(.8); w.body[i].vel.x = V16(rand() % 7 - 3);
        }
        for (int i = 0; i < 500; i++) world_step(&w);
        for (int i = 0; i < 12; i++) {
            double x = w.body[i].pos.x / 4096., y = w.body[i].pos.y / 4096.; Vec lo, hi; body_bounds(&w.body[i], &lo, &hi);
            escaped += x < 8 || x > 232 || y > 170 || y < 36; if (hi.y / 4096. - 168 > worst) worst = hi.y / 4096. - 168;
        }
    }
    printf("caos: %d fughe su 1440 corpi, affondamento massimo %.1f px\n", escaped, worst); check(!escaped, "nessuna fuga"); check(worst < 4, "nessun affondamento");
    // Il personaggio sale una rampa camminando.
    start(M_METAL); double rp[3][2] = { { 18, -11 }, { 18, 11 }, { -18, 11 } }; draw(rp, 3, 100, 155, 0); idle(60);
    int top = 999; for (int i = 0; i < 80; i++) { game_update(&g, &(Input){ .right = true }); if (FX_INT(g.pos.y) < top) top = FX_INT(g.pos.y); }
    printf("personaggio su rampa da 22 px: da y=160 a y=%d, x=%d\n", top, FX_INT(g.pos.x)); check(top < 146, "si sale camminando");
    (void)fails; puts(bad ? "FORME: errori" : "forme: tutto ok"); return bad != 0;
}
