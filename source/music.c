#include "music.h"
#include <string.h>
Voice music_voice[VOICES];
bool music_on = true;

// Ottavi di Hz per l'ottava MIDI 96-107; le altre si ottengono dividendo per due.
static const uint16_t top[12] = { 16744, 17740, 18795, 19912, 21096, 22351, 23680, 25088, 26580, 28160, 29834, 31609 };
static int pitch(int midi) { int f = top[midi % 12]; for (int o = midi / 12; o < 8; o++) f = (f + 1) / 2; return f; }

enum { H = -1, R = -2 }; // tieni, pausa
// Il tema: gradi della scala sopra la fondamentale dell'accordo, così regge su ogni giro.
// La quarta battuta finisce con due colpi: quelli di Vera, oltre la parete.
static const int8_t theme[4][16] = {
    { 0, H, H, 4, H, H, 2, H, 4, H, 7, H, H, H, 4, H },
    { 2, H, H, 4, H, H, 2, H, 1, H, 0, H, H, H, R, R },
    { 0, H, H, 4, H, H, 2, H, 4, H, 7, H, 9, H, 7, H },
    { 4, H, 2, H, 1, H, 2, H, 0, H, H, R, 0, R, 0, R },
};
static const int8_t scale[7] = { 0, 2, 3, 5, 7, 8, 10 }; // minore naturale
static const uint8_t chords[6][4] = { { 0, 5, 2, 6 }, { 0, 6, 5, 6 }, { 0, 3, 5, 4 }, { 0, 2, 6, 3 }, { 0, 0, 5, 6 }, { 0, 5, 3, 4 } };
static const uint16_t rhythm[6] = { 0x4949, 0x5549, 0x9249, 0x1155, 0x5511, 0x1249 }; // attacchi, bit 0 = primo passo
static const int8_t arps[5][8] = { { 0, 2, 4, 7, 4, 2, 4, 2 }, { 0, 4, 7, 4, 0, 4, 7, 9 }, { 7, 4, 2, 0, 7, 4, 2, 0 }, { 0, 7, 0, 7, 2, 7, 4, 7 }, { 0, 2, 4, 0, 2, 4, 0, 2 } };
static const int8_t basses[5][8] = { { 0, 0, 7, 0, 0, 0, 7, 0 }, { 0, R, 7, R, 0, R, 7, 7 }, { 0, 0, 0, 7, 0, 0, 4, 7 }, { 0, H, R, 0, H, R, 0, 7 }, { 0, 7, 0, 7, 0, 7, 0, 7 } }; // per ottavo
enum { KICK = 1, SNARE, HAT, OPEN };
static const uint8_t drums[5][16] = {
    { 1, 0, 3, 0, 2, 0, 3, 0, 1, 0, 1, 0, 2, 0, 3, 3 },
    { 1, 0, 3, 0, 1, 0, 3, 0, 1, 0, 3, 0, 1, 0, 3, 0 },
    { 1, 0, 3, 1, 2, 0, 3, 0, 3, 1, 1, 0, 2, 0, 4, 0 },
    { 1, 3, 3, 1, 2, 3, 3, 3, 1, 3, 1, 3, 2, 3, 3, 2 },
    { 1, 0, 0, 1, 0, 0, 1, 0, 2, 0, 0, 1, 0, 0, 4, 0 },
};
// Forma del brano, 4 battute per parte: tema, tema, risposta, risposta, respiro, risposta nuova, tema, tema.
enum { THEME, ANSWER, BREAK, NEW };
static const uint8_t form[8] = { THEME, THEME, ANSWER, ANSWER, BREAK, NEW, THEME, THEME };

// Numero riproducibile che dipende da brano e argomento: è ciò che rende diverso ogni settore.
static uint32_t hash(int track, int salt)
{
    uint32_t h = (uint32_t)track * 2654435761u ^ (uint32_t)salt * 40503u;
    h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; h *= 3266489917u; return h ^ h >> 16;
}
static int key(int track) { static const uint8_t k[7] = { 0, 3, 5, 10, 7, 2, 8 }; return 45 + k[track % 7]; } // La minore e vicine
static int style(int track, int salt, int n) { return (track + track / n * (salt | 1) + salt) % n; } // settori vicini, stili diversi
static int degree(int track, int d) { int o = 0; while (d >= 7) { d -= 7; o += 12; } while (d < 0) { d += 7; o -= 12; } return key(track) + scale[d] + o; }

