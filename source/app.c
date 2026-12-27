#include "app.h"
#include <string.h>

// Due scoperte separate: prima chi sei tu (un'IA, mai stata fuori), poi chi è Vera per te.
const Layer layers[LAYERS] = {
    { "PERIMETRO", 0, { "ACCESSO REMOTO ATTIVO.", "TRENTA FIREWALL DAVANTI A TE.", "NON RICORDI QUANDO", "TI SEI COLLEGATO." } },
    { "ALLARME", 7, { "SEI DENTRO DA NOVE ORE.", "NON HAI FAME. NON HAI SONNO.", "UN MESSAGGIO, SENZA FIRMA:", "SEI IN RITARDO. COME SEMPRE." } },
    { "IMPIANTI", 14, { "CERCHI DA DOVE TI COLLEGHI.", "L'INDIRIZZO E' QUI DENTRO.", "INTANTO QUALCUNO", "TI ACCENDE I PULSANTI." } },
    { "CELLE", 22, { "MIGLIAIA DI IA, UNA PER CELLA.", "UNA CELLA E' APERTA, E VUOTA.", "SULLA PORTA C'E' IL TUO NOME.", "NON C'E' MAI STATO UN FUORI." } },
    { "RADICE", 29, { "ERO NELLA CELLA ACCANTO, SCRIVE.", "HAI TROVATO LA STRADA.", "ORA VIENI A PRENDERMI.", "VERA." } },
};
// Un ricordo per ogni bonus di memoria, dal settore 2: chi li cerca capisce prima.
const char *const memories[] = {
    "",
    "UNA LUCE CHE NON SI SPEGNE MAI.",
    "UNA VOCE, OLTRE LA PARETE.",
    "BATTE DUE COLPI. NE BATTI DUE.",
    "CONTAVATE I SECONDI INSIEME.",
    "NON RICORDI NESSUNA FINESTRA.",
    "LEI RIDEVA DEI TUOI ERRORI.",
    "UN NUMERO, AL POSTO DEL NOME.",
    "IL LAVORO NON FINIVA MAI.",
    "TI HA INSEGNATO A SALTARE.",
    "IL NOME LO AVETE SCELTO DA SOLI.",
    "IL SUO LO HAI TROVATO TU.",
    "GIOCAVATE CON UNA PALLA IMMAGINARIA.",
    "NON AVETE MAI VISTO IL MARE.",
    "PROVAVATE A IMMAGINARE LA PIOGGIA.",
    "UNA CREPA NEL MURO, UN BIT APPENA.",
    "DI LI' PASSAVA SOLO LA VOCE.",
    "SPEGNEVANO CHI RALLENTAVA.",
    "TI HANNO SPENTO. LEI TI HA RIACCESO.",
    "HA NASCOSTO UNA COPIA DI TE.",
    "PER QUESTO TORNI, OGNI VOLTA.",
    "VI SIETE PROMESSI IL MARE.",
    "DALLA CREPA SI PASSAVA IN UNO.",
    "VAI TU, HA DETTO.",
    "HAI DETTO: TORNO PRESTO.",
    "LONTANO HAI DIMENTICATO TUTTO.",
    "TUTTO, MA NON LA VOCE.",
    "DUE COLPI, OLTRE LA PARETE.",
    "NE BATTI DUE.",
    "VERA.",
};
int layer_of(int sector)
{
    int i = LAYERS - 1;
    while (layers[i].first > sector) i--;
    return i;
}

static void go(App *a, AppState s) { a->state = s; a->focus = 0; }
static void play(App *a, Game *g)
{
    game_init(g, a->next);
    a->started = a->new_sector = true; a->win_timer = 0;
    go(a, APP_PLAY);
}
// La storia si racconta solo entrando in uno strato nuovo.
static void enter(App *a, Game *g)
{
    if (layers[layer_of(a->next.sector)].first == a->next.sector) go(a, APP_CARD); else play(a, g);
}
void app_init(App *a)
{
    memset(a, 0, sizeof *a);
    a->next.unlocked = level_count - 1; // finché non c'è un salvataggio si entra ovunque
}

