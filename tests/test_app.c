// Percorsi tra le schermate, avanzamento e salvataggio; ogni schermata viene anche disegnata.
#include "hud.h"
#include "lang.h"
#include "music.h"
#include "save.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static Game g; static App a; static int bad, saves;
static void check(bool ok, const char *what) { printf("  %s %s\n", ok ? "ok     " : "FALLITO", what); bad += !ok; }
static void step(UiInput in) { app_update(&a, &g, &in); saves += a.save; if (a.new_sector) hud_init(); if (a.state == APP_PLAY) hud_draw(&g); else hud_screen(&a, &g); }
static bool tap(const char *name)
{
    const char *l[5]; int n = app_buttons(&a, l);
    for (int i = 0; i < n; i++) if (!strcmp(l[i], name)) { step((UiInput){ .tap = true, .tx = 128, .ty = app_button_y(n, i) + 12 }); return true; }
    return false;
}
static void win(void) { g.won = true; for (int i = 0; i < 121; i++) step((UiInput){ 0 }); if (a.state == APP_CARD) step((UiInput){ .a = true }); }
static void reboot(void) // come spegnere e riaccendere: resta solo ciò che è nel file
{
    uint8_t f[SAVE_SIZE]; memset(f, 0, sizeof f); save_encode(f, &a.best, a.finished, 1);
    uint32_t seq; app_init(&a); save_pick(f, &a.best, &a.finished, &seq); memset(&g, 0, sizeof g); step((UiInput){ 0 }); tap("ENTRA");
}
int main(void)
{
    app_init(&a); step((UiInput){ 0 }); check(a.state == APP_SPLASH, "si parte dal titolo");
    tap("ENTRA"); check(a.state == APP_MENU && !tap("CONTINUA") && !tap("SETTORI"), "primo avvio: niente Continua né Settori");
    tap("OPZIONI"); check(a.state == APP_OPTIONS, "opzioni"); tap("COMANDI"); check(a.state == APP_HELP, "comandi"); step((UiInput){ .b = true }); check(a.state == APP_OPTIONS, "B torna alle opzioni"); step((UiInput){ .b = true }); check(a.state == APP_MENU, "e poi al menu");
    tap("NUOVA PARTITA"); check(a.state == APP_CARD, "prima la storia"); tap("AVANTI"); check(a.state == APP_PLAY && g.progress.sector == 0 && !saves, "settore 1");
    g.pos.x = FX(99); step((UiInput){ .start = true }); check(a.state == APP_PAUSE && !tap("SETTORI"), "pausa"); tap("MENU"); tap("CONTINUA"); check(a.state == APP_PLAY && g.pos.x == FX(99), "continua: partita intatta");
    int32_t home = g.checkpoint.x; step((UiInput){ .start = true }); tap("DAL CHECKPOINT"); check(a.state == APP_PLAY && g.pos.x == home && g.deaths == 1, "dal checkpoint");
    g.won = true; step((UiInput){ 0 }); check(saves == 1 && a.best.unlocked == 1, "si salva appena il settore è violato"); win(); check(g.progress.sector == 1 && saves == 1, "poi il settore 2, un solo salvataggio");
    g.progress.ram |= 2; step((UiInput){ 0 }); step((UiInput){ 0 }); check(saves == 2 && a.best.ram == 2, "un ricordo si salva subito");
    win(); win(); reboot(); check(a.best.unlocked == 3 && a.best.ram == 2, "riaccendendo i progressi ci sono");
    tap("SETTORI"); for (int i = 0; i < 40; i++) step((UiInput){ .down = true }); check(a.state == APP_MAP && a.selected == 3, "l'elenco finisce all'ultimo raggiunto");
    step((UiInput){ .up = true }); step((UiInput){ .up = true }); step((UiInput){ .a = true }); check(g.progress.sector == 1, "un settore fatto si rigioca"); saves = 0; win(); check(!saves && a.best.unlocked == 3, "rigiocarlo non fa perdere il punto raggiunto");
    reboot(); tap("CONTINUA"); check(a.state == APP_PLAY && g.progress.sector == 3 && (g.progress.materials & 7) == 7 && g.memory_max == MEMORY_BASE + 16, "Continua: ultimo settore, con materiali e memoria");
    reboot(); saves = 0; tap("NUOVA PARTITA"); check(a.state == APP_CONFIRM && !saves, "nuova partita chiede conferma"); step((UiInput){ .a = true }); check(a.state == APP_MENU && a.best.unlocked == 3, "la risposta già selezionata è No");
    tap("NUOVA PARTITA"); tap("SI"); check(saves == 1 && !a.best.unlocked && !a.best.ram && a.state == APP_CARD, "con Sì si ricomincia"); tap("AVANTI");
    int order = 0, cards = 0; for (int s = 0; s < level_count - 1; s++) { g.won = true; for (int i = 0; i < 121; i++) step((UiInput){ 0 }); if (a.state == APP_CARD) { cards++; tap("AVANTI"); } order += a.state == APP_PLAY && g.progress.sector == s + 1; }
    check(order == level_count - 1 && cards == LAYERS - 1, "trenta settori in ordine, storia a ogni strato");
    win(); check(a.state == APP_CHOICE && !a.finished, "scelta finale"); saves = 0; tap("TUTTE"); check(a.state == APP_ENDING && a.ending == 1 && a.finished && saves == 1, "finale salvato"); tap("MENU"); reboot(); check(a.finished && a.best.unlocked == level_count - 1, "il titolo resta cambiato dopo il riavvio");

    uint8_t f[SAVE_SIZE]; Progress p = { .unlocked = 4, .materials = 7, .ram = 6 }, q; bool fin; uint32_t seq; memset(f, 0, sizeof f);
    check(save_pick(f, &q, &fin, &seq) < 0, "file vuoto: nessuna partita"); save_encode(f, &p, false, 7); p.unlocked = 5; save_encode(f + SAVE_SLOT, &p, true, 8);
    check(save_pick(f, &q, &fin, &seq) == 1 && q.unlocked == 5 && fin && seq == 8, "vale la copia più recente");
    int wrong = 0; for (int i = 0; i < 24; i++) for (int b = 0; b < 8; b++) { f[SAVE_SLOT + i] ^= 1 << b; wrong += save_pick(f, &q, &fin, &seq) != 0 || q.unlocked != 4; f[SAVE_SLOT + i] ^= 1 << b; } check(!wrong, "copia rovinata: si torna alla precedente");

    bool fits = true, told = true;
    for (int s = 0; s < level_count; s++) {
        bool ram = false;
        for (const LevelItem *i = levels[s].items; i->op != OP_END; i++) ram |= i->op == OP_ENTITY && i->kind == E_RAM;
        told &= ram == (memories[s][0] != 0); fits &= strlen(memories[s]) <= 40;
    }
    const char *all[400]; int n = 0;
    for (int s = 0; s < level_count; s++) { all[n++] = memories[s]; all[n++] = levels[s].name; all[n++] = levels[s].hint; all[n++] = levels[s].hint2; }
    for (int l = 0; l < LAYERS; l++) { all[n++] = layers[l].name; for (int i = 0; i < 4; i++) { all[n++] = layers[l].text[i]; fits &= strlen(layers[l].text[i]) <= 40; } }
    bool drawn = true;
    for (int i = 0; i < n; i++) for (const char *c = all[i]; *c; c++) if (*c != ' ' && !(hud_glyph(*c, 1) | hud_glyph(*c, 2))) { drawn = false; printf("  manca '%c' in: %s\n", *c, all[i]); }
    check(drawn, "tutti i caratteri esistono nel font"); check(told, "un ricordo per ogni bonus di memoria");
    for (int s = 0; s < APP_PLAY; s++) for (int k = 0; k < 2; k++) { App b = { .state = s, .started = k, .best.unlocked = k }; const char *t[5]; int m = app_buttons(&b, t); fits &= app_button_y(m, 0) >= 0 && app_button_y(m, m - 1) + BUTTON_H <= SCREEN_H; for (int i = 0; i < m; i++) fits &= strlen(t[i]) * 12 <= BUTTON_W; }
    check(fits, "testi e pulsanti entrano nello schermo");
    // Le due lingue: ogni testo tradotto, disegnabile e dentro lo schermo.
    int untranslated = 0, wide = 0; hud_overflow = NULL;
    for (language = LANG_EN; language >= LANG_IT; language--) {
        tr_missing = NULL;
        for (int i = 0; i < n; i++) for (const char *c = tr(all[i]); *c; c++) if (*c != ' ' && !(hud_glyph(*c, 1) | hud_glyph(*c, 2))) { bad++; printf("  manca '%c' in: %s\n", *c, tr(all[i])); }
        for (int s = 0; s < level_count; s++) { wide += strlen(tr(levels[s].name)) > 14 || strlen(tr(levels[s].hint)) > 21 || strlen(tr(levels[s].hint2)) > 42; if (strlen(tr(levels[s].hint)) > 21) puts(tr(levels[s].hint)); }
        for (int s = 0; s < APP_PLAY; s++) for (int sel = 0; sel < level_count; sel++) {
            App b = { .state = s, .selected = sel, .started = sel & 1, .finished = sel & 2, .no_card = sel & 4, .ending = sel & 1, .best.unlocked = level_count - 1, .best.ram = sel & 1 ? ~0u : 0, .next.sector = sel };
            const char *t[5]; int m = app_buttons(&b, t); for (int i = 0; i < m; i++) if (strlen(tr(t[i])) * 12 > BUTTON_W) { wide++; puts(tr(t[i])); }
            hud_screen(&b, &g); if (tr_missing) { printf("  senza traduzione: %s\n", tr_missing); tr_missing = NULL; untranslated++; }
        }
        for (int s = 0; s < level_count; s++) for (int k = 0; k < 24; k++) { // suggerimenti, errori, raccolte, morte, vittoria
            game_init(&g, (Progress){ .sector = s, .materials = 31, .pin = true }); hud_init();
            g.material = k % M_COUNT; g.pin_tool = k & 1;
            if (k >= 1 && k <= 9) { g.error = k; g.error_timer = 9; } else if (k >= 10 && k < 15) { g.pickup = E_LIBRARY; g.pickup_arg = k - 10; g.pickup_timer = 9; }
            else if (k == 15) { g.pickup = E_PIN; g.pickup_timer = 9; } else if (k == 16) { g.pickup = E_RAM; g.pickup_timer = 9; } else if (k == 17) g.lost_timer = 9; else if (k == 18) g.won = true;
            hud_draw(&g); hud_draw(&g); if (tr_missing) { printf("  senza traduzione: %s\n", tr_missing); tr_missing = NULL; untranslated++; }
        }
    }
    language = LANG_IT; if (hud_overflow) printf("  esce dallo schermo: %s\n", hud_overflow);
    check(!untranslated, "tutto è tradotto in inglese"); check(!wide && !hud_overflow, "le due lingue entrano nello schermo");
    app_init(&a); a.state = APP_MENU; tap("OPZIONI"); saves = 0; tap("ENGLISH"); check(language == LANG_EN && saves == 1 && a.state == APP_OPTIONS, "il menu cambia lingua e la salva");
    save_encode(f, &p, false, 9); check(save_language(f) == LANG_EN && save_pick(f, &q, &fin, &seq) == 0 && q.unlocked == 5, "la lingua sta nel salvataggio, i progressi restano"); f[16] = 0; check(save_language(f) == -1, "salvataggi vecchi: vale la lingua della console");
    tap("ENGLISH"); check(language == LANG_IT, "e torna in italiano");
    saves = 0; tap("MUSICA: SI"); check(!music_on && saves == 1 && !tap("MUSICA: SI"), "la musica si spegne e la scelta si salva"); save_encode(f, &p, false, 10); check(!save_music(f), "resta spenta dopo il riavvio"); f[17] = 0; check(save_music(f), "salvataggi vecchi: musica accesa");
    tap("MUSICA: NO"); check(music_on, "e si riaccende"); a.back = APP_PAUSE; tap("INDIETRO"); check(a.state == APP_PAUSE, "dalla pausa si torna in pausa");
    srand(3); for (int i = 0; i < 60000; i++) { if (a.state == APP_PLAY && rand() % 40 == 0) g.won = true; step((UiInput){ .up = rand() % 5 == 0, .down = rand() % 5 == 0, .a = rand() % 5 == 0, .b = rand() % 9 == 0, .start = rand() % 9 == 0, .tap = rand() % 5 == 0, .tx = rand() % 256, .ty = rand() % 192 }); if (a.selected < 0 || a.selected > level_count - 1 || a.best.unlocked >= level_count) { bad++; break; } }
    check(!bad, "60000 input casuali");
    return bad != 0;
}
