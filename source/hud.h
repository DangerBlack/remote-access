#ifndef HUD_H
#define HUD_H
#include "game.h"
// Schermo superiore: disegnato in un buffer a 8 bit, senza dipendenze dal DS.
enum { HUD_COLORS = 21 };
extern uint8_t hud_pixels[SCREEN_H][SCREEN_W];
extern const uint16_t hud_palette[HUD_COLORS];
void hud_init(void); // da chiamare a ogni nuovo settore
void hud_draw(const Game *g);
void hud_menu(const Game *g, int selected);
#endif
