#ifndef HUD_H
#define HUD_H
#include "app.h"
// Schermo superiore: disegnato in un buffer a 8 bit, senza dipendenze dal DS.
enum { HUD_COLORS = 22 };
extern uint8_t hud_pixels[SCREEN_H][SCREEN_W];
extern const uint16_t hud_palette[HUD_COLORS];
void hud_init(void); // da chiamare a ogni nuovo settore
void hud_draw(const Game *g);
void hud_screen(const App *a, const Game *g); // tutto ciò che non è il gioco
extern const char *hud_overflow;
uint8_t hud_glyph(char c, int col);           // una colonna del font, 7 bit
#endif