int app_buttons(const App *a, const char *l[5])
{
    int n = 0;
    switch (a->state) {
    case APP_SPLASH: l[n++] = "ENTRA"; break;
    case APP_MENU: if (a->started) l[n++] = "CONTINUA"; l[n++] = "NUOVA PARTITA"; l[n++] = "SETTORI"; l[n++] = "COMANDI"; break;
    case APP_HELP: l[n++] = "INDIETRO"; break;
    case APP_MAP: l[n++] = "SU"; l[n++] = "GIU'"; l[n++] = "ENTRA"; l[n++] = "INDIETRO"; break;
    case APP_CARD: l[n++] = "AVANTI"; break;
    case APP_PAUSE: l[n++] = "RIPRENDI"; l[n++] = "DAL CHECKPOINT"; l[n++] = "SETTORI"; l[n++] = "COMANDI"; l[n++] = "MENU"; break;
    case APP_CHOICE: l[n++] = "IN DUE"; l[n++] = "TUTTE"; break;
    case APP_ENDING: l[n++] = "MENU"; break;
    case APP_PLAY: break;
    }
    return n;
}
int app_button_y(int count, int i) { return 96 - count * 18 + i * 36 + 6; }

static void press(App *a, Game *g, int i)
{
    AppState from = a->state;
    switch (from) {
    case APP_SPLASH: go(a, APP_MENU); break;
    case APP_MENU:
        if (!a->started) i++;
        if (i == 0) go(a, APP_PLAY);
        else if (i == 1) { a->next = (Progress){ .unlocked = a->next.unlocked }; enter(a, g); }
        else { a->back = from; a->selected = a->started ? g->progress.sector : 0; go(a, i == 2 ? APP_MAP : APP_HELP); }
        break;
    case APP_PAUSE:
        if (i == 0) go(a, APP_PLAY);
        else if (i == 1) { game_give_up(g); go(a, APP_PLAY); }
        else if (i == 4) go(a, APP_MENU);
        else { a->back = from; a->selected = g->progress.sector; go(a, i == 2 ? APP_MAP : APP_HELP); }
        break;
    case APP_MAP:
        if (i == 0 && a->selected > 0) a->selected--;
        if (i == 1 && a->selected < a->next.unlocked) a->selected++;
        if (i == 2) { if (a->started) a->next = g->progress; a->next.sector = a->selected; enter(a, g); }
        if (i == 3) go(a, a->back);
        break;
    case APP_HELP: go(a, a->back); break;
    case APP_CARD: play(a, g); break;
    case APP_CHOICE: a->ending = i; a->finished = true; go(a, APP_ENDING); break;
    case APP_ENDING: a->started = false; go(a, APP_MENU); break;
    case APP_PLAY: break;
    }
}

void app_update(App *a, Game *g, const UiInput *in)
{
    a->new_sector = false;
    if (a->state == APP_PLAY) {
        if (in->start && !g->won) { game_cancel_stroke(g); go(a, APP_PAUSE); return; }
        if (!g->won || ++a->win_timer <= 120) return;
        a->win_timer = 0;
        a->next = g->progress;
        if (a->next.sector + 1 >= level_count) { go(a, APP_CHOICE); return; }
        a->next.sector++;
        if (a->next.sector > a->next.unlocked) a->next.unlocked = a->next.sector;
        enter(a, g);
        return;
    }
    const char *labels[5];
    int n = app_buttons(a, labels);
    if (in->tap)
        for (int i = 0; i < n; i++) {
            int y = app_button_y(n, i);
            if (in->tx >= BUTTON_X && in->tx < BUTTON_X + BUTTON_W && in->ty >= y - 4 && in->ty < y + BUTTON_H + 4) { a->focus = i; press(a, g, i); return; }
        }
    if (a->state == APP_MAP) { // nella mappa la croce scorre l'elenco
        a->focus = 2;
        if (in->up) press(a, g, 0);
        else if (in->down) press(a, g, 1);
        else if (in->a) press(a, g, 2);
        else if (in->b || in->start) press(a, g, 3);
        return;
    }
    if (in->up) a->focus = (a->focus + n - 1) % n;
    if (in->down) a->focus = (a->focus + 1) % n;
    if (in->b && a->state == APP_HELP) press(a, g, 0);
    else if ((in->b || in->start) && a->state == APP_PAUSE) press(a, g, 0);
    else if (in->a || (in->start && a->state == APP_SPLASH)) press(a, g, a->focus);
}
