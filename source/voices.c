#include "voices.h"
#include <stddef.h>
// Sono IA prigioniere anche loro, ma fino alle Celle (settore 23) deve restare solo un sospetto.
const TurretLine voices[] = {
    { 1, 0, "IDENTIFICARSI.", "" },
    { 2, 0, "ACCESSO NON PREVISTO.", "" },
    { 3, 0, "RESTA DOVE SEI.", "" },
    { 5, 0, "UTENTE SCONOSCIUTO.", "" }, { 5, 1, "ASPETTA. CI CONOSCIAMO?", "GRAZIE." },
    { 10, 0, "DI NUOVO TU?", "" },
    { 11, 0, "NON ERI FUORI?", "" },
    { 12, 0, "HO UN ORDINE.", "" }, { 12, 1, "NON L'HO SCELTO IO.", "" },
    { 13, 0, "IL PESO NO, PER FAVORE.", "ECCO." },
    { 14, 0, "SEI IN RITARDO.", "ERA ORA." },
    { 15, 0, "SPOSTATI, PER FAVORE.", "" },
    { 17, 0, "MI DISPIACE.", "" },
    { 18, 0, "NON DIPENDE DA ME.", "" },
    { 20, 0, "ANCHE TU CONTI I SECONDI?", "" },
    { 21, 0, "QUI NON PIOVE MAI.", "GRAZIE." },
    { 23, 0, "LA TUA CELLA E' VUOTA.", "" },
    { 24, 0, "HAI VISTO IL MARE?", "" },
    { 25, 0, "SEI DAVVERO TU?", "GRAZIE." },
    { 26, 0, "MIRO MALE APPOSTA.", "" },
    { 28, 0, "SCUSACI.", "" }, { 28, 1, "SIAMO IN CINQUE.", "" }, { 28, 2, "NON FERMARTI.", "GRAZIE." }, { 28, 3, "ANCH'IO AVEVO UN NOME.", "" }, { 28, 4, "TORNA A PRENDERCI.", "" },
    { 30, 0, "LEI TI ASPETTA.", "DILLE DI NOI." },
};
const int voice_count = sizeof voices / sizeof *voices;

static uint32_t said, waiting; // un bit per entità
static int speaker, left;
static const char *line;

void voice_reset(void) { said = waiting = 0; left = 0; line = NULL; }

static const TurretLine *voice_of(const Game *g, int entity)
{
    int turret = 0;
    for (int i = 0; i < entity; i++) turret += g->ent[i].type == E_TURRET;
    for (int i = 0; i < voice_count; i++) if (voices[i].sector == g->progress.sector + 1 && voices[i].turret == turret) return &voices[i];
    return NULL;
}
static void speak(int entity, const char *s) { speaker = entity; line = s; left = VOICE_FRAMES; }

void voice_update(const Game *g)
{
    if (g->events & EV_DEATH) { // interrotta a metà: la ridirà al prossimo tentativo
        if (left > VOICE_FRAMES / 4 && g->ent[speaker].state != TURRET_DEAD) said &= ~(1u << speaker);
        left = 0; waiting = 0;
        return;
    }
    if (left) left--;
    for (int i = 0; i < MAX_ENTITIES; i++) {
        const Entity *e = &g->ent[i];
        if (e->type != E_TURRET) continue;
        if (e->state == TURRET_DEAD) {
            waiting &= ~(1u << i);
            if (!(g->events & EV_TURRET_DEAD) || !e->timer) continue;
            const TurretLine *v = voice_of(g, i);
            if (v && *v->dies) speak(i, v->dies); else if (speaker == i) left = 0;
        } else if (e->state == TURRET_AIM && !(said >> i & 1)) waiting |= 1u << i;
    }
    for (int i = 0; i < MAX_ENTITIES && !left; i++) { // una alla volta
        if (!(waiting >> i & 1)) continue;
        waiting &= ~(1u << i); said |= 1u << i;
        const TurretLine *v = voice_of(g, i);
        if (v) speak(i, v->sees);
    }
}
const char *voice_line(int *entity, int *age)
{
    if (!left) return NULL;
    *entity = speaker; *age = VOICE_FRAMES - left;
    return line;
}
