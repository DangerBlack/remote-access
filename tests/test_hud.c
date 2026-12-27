// Input casuali per tutti i settori: memoria coerente, nessuno fuori dal livello, HUD senza errori.
#include "hud.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static Game g;
#define CHECK(c) do { if (!(c)) { printf("FALLITO settore %d riga %d: %s (pos %d,%d)\n", s + 1, __LINE__, #c, x, y); return 1; } } while (0)
int main(void)
{
    srand(5);
    for (int s = 0, x = 0, y = 0; s < level_count; s++) CHECK(strlen(levels[s].hint) <= 21 && strlen(levels[s].hint2) <= 42 && strlen(levels[s].name) <= 14); // entrano nello schermo
    for (int s = 0; s < level_count; s++) {
        game_init(&g, (Progress){ .sector = s, .materials = 31, .pin = true }); hud_init();
        Input in = { 0 };
        for (int i = 0; i < 25000; i++) {
            if (i % 6 == 0) in = (Input){ .left = rand() % 4 == 0, .right = rand() % 2, .jump_held = rand() % 2, .jump_pressed = rand() % 3 == 0, .cycle = rand() % 8 == 0,
                .pin = rand() % 60 == 0, .clear = rand() % 150 == 0, .touch = rand() % 4 != 0, .tx = rand() % 256, .ty = rand() % 192 };
            else if (in.touch) { in.tx = (in.tx + rand() % 17 - 8) & 255; in.ty = abs(in.ty + rand() % 17 - 8) % 192; }
            if (i % 3000 == 1500) { g.pos = (Vec){ FX(40 + rand() % (g.map_w * 8 - 80)), FX(30) }; }
            game_update(&g, &in);
            if (i % 40 == 0) hud_draw(&g);
            int used = 0, n = 0, x = FX_INT(g.pos.x), y = FX_INT(g.pos.y);
            for (int k = 0; k < MAX_BODIES; k++) if (g.world.body[k].active && g.world.body[k].owned) { used += g.world.body[k].cost; n++; }
            CHECK(used + g.memory == g.memory_max && g.memory >= 0 && n == g.owned && n <= MAX_OWNED);
            CHECK(x > 0 && x < g.map_w * 8 && y > 0 && y < 200);
        }
    }
    hud_screen(&(App){ .state = APP_MAP, .selected = 3 }, &g);
    FILE *f = fopen("build/menu.ppm", "wb");
    fprintf(f, "P6 256 192 255\n");
    for (int y = 0; y < 192; y++) for (int x = 0; x < 256; x++) { int c = hud_palette[hud_pixels[y][x]]; fputc((c & 31) * 8, f); fputc((c >> 5 & 31) * 8, f); fputc((c >> 10 & 31) * 8, f); }
    fclose(f);
    puts("input casuali e HUD: tutto ok");
    return 0;
}
