// Schermate attorno al gioco: avvio, menu, pausa, mappa, storia e finale. Senza dipendenze dal DS.
#ifndef APP_H
#define APP_H
#include "game.h"
typedef enum { APP_SPLASH, APP_MENU, APP_HELP, APP_MAP, APP_CARD, APP_PAUSE, APP_CHOICE, APP_ENDING, APP_CONFIRM, APP_OPTIONS, APP_PLAY } AppState;
typedef struct { bool up, down, a, b, start, tap; int tx, ty; } UiInput;
typedef struct {
    AppState state, back;   // back: dove torna INDIETRO da mappa e opzioni
    int focus, selected, win_timer, ending;
    bool finished;          // dopo il finale REMOTE si spegne: non siete più lontani
    bool started, new_sector; // new_sector: vale un frame, quando parte un settore
    Progress next;   // il settore che sta per partire
    Progress best;   // ciò che si salva: settori raggiunti, materiali e ricordi
    bool save, no_card, test; // save: vale un frame. no_card: la scheda non risponde. test: tutto aperto, non si salva
} App;
enum { LAYERS = 5, BUTTON_W = 192, BUTTON_H = 24, BUTTON_X = (SCREEN_W - BUTTON_W) / 2 };
typedef struct { const char *name; int first; const char *text[4]; } Layer;
extern const Layer layers[LAYERS];
extern const char *const memories[]; // uno per settore
int layer_of(int sector);
void app_init(App *a);
void app_unlock_all(App *a); // per le prove
void app_update(App *a, Game *g, const UiInput *in);
int app_buttons(const App *a, const char *labels[5]); // nomi in italiano: chi disegna li traduce
int app_button_y(int count, int i);
#endif
