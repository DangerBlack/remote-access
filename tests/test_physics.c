#include "physics.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(c) do { if (!(c)) { printf("FALLITO riga %d: %s\n", __LINE__, #c); fails++; } } while (0)
static World w; static int fails;
static double f(int32_t v) { return v / 4096.0; }
static void reset(void) { memset(&w, 0, sizeof w); for (int x = 0; x < MAP_W; x++) w.solid[21][x] = w.solid[22][x] = w.solid[23][x] = 1; }
static Body *add(int i, bool circ, double hw, double hh, double x, double y, double dens) { body_init(&w.body[i], circ, FX(hw), FX(hh), (Vec){ FX(x), FX(y) }, FX(dens)); return &w.body[i]; }
static void run(int n) { while (n--) world_step(&w); }
int main(void)
{
    Body *b;
    reset(); b = add(0, 0, 12, 12, 100, 60, 1); CHECK(abs(b->mass - V16(2.25)) < 200); run(300);
    printf("cubo fermo y=%.2f (156) c=%.3f v=%d w=%d\n", f(b->pos.y), b->c / 1048576.0, b->vel.y, b->w);
    CHECK(f(b->pos.y) > 155 && f(b->pos.y) < 157 && abs(b->vel.x) < 700);
    reset(); for (int i = 0; i < 5; i++) add(i, 0, 10, 10, 100 + (i & 1), 150 - i * 21, i ? .4 : 3); run(900);
    printf("pila di 5: "); for (int i = 0; i < 5; i++) printf("(%.1f,%.1f) ", f(w.body[i].pos.x), f(w.body[i].pos.y)); puts("");
    CHECK(f(w.body[4].pos.y) < 84);
    reset(); b = add(0, 1, 10, 10, 100, 100, 1); b->vel.x = V16(1.5); run(200);
    printf("cerchio rotola x=%.1f y=%.2f w=%.3f\n", f(b->pos.x), f(b->pos.y), b->w / 1048576.0);
    CHECK(f(b->pos.x) > 200 && f(b->pos.y) > 156 && f(b->pos.y) < 158.5);
    // trave appoggiata su due pilastri
    reset(); for (int y = 15; y < 21; y++) { w.solid[y][10] = 1; w.solid[y][16] = 1; }
    b = add(0, 0, 32, 3, 110, 90, 3); run(300);
    printf("ponte y=%.2f (117) s=%.4f\n", f(b->pos.y), b->s / 1048576.0);
    CHECK(f(b->pos.y) > 115 && f(b->pos.y) < 118 && abs(b->s) < 40000);
    // leva: perno fisso al centro, peso a sinistra solleva la destra
    reset(); b = add(0, 0, 30, 3, 100, 140, 1); b->inv_m = 0; b->pinned = true;
    add(1, 0, 6, 6, 122, 128, .4); add(2, 0, 9, 9, 78, 90, 3);
    int32_t top = FX(999); for (int i = 0; i < 400; i++) { run(1); if (w.body[1].pos.y < top) top = w.body[1].pos.y; }
    printf("leva: perno (%.1f,%.1f) s=%.3f, carico lanciato fino a y=%.1f\n", f(b->pos.x), f(b->pos.y), b->s / 1048576.0, f(top));
    CHECK(b->pos.x == FX(100) && b->pos.y == FX(140) && f(top) < 115);
    // rimbalzo e incrocio di travi
    reset(); b = add(0, 1, 8, 8, 100, 60, 1); b->bounce = FX(.8); top = FX(999); int hit = 0;
    for (int i = 0; i < 200; i++) { run(1); if (w.contacts) hit = 1; if (hit && b->pos.y < top) top = b->pos.y; }
    printf("palla di gomma risale a y=%.1f\n", f(top)); CHECK(f(top) < 125 && f(top) > 55);
    reset(); add(0, 0, 30, 3, 100, 150, 1); b = add(1, 0, 3, 20, 100, 110, 1); run(300);
    printf("trave su trave y0=%.1f y1=%.1f\n", f(w.body[0].pos.y), f(b->pos.y)); CHECK(f(b->pos.y) < 166);
    // una barra fissa disegnata sopra un cubo non deve affondarlo nel pavimento
    reset(); b = add(0, 0, 12, 12, 100, 155, 3); run(60); b = add(1, 0, 14, 2, 104, 146, 1); b->inv_m = b->inv_i = 0; body_rotate_to(b, (Vec){ FX(.6), FX(.8) }); run(300);
    int32_t ex, ey; body_extent(&w.body[0], &ex, &ey); printf("cubo sotto una barra: base a y=%.1f (168)\n", f(w.body[0].pos.y + ey)); CHECK(f(w.body[0].pos.y + ey) < 171);
    reset(); add(0, 0, 12, 12, 100, 176, 3); run(200); printf("cubo sepolto risale a y=%.1f\n", f(w.body[0].pos.y)); CHECK(f(w.body[0].pos.y) < 158);
    // caos: nessuno deve uscire dal livello
    srand(3);
    for (int r = 0; r < 60; r++) {
        reset(); for (int x = 0; x < 30; x++) w.solid[4][x] = 1; for (int y = 0; y < 24; y++) w.solid[y][0] = w.solid[y][29] = 1;
        for (int k = 0; k < 6; k++) w.solid[12 + rand() % 8][4 + rand() % 20] = 1;
        for (int i = 0; i < 12; i++) { b = add(i, rand() % 3 == 0, 6 + rand() % 12, rand() % 2 ? 3 : 6 + rand() % 12, 30 + rand() % 170, 60 + rand() % 70, .3 + rand() % 3); b->vel.x = V16(rand() % 7 - 3); b->bounce = rand() % 3 ? 0 : FX(.8); }
        run(400);
        for (int i = 0; i < 12; i++) { double x = f(w.body[i].pos.x), y = f(w.body[i].pos.y); if (x < 8 || x > 232 || y > 170 || y < 36) { printf("fuga r%d b%d (%.0f,%.0f)\n", r, i, x, y); fails++; } }
    }
    puts(fails ? "FISICA: errori" : "fisica: tutto ok"); return fails != 0;
}
