// Percorsi tra le schermate, con pulsanti e pennino; ogni schermata viene anche disegnata.
#include "hud.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static Game g; static App a; static int bad;
static void check(bool ok, const char *what) { printf("  %s %s\n", ok ? "ok     " : "FALLITO", what); bad += !ok; }
static void step(UiInput in) { app_update(&a, &g, &in); if (a.new_sector) hud_init(); if (a.state == APP_PLAY) hud_draw(&g); else hud_screen(&a, &g); }
static void tap(int i) { const char *l[5]; int n = app_buttons(&a, l); step((UiInput){ .tap = true, .tx = 128, .ty = app_button_y(n, i) + 12 }); }
static void win(void) { g.won = true; for (int i = 0; i < 121; i++) step((UiInput){ 0 }); }
int main(void)
{
    app_init(&a); step((UiInput){ 0 }); check(a.state == APP_SPLASH, "si parte dal titolo");
    tap(0); check(a.state == APP_MENU, "menu"); step((UiInput){ .tap = true, .tx = 3, .ty = 3 }); check(a.state == APP_MENU, "un tocco fuori non fa nulla");
    tap(2); check(a.state == APP_HELP, "comandi"); step((UiInput){ .b = true }); check(a.state == APP_MENU, "indietro con B");
    tap(0); check(a.state == APP_CARD && !a.started, "nuova partita: prima la storia"); tap(0); check(a.state == APP_PLAY && g.progress.sector == 0, "settore 1");
    g.pos.x = FX(99); step((UiInput){ .start = true }); check(a.state == APP_PAUSE, "pausa"); tap(4); tap(0); check(a.state == APP_PLAY && g.pos.x == FX(99), "continua dal menu: partita intatta");
    int32_t home = g.checkpoint.x; step((UiInput){ .start = true }); tap(1); check(a.state == APP_PLAY && g.pos.x == home && g.deaths == 1, "dal checkpoint");
    int cards = 0, order = 0; g.progress.ram = 5;
    for (int s = 0; s < level_count - 1; s++) { win(); if (a.state == APP_CARD) { cards++; step((UiInput){ .a = true }); } order += a.state == APP_PLAY && g.progress.sector == s + 1; }
    check(order == level_count - 1 && cards == LAYERS - 1 && g.progress.ram == 5, "trenta settori in ordine, storia a ogni strato, bonus conservati");
    win(); check(a.state == APP_CHOICE, "scelta finale"); check(!a.finished, "titolo intero fino al finale"); tap(1); check(a.state == APP_ENDING && a.ending == 1 && a.finished, "finale"); tap(0);
    tap(1); check(a.state == APP_MAP, "mappa"); for (int i = 0; i < 40; i++) step((UiInput){ .down = true }); check(a.selected == level_count - 1, "la mappa si ferma in fondo");
    step((UiInput){ .up = true }); tap(2); check(a.state == APP_PLAY && g.progress.sector == level_count - 2, "dalla mappa al settore scelto");
    bool fits = true, told = true;
    for (int s = 0; s < level_count; s++) {
        bool ram = false;
        for (const LevelItem *i = levels[s].items; i->op != OP_END; i++) ram |= i->op == OP_ENTITY && i->kind == E_RAM;
        told &= ram == (memories[s][0] != 0); fits &= strlen(memories[s]) <= 40;
    }
    const char *all[400]; int n = 0;
    for (int s = 0; s < level_count; s++) { all[n++] = memories[s]; all[n++] = levels[s].name; all[n++] = levels[s].hint; all[n++] = levels[s].hint2; }
    for (int l = 0; l < LAYERS; l++) { all[n++] = layers[l].name; for (int i = 0; i < 4; i++) all[n++] = layers[l].text[i]; }
    bool drawn = true;
    for (int i = 0; i < n; i++) for (const char *c = all[i]; *c; c++) if (*c != ' ' && !(hud_glyph(*c, 1) | hud_glyph(*c, 2))) { drawn = false; printf("  manca '%c' in: %s\n", *c, all[i]); }
    check(drawn, "tutti i caratteri esistono nel font");
    check(told, "un ricordo per ogni bonus di memoria");
    for (int l = 0; l < LAYERS; l++) for (int i = 0; i < 4; i++) fits &= strlen(layers[l].text[i]) <= 40;
    for (int s = 0; s <= APP_ENDING; s++) for (int k = 0; k < 2; k++) { App b = { .state = s, .started = k }; const char *t[5]; int n = app_buttons(&b, t); fits &= app_button_y(n, 0) >= 0 && app_button_y(n, n - 1) + BUTTON_H <= SCREEN_H; for (int i = 0; i < n; i++) fits &= strlen(t[i]) * 12 <= BUTTON_W; }
    check(fits, "testi e pulsanti entrano nello schermo");
    srand(3); for (int i = 0; i < 60000; i++) { if (a.state == APP_PLAY && rand() % 40 == 0) g.won = true; step((UiInput){ .up = rand() % 5 == 0, .down = rand() % 5 == 0, .a = rand() % 5 == 0, .b = rand() % 9 == 0, .start = rand() % 9 == 0, .tap = rand() % 5 == 0, .tx = rand() % 256, .ty = rand() % 192 }); }
    check(a.selected >= 0 && a.selected < level_count && g.progress.sector < level_count, "60000 input casuali");
    return bad != 0;
}
