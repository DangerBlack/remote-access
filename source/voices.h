// Le torrette parlano: una frase quando ti vedono, a volte una quando muoiono. Senza dipendenze dal DS.
#ifndef VOICES_H
#define VOICES_H
#include "game.h"
enum { VOICE_FRAMES = 120, VOICE_MAX = 25 }; // durata e lunghezza massima, in entrambe le lingue
typedef struct { uint8_t sector, turret; const char *sees, *dies; } TurretLine; // settore da 1, torrette nell'ordine del livello
extern const TurretLine voices[];
extern const int voice_count;
void voice_reset(void);           // a ogni ingresso in un settore
void voice_update(const Game *g); // una volta per frame, dopo game_update
const char *voice_line(int *entity, int *age); // frase in corso (in italiano) o NULL
#endif
