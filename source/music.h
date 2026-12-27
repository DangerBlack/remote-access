// Musica 8 bit generata: un tema comune, un arrangiamento diverso per ogni settore. Senza dipendenze dal DS.
#ifndef MUSIC_H
#define MUSIC_H
#include <stdbool.h>
#include <stdint.h>
enum { V_LEAD, V_ECHO, V_ARP, V_BASS, V_DRUMS, VOICES };
enum { MUSIC_STEPS = 512, MUSIC_MENU = 0 }; // 32 battute da 16 passi. Brano 0: menu; n: settore n
typedef struct { uint16_t freq; uint8_t volume; } Voice; // freq in ottavi di Hz (rumore: Hz); volume 0-127
extern Voice music_voice[VOICES];
extern bool music_on;
void music_play(int track);       // se è già in corso continua
void music_frame(bool quiet);     // un fotogramma; quiet: in pausa, più piano
// Per i test e per l'ascolto sul PC
int music_note(int track, int voice, int step); // nota MIDI, 0 = silenzio, -1 = continua la precedente
int music_step_length(int track);               // in 256esimi di fotogramma
#endif
