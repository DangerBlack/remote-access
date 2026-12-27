#ifndef SCENE_H
#define SCENE_H
#include "app.h"
void scene_update(const Game *g); // effetti: da chiamare una volta per frame
void scene_draw(const Game *g);
void scene_screen(const App *a, const Game *g); // strati di firewall e pulsanti dei menu
#endif
