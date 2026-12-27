// Salvataggio: due copie alternate in un file di dimensione fissa, creato al primo salvataggio.
#ifndef SAVE_H
#define SAVE_H
#include "app.h"
enum { SAVE_SLOT = 512, SAVE_SIZE = 2 * SAVE_SLOT };
#define SAVE_PATH "fat:/remote.sav"
// Codifica pura, provata sul PC. seq cresce a ogni scrittura: vale la copia valida più recente.
void save_encode(uint8_t slot[SAVE_SLOT], const Progress *p, bool finished, uint32_t seq);
bool save_decode(const uint8_t slot[SAVE_SLOT], Progress *p, bool *finished, uint32_t *seq);
int save_language(const uint8_t slot[SAVE_SLOT]); // -1 nei salvataggi di prima che ci fosse la scelta
bool save_music(const uint8_t slot[SAVE_SLOT]); // accesa anche nei salvataggi di prima
int save_pick(const uint8_t file[SAVE_SIZE], Progress *p, bool *finished, uint32_t *seq); // copia usata, o -1
// Accesso alla scheda (solo DS). Se la scheda non risponde si gioca senza salvare.
bool save_open(App *a);
bool save_write(const App *a);
#endif
