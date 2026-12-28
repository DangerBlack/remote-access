// Difetti di progetto dei settori: rinascite sotto tiro, stanze da cui non si torna, scorciatoie note.
#include "game.h"
#include <stdio.h>
static Game g; static int bad;
static void check(bool ok, const char *what) { printf("  %s %s\n", ok ? "ok     " : "FALLITO", what); bad += !ok; }
static void start(int sector) { game_init(&g, (Progress){ .sector = sector - 1, .materials = 31 }); }
static void idle(int n) { while (n--) game_update(&g, &(Input){ 0 }); }
static Body *put_bar(int slot, int m, int x0, int y0, int x1, int y1, bool pinned)
{
    Body *b = &g.world.body[slot];
    Vec d = { FX(x1 - x0), FX(y1 - y0) };
    body_init(b, false, vlen(d) / 2, FX(3), (Vec){ FX(x0 + x1) / 2, FX(y0 + y1) / 2 }, materials[m].density);
    body_rotate_to(b, normalize(d));
    b->material = m; b->hp = materials[m].hp; b->friction = materials[m].friction; b->owned = true; b->pinned = pinned;
    if (pinned) b->inv_m = 0;
    return b;
}
int main(void)
{
    int points = 0, deadly = 0;
    for (int s = 1; s <= level_count; s++) {
        start(s);
        for (int x = 1; x < g.map_w; x++) {
            int y = 0;
            while (y < MAP_H && g.map[y][x] != T_CHECKPOINT) y++;
            if (y == MAP_H) continue;
            while (y < MAP_H && !game_tile_solid(&g, x, y)) y++;
            for (int look = -40; look <= 40; look += 80) {
                start(s); g.pos = g.checkpoint = (Vec){ FX(x * TILE + 4), FX(y * TILE) - FX(8) }; g.look = look; idle(400);
                points++;
                if (g.deaths) { deadly++; printf("  settore %d, checkpoint alla colonna %d: si muore stando fermi\n", s, x); }
            }
        }
    }
    printf("  checkpoint provati %d, sotto tiro %d\n", points, deadly); check(!deadly, "nessun checkpoint sotto tiro");

    start(11); g.pos = g.checkpoint = (Vec){ FX(644), FX(160) }; idle(300); check(!g.deaths, "fermi dopo la rinascita: la torretta non spara");
    game_update(&g, &(Input){ .right = true }); idle(300); check(g.deaths > 0, "dopo il primo passo la torretta torna a sparare");
    int back = 0; // settore 17: mancato il tempo, si deve poter tornare al pulsante
    for (int k = 0; k < 40; k++) {
        start(17); g.pos = g.checkpoint = (Vec){ FX(580), FX(160) }; idle(10 + k);
        bool was = false;
        for (int i = 0; i < 900 && !g.group_on[1]; i++) { Input in = { .left = FX_INT(g.pos.x) > 522, .right = FX_INT(g.pos.x) < 514, .jump_held = ((i + k) / 24) & 1 }; in.jump_pressed = in.jump_held && !was; was = in.jump_held; game_update(&g, &in); }
        back += g.group_on[1];
    }
    printf("  settore 17: ritorno al pulsante %d su 40\n", back); check(back == 40, "la stanza bianca non intrappola");
    static const struct { int sector, x, y; } rooms[] = { { 8, 0, 0 }, { 27, 0, 0 }, { 24, 540, 60 }, { 17, 500, 100 }, { 6, 676, 150 }, { 25, 640, 110 }, { 29, 690, 150 } };
    for (int r = 0; r < 7; r++) { // dopo molto tempo a caso si deve essere ancora liberi di muoversi, o tornati al checkpoint
        int stuck = 0; unsigned seed = 7;
        for (int k = 0; k < 400; k++) {
            start(rooms[r].sector); if (rooms[r].x) { g.pos = (Vec){ FX(rooms[r].x), FX(rooms[r].y) }; g.checkpoint = (Vec){ FX(380), FX(160) }; }
            Input in = { 0 }; int lo = 1 << 30, hi = 0;
            for (int i = 0; i < 1500; i++) {
                if (i % 16 == 0) { seed = seed * 1103515245 + 12345; unsigned v = seed >> 16; in = (Input){ .left = v % 5 < 2, .right = v % 5 >= 2, .jump_held = v >> 4 & 1, .jump_pressed = v >> 4 & 1, .clear = v % 31 == 0 }; } else in.jump_pressed = in.clear = false;
                game_update(&g, &in);
                if (i > 1000) { if (g.pos.x < lo) lo = g.pos.x; if (g.pos.x > hi) hi = g.pos.x; }
            }
            stuck += hi - lo < FX(6);
        }
        printf("  settore %d: incastrati %d su 400\n", rooms[r].sector, stuck); check(!stuck, "nessun incastro camminando a caso");
    }
    start(24); g.pos = (Vec){ FX(600), FX(160) }; idle(60); game_update(&g, &(Input){ .right = true }); int d0 = g.deaths; for (int i = 0; i < 200; i++) game_update(&g, &(Input){ .right = true }); check(g.deaths > d0 || g.pos.x < FX(570), "settore 24: chi arriva tardi torna al checkpoint");
    start(12); put_bar(0, M_POLYMER, 160, 160, 224, 160, false); idle(200); check(!g.group_on[0], "settore 12: una barra piatta non sostituisce il ghiaccio");
    for (int s = 7; s <= 14; s += 7) for (int m = 0; m < 2; m++) { // la miccia: solo ciò che si scioglie spegne il raggio
        start(s); int x = s == 7 ? 660 : 108; put_bar(0, m ? M_ICE : M_METAL, x - 10, 164, x + 10, 164, false); g.world.body[0].timer = ICE_FRAMES; int k = s == 7;
        idle(60); bool lit = g.group_on[k]; idle(700); check(lit && g.group_on[k] == !m, m ? "il ghiaccio libera il pulsante da solo" : "il metallo lo tiene premuto per sempre");
    }
    for (int s = 7; s <= 14; s += 7) { // oltre la porta il ghiaccio è fuori schermo, anche camminando col pennino appoggiato (la telecamera resta indietro)
        start(s); int k = s == 7, edge = 0, door = 0;
        for (int i = 0; i < MAX_ENTITIES; i++) if (g.ent[i].type == E_PLATE && g.ent[i].group == k) edge = FX_INT(g.ent[i].pos.x) - 4 + g.ent[i].w * TILE;
        for (int x = 0; x < g.map_w; x++) if (g.map[10][x] == T_DOOR + k) door = (x + 1) * TILE;
        printf("  settore %d: margine fuori schermo %d px\n", s, door - (SCREEN_W - 32) - edge); check(door - (SCREEN_W - 32) - edge >= 24, "il ghiaccio non si può toccare da oltre la porta");
    }
    start(20); put_bar(0, M_METAL, 422, 54, 408, 109, false); idle(400); check(!g.group_on[1], "settore 20: una barra ripida non arriva al pulsante");
    return bad != 0;
}
