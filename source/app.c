#include "app.h"
#include "lang.h"
#include "music.h"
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
static void enter(App *a, Game *g, int sector)
{
    a->next = a->best;
    a->next.sector = sector;
    if (layers[layer_of(sector)].first == sector) go(a, APP_CARD); else play(a, g);
}
static void keep(App *a, const Game *g, int unlocked)
{
    Progress old = a->best, *b = &a->best;
    if (unlocked >= level_count) unlocked = level_count - 1;
    if (unlocked > b->unlocked) b->unlocked = unlocked;
    b->ram |= g->progress.ram; b->materials |= g->progress.materials; b->pin |= g->progress.pin;
    if (b->unlocked != old.unlocked || b->ram != old.ram) a->save = !a->test;
}
static bool has_progress(const App *a) { return a->best.unlocked || a->best.ram; }
void app_init(App *a) { memset(a, 0, sizeof *a); }
void app_unlock_all(App *a) { a->test = true; a->best.unlocked = level_count - 1; }

typedef enum { B_ENTER, B_CONTINUE, B_NEW, B_SECTORS, B_HELP, B_BACK, B_UP, B_DOWN, B_GO, B_NEXT, B_RESUME, B_CHECKPOINT, B_MENU, B_TWO, B_ALL, B_NO, B_YES, B_LANGUAGE, B_OPTIONS, B_MUSIC } Button;
static const char *const names[] = { "ENTRA", "CONTINUA", "NUOVA PARTITA", "SETTORI", "COMANDI", "INDIETRO", "SU", "GIU'", "ENTRA", "AVANTI", "RIPRENDI", "DAL CHECKPOINT", "MENU", "IN DUE", "TUTTE", "NO", "SI", "ENGLISH", "OPZIONI", "MUSICA: SI" };
static int buttons(const App *a, Button b[5])
{
    int n = 0;
    switch (a->state) {
    case APP_SPLASH: b[n++] = B_ENTER; break;
    case APP_MENU:
        if (a->started || has_progress(a)) b[n++] = B_CONTINUE;
        b[n++] = B_NEW;
        if (a->best.unlocked) b[n++] = B_SECTORS;
        b[n++] = B_OPTIONS;
        break;
    case APP_OPTIONS: b[n++] = B_MUSIC; b[n++] = B_LANGUAGE; b[n++] = B_HELP; b[n++] = B_BACK; break;
    case APP_HELP: b[n++] = B_BACK; break;
    case APP_MAP: b[n++] = B_UP; b[n++] = B_DOWN; b[n++] = B_GO; b[n++] = B_BACK; break;
    case APP_CARD: b[n++] = B_NEXT; break;
    case APP_PAUSE:
        b[n++] = B_RESUME; b[n++] = B_CHECKPOINT;
        if (a->best.unlocked) b[n++] = B_SECTORS;
        b[n++] = B_OPTIONS; b[n++] = B_MENU;
        break;
    case APP_CHOICE: b[n++] = B_TWO; b[n++] = B_ALL; break;
    case APP_ENDING: b[n++] = B_MENU; break;
    case APP_CONFIRM: b[n++] = B_NO; b[n++] = B_YES; break;
    case APP_PLAY: break;
    }
    return n;
}
int app_buttons(const App *a, const char *l[5])
{
    Button b[5];
    int n = buttons(a, b);
    for (int i = 0; i < n; i++) l[i] = b[i] == B_MUSIC && !music_on ? "MUSICA: NO" : names[b[i]];
    return n;
}
int app_button_y(int count, int i) { return 96 - count * 18 + i * 36 + 6; }

static void press(App *a, Game *g, Button b)
{
    switch (b) {
    case B_ENTER: go(a, APP_MENU); break;
    case B_CONTINUE: if (a->started) go(a, APP_PLAY); else enter(a, g, a->best.unlocked); break;
    case B_NEW:
        if (has_progress(a) && !a->test) { go(a, APP_CONFIRM); break; }
        enter(a, g, 0);
        break;
    case B_YES:
        a->best = (Progress){ 0 }; a->finished = a->started = false; a->save = true;
        enter(a, g, 0);
        break;
    case B_NO: go(a, APP_MENU); break;
    case B_LANGUAGE: language = (language + 1) % LANGUAGES; a->save = !a->test; break; // il pulsante porta il nome dell'altra lingua
    case B_SECTORS: case B_OPTIONS:
        a->back = a->state; a->selected = a->started ? g->progress.sector : a->best.unlocked;
        go(a, b == B_OPTIONS ? APP_OPTIONS : APP_MAP);
        break;
    case B_HELP: go(a, APP_HELP); break;
    case B_MUSIC: music_on = !music_on; a->save = !a->test; break;
    case B_BACK: go(a, a->state == APP_HELP ? APP_OPTIONS : a->back); break;
    case B_UP: if (a->selected > 0) a->selected--; break;
    case B_DOWN: if (a->selected < a->best.unlocked) a->selected++; break;
    case B_GO: enter(a, g, a->selected); break;
    case B_NEXT: play(a, g); break;
    case B_RESUME: go(a, APP_PLAY); break;
    case B_CHECKPOINT: game_give_up(g); go(a, APP_PLAY); break;
    case B_MENU: if (a->state == APP_ENDING) a->started = false; go(a, APP_MENU); break;
    case B_TWO: case B_ALL: a->ending = b == B_ALL; a->finished = true; a->save = !a->test; go(a, APP_ENDING); break;
    }
}

void app_update(App *a, Game *g, const UiInput *in)
{
    a->new_sector = a->save = false;
    if (a->state == APP_PLAY) {
        // Si salva subito: un ricordo quando lo trovi, il settore appena è violato.
        if (g->progress.ram & ~a->best.ram) keep(a, g, 0);
        if (g->won && !a->win_timer) keep(a, g, g->progress.sector + 1);
        if (in->start && !g->won) { game_cancel_stroke(g); go(a, APP_PAUSE); return; }
        if (!g->won || ++a->win_timer <= 120) return;
        a->win_timer = 0;
        if (g->progress.sector + 1 >= level_count) { go(a, APP_CHOICE); return; }
        enter(a, g, g->progress.sector + 1);
        return;
    }
    Button b[5];
    int n = buttons(a, b);
    if (in->tap)
        for (int i = 0; i < n; i++) {
            int y = app_button_y(n, i);
            if (in->tx >= BUTTON_X && in->tx < BUTTON_X + BUTTON_W && in->ty >= y - 4 && in->ty < y + BUTTON_H + 4) { a->focus = i; press(a, g, b[i]); return; }
        }
    if (a->state == APP_MAP) { // nell'elenco la croce scorre i settori
        a->focus = 2;
        if (in->up) press(a, g, B_UP);
        else if (in->down) press(a, g, B_DOWN);
        else if (in->a) press(a, g, B_GO);
        else if (in->b || in->start) press(a, g, B_BACK);
        return;
    }
    if (in->up) a->focus = (a->focus + n - 1) % n;
    if (in->down) a->focus = (a->focus + 1) % n;
    if (in->b && a->state == APP_OPTIONS) press(a, g, B_BACK);
    else if (in->b && (a->state == APP_HELP || a->state == APP_CONFIRM)) press(a, g, b[0]);
    else if ((in->b || in->start) && a->state == APP_PAUSE) press(a, g, B_RESUME);
    else if (in->a || (in->start && a->state == APP_SPLASH)) press(a, g, b[a->focus]);
}
