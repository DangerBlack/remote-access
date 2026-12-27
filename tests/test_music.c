// La musica: trentuno brani diversi, sempre in scala, con lo stesso tema, nei limiti dei canali.
#include "music.h"
#include <stdio.h>
#include <string.h>
static int bad;
static void check(bool ok, const char *what) { printf("  %s %s\n", ok ? "ok     " : "FALLITO", what); bad += !ok; }
enum { TRACKS = 31 };
int main(void)
{
    static signed char seq[TRACKS][VOICES][MUSIC_STEPS]; int off = 0, range = 0, same = 0, near = 0, theme = 0;
    for (int t = 0; t < TRACKS; t++) for (int v = 0; v < VOICES; v++) for (int s = 0; s < MUSIC_STEPS; s++) {
        int n = music_note(t, v, s); seq[t][v][s] = n;
        if (v == V_DRUMS) range += n < 0 || n > 4; else if (n > 0) range += n < 28 || n > 100;
    }
    static const int minor[7] = { 0, 2, 3, 5, 7, 8, 10 };
    for (int t = 0; t < TRACKS; t++) { int root = seq[t][V_BASS][0]; for (int v = 0; v < V_DRUMS; v++) for (int s = 0; s < MUSIC_STEPS; s++) { int n = seq[t][v][s], in = n <= 0; for (int k = 0; k < 7; k++) in |= (n - root + 120) % 12 == minor[k]; off += !in; } }
    for (int a = 0; a < TRACKS; a++) for (int b = a + 1; b < TRACKS; b++) {
        int diff = 0, shift = seq[a][V_BASS][0] - seq[b][V_BASS][0]; // confronto a parità di tonalità
        for (int v = 0; v < V_DRUMS; v++) for (int s = 0; s < MUSIC_STEPS; s++) { int x = seq[a][v][s], y = seq[b][v][s]; diff += (x > 0) != (y > 0) || (x > 0 && x - y != shift); }
        same += diff < 200; near += b == a + 1 && diff < 400;
    }
    for (int t = 0; t < TRACKS; t++) { int keep = 0; for (int s = 0; s < 64; s++) keep += (seq[t][V_LEAD][s] > 0) == (seq[0][V_LEAD][s] > 0); theme += keep == 64; }
    printf("  fuori scala %d, fuori estensione %d, coppie simili %d, vicini simili %d, col tema %d\n", off, range, same, near, theme);
    check(!off && !range, "note in scala e suonabili"); check(!same && !near, "ogni settore ha il suo brano"); check(theme == TRACKS, "il tema è comune a tutti");
    int loud = 0, silent = 0, freq = 0, msgs = 0, most = 0; Voice old[VOICES] = { 0 };
    for (int t = 0; t < TRACKS; t++) { music_play(t); for (int i = 0; i < 4000; i++) {
        music_frame(false); int sum = 0, m = 0; for (int v = 0; v < VOICES; v++) { sum += music_voice[v].volume; freq += music_voice[v].volume && music_voice[v].freq < 256; m += (old[v].freq != music_voice[v].freq) + (old[v].volume != music_voice[v].volume); }
        memcpy(old, music_voice, sizeof old); msgs += m; if (m > most) most = m; if (sum > loud) loud = sum; if (i > 100 && i < 3000) silent += !sum; } }
    printf("  volume massimo %d su 254, comandi per fotogramma: medi %.1f, massimi %d\n", loud, msgs / 124000., most); check(loud <= 200 && !freq && silent < 900, "volumi e frequenze nei limiti");
    music_on = false; music_frame(false); int sum = 0; for (int v = 0; v < VOICES; v++) sum += music_voice[v].volume; check(!sum, "spenta: silenzio");
    return bad != 0;
}
