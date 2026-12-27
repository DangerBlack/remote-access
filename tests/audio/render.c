// Ascolto sul PC: imita i canali del DS e scrive un WAV. Uso: render brano secondi file.wav
#include "music.h"
#include <stdio.h>
#include <stdlib.h>
int main(int c, char **v)
{
    enum { RATE = 32768 };
    int seconds = atoi(v[2]), n = seconds * RATE; FILE *f = fopen(v[3], "wb"); (void)c;
    uint32_t h[11] = { 0x46464952, 36 + n * 2, 0x45564157, 0x20746d66, 16, 1 | 1 << 16, RATE, RATE * 2, 2 | 16 << 16, 0x61746164, n * 2 }; fwrite(h, 4, 11, f);
    static const int duty[VOICES] = { 2, 2, 1, 4, 0 }; double ph[VOICES] = { 0 }; uint32_t lfsr = 0x7FFF; int bit = 1, peak = 0;
    music_play(atoi(v[1]));
    for (int i = 0, frame = -1; i < n; i++) {
        if ((int)(i * 59.8261 / RATE) != frame) { frame++; music_frame(false); }
        double out = 0;
        for (int k = 0; k < VOICES; k++) {
            if (k == V_DRUMS) { ph[k] += (double)music_voice[k].freq / RATE; while (ph[k] >= 1) { ph[k]--; bit = lfsr & 1; lfsr >>= 1; if (bit) lfsr ^= 0x6000; } out += (bit ? 1 : -1) * music_voice[k].volume; }
            else { ph[k] += music_voice[k].freq / 8. / RATE; ph[k] -= (int)ph[k]; out += (ph[k] * 8 < duty[k] ? 1 : -1) * music_voice[k].volume; }
        }
        int16_t s = out * 32767 / 256; if (abs(s) > peak) peak = abs(s); fwrite(&s, 2, 1, f);
    }
    fclose(f); printf("brano %s: picco %d%%\n", v[1], peak * 100 / 32767); return 0;
}