int music_step_length(int track) // da 138 a 164 battiti al minuto, il menu è più lento
{
    return track == MUSIC_MENU ? 1920 : 1664 - track * 6 - (int)(hash(track, 9) % 5) * 16;
}
static int lead(int track, int part, int bar, int s)
{
    int kind = form[part];
    if (kind == THEME) { // ogni settore sposta qualche nota di passaggio, mai l'inizio delle battute
        int n = theme[bar][s];
        if (n > 0 && s % 8 && bar != 3 && hash(track, bar * 16 + s) % 4 == 0) n = n == 4 ? 5 : n == 2 ? 3 : n + 1;
        return n;
    }
    if (kind == BREAK) return bar & 1 ? (s == 8 || s == 10 ? 7 : s == 9 || s == 11 ? R : H) : s ? H : R; // due colpi, da lontano
    if (bar == 3 && s >= 11) return theme[3][s];
    int phrase = bar & 1, salt = kind * 64 + phrase * 16;
    uint32_t mask = rhythm[hash(track, salt + 200) % 6];
    if (!(mask >> s & 1)) return H;
    static const int8_t strong[4] = { 0, 2, 4, 7 }, weak[6] = { 1, 2, 3, 4, 5, 6 };
    uint32_t h = hash(track, salt + s);
    return (s % 4 ? weak[h % 6] : strong[h % 4]) + (kind == NEW ? 2 : 0) * (h >> 8 & 1);
}
int music_note(int track, int voice, int step)
{
    step %= MUSIC_STEPS;
    int s = step % 16, bar = step / 16 % 4, part = step / 64, kind = form[part];
    int chord = chords[track == MUSIC_MENU ? 0 : style(track, 3, 6)][bar], n;
    switch (voice) {
    case V_LEAD:
        n = lead(track, part, bar, s);
        if (n < 0) return n == H ? -1 : 0;
        n = degree(track, chord + n) + 24 + (part == 7 && track ? 12 : 0) - (chord >= 5 ? 12 : 0);
        while (n > 93) n -= 12; // oltre diventa stridulo
        return n;
    case V_ECHO: // il canto, tre passi dopo e più piano
        return step < 3 ? 0 : music_note(track, V_LEAD, step - 3);
    case V_ARP: {
        int a = style(track, 1, 5);
        if (part == 0 && track) return 0; // entra alla seconda frase
        if (track == MUSIC_MENU && s & 1) return -1;
        n = degree(track, chord + arps[a][(track == MUSIC_MENU ? s / 2 : s) % 8]) + 12 + (kind == BREAK ? 12 : 0);
        while (n > 93) n -= 12;
        return n;
    }
    case V_BASS:
        if (s & 1) return -1;
        if (kind == BREAK || track == MUSIC_MENU) return s % 8 ? -1 : degree(track, chord) - 12 + (s ? 12 : 0);
        n = basses[style(track, 2, 5)][s / 2];
        return n == H ? -1 : n == R ? 0 : degree(track, chord + n) - 12;
    case V_DRUMS:
        if (bar == 3 && (s == 12 || s == 14)) return KICK; // i due colpi
        if (bar == 3 && s > 11) return 0;
        if (kind == BREAK) return bar == 2 && s >= 8 ? SNARE : 0;
        if (track == MUSIC_MENU) return 0;
        if (part == 0 && bar < 2) return s % 4 ? 0 : KICK;
        return drums[style(track, 4, 5)][s];
    }
    return 0;
}

static int now = -1, step, clock, age[VOICES], hit;
static uint8_t base[VOICES];
void music_play(int track)
{
    if (track == now) return;
    now = track; step = -1; clock = 0;
    memset(base, 0, sizeof base); memset(age, 0, sizeof age);
}
void music_frame(bool quiet)
{
    static const uint8_t loud[VOICES] = { 40, 15, 17, 46, 0 };
    if (now < 0 || !music_on) { for (int v = 0; v < VOICES; v++) music_voice[v].volume = 0; return; }
    clock -= 256;
    if (clock < 0) {
        clock += music_step_length(now);
        step = (step + 1) % MUSIC_STEPS;
        for (int v = 0; v < VOICES; v++) {
            int n = music_note(now, v, step);
            if (n < 0 || (v == V_DRUMS && !n)) continue;
            age[v] = 0;
            if (v == V_DRUMS) { static const uint8_t vol[5] = { 0, 58, 40, 12, 18 }; hit = n; base[v] = vol[n]; }
            else { base[v] = n ? loud[v] : 0; if (n) music_voice[v].freq = pitch(n); }
        }
    }
    for (int v = 0; v < VOICES; v++) { // inviluppi: attacco netto e coda, a gradini di due fotogrammi
        int a = age[v]++ / 2 * 2, vol = base[v];
        if (v == V_DRUMS) {
            static const uint16_t tone[5] = { 0, 3200, 14000, 32000, 26000 };
            static const uint8_t decay[5] = { 0, 9, 6, 5, 2 };
            vol -= a * decay[hit]; music_voice[v].freq = hit == KICK ? tone[KICK] - (a < 8 ? a * 250 : 2000) : tone[hit];
        } else if (v == V_ARP) vol -= a * 2;
        else if (v == V_BASS) vol -= a;
        else vol -= a < 24 ? a / 2 : 12 + (a - 24) / 6;
        if (v != V_DRUMS && base[v] && vol < base[v] / 4) vol = v == V_ARP ? 0 : base[v] / 4;
        music_voice[v].volume = vol < 0 ? 0 : vol * (quiet ? 1 : 3) / 4; // sotto gli effetti
    }
}
