// Frasi delle torrette: una per ciascuna, tradotte, disegnabili, dette una volta sola.
#include "hud.h"
#include "lang.h"
#include "voices.h"
#include <stdio.h>
#include <string.h>
static Game g; static int bad;
static void check(bool ok, const char *what) { printf("  %s %s\n", ok ? "ok     " : "FALLITO", what); bad += !ok; }
static const char *now(void) { int e, a; const char *s = voice_line(&e, &a); return s ? s : ""; }
static void tick(uint32_t events) { g.events = events; voice_update(&g); }
static int turret(int k) { for (int i = 0; i < MAX_ENTITIES; i++) if (g.ent[i].type == E_TURRET && !k--) return i; return -1; }
static void enter(int sector) { game_init(&g, (Progress){ .sector = sector - 1, .materials = 31 }); voice_reset(); }
int main(void)
{
    int turrets = 0, orphan = 0, wide = 0, blank = 0;
    for (int s = 1; s <= level_count; s++) { enter(s); for (int k = 0; turret(k) >= 0; k++) { int n = 0; for (int i = 0; i < voice_count; i++) n += voices[i].sector == s && voices[i].turret == k; turrets++; if (n != 1) { orphan++; printf("  settore %d, torretta %d: %d frasi\n", s, k, n); } } }
    check(turrets == voice_count && !orphan, "una frase per ogni torretta");
    for (language = LANG_EN; language >= LANG_IT; language--) for (int i = 0; i < voice_count; i++) for (int k = 0; k < 2; k++) {
        const char *s = tr(k ? voices[i].dies : voices[i].sees);
        if (strlen(s) > VOICE_MAX) { wide++; printf("  troppo lunga: %s\n", s); }
        for (; *s; s++) if (*s != ' ' && !(hud_glyph(*s, 1) | hud_glyph(*s, 2))) { blank++; printf("  manca %c\n", *s); }
    }
    language = LANG_IT; check(!tr_missing && !wide && !blank, "frasi tradotte, corte e disegnabili");

    enter(5); int a = turret(0), b = turret(1); tick(0); check(!*now(), "in silenzio finché non ti vede");
    g.ent[a].state = g.ent[b].state = TURRET_AIM; tick(0); check(!strcmp(now(), "UTENTE SCONOSCIUTO."), "parla quando ti vede");
    for (int i = 0; i < VOICE_FRAMES; i++) tick(0);
    check(!strcmp(now(), "ASPETTA. CI CONOSCIAMO?"), "una alla volta");
    for (int i = 0; i < VOICE_FRAMES + 5; i++) tick(0);
    check(!*now(), "e non si ripete");
    g.ent[b].state = TURRET_DEAD; g.ent[b].timer = 1; tick(EV_TURRET_DEAD); g.ent[b].timer = 0; check(!strcmp(now(), "GRAZIE."), "ultima parola");
    for (int i = 0; i < VOICE_FRAMES + 5; i++) tick(i == 9 ? EV_TURRET_DEAD : 0);
    check(!*now(), "un'altra esplosione non la fa riparlare");
    enter(1); a = turret(0); g.ent[a].state = TURRET_AIM; for (int i = 0; i < 20; i++) tick(0);
    tick(EV_DEATH); g.ent[a].state = TURRET_IDLE; tick(0); check(!*now(), "muori a metà frase: tace"); g.ent[a].state = TURRET_AIM; tick(0); check(*now(), "e la ridice al tentativo dopo");
    for (int i = 0; i < VOICE_FRAMES + 5; i++) tick(0);
    tick(EV_DEATH); tick(0); check(!*now(), "se l'avevi già letta, no");
    return bad != 0;
}
