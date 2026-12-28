#include "save.h"
#include "lang.h"
#include "music.h"
#include <string.h>
static uint32_t get32(const uint8_t *b) { return b[0] | b[1] << 8 | b[2] << 16 | (uint32_t)b[3] << 24; }
static void put32(uint8_t *b, uint32_t v) { for (int i = 0; i < 4; i++) b[i] = v >> (8 * i); }
static uint32_t checksum(const uint8_t *b) { uint32_t h = 2166136261u; for (int i = 0; i < 20; i++) h = (h ^ b[i]) * 16777619u; return h; }

void save_encode(uint8_t s[SAVE_SLOT], const Progress *p, bool finished, uint32_t seq)
{
    memset(s, 0, SAVE_SLOT);
    memcpy(s, "RAC1", 4);
    put32(s + 4, seq);
    // s[10] era il perno, tolto dalla 0.10: resta a zero.
    s[8] = p->unlocked; s[9] = p->materials; s[11] = finished;
    put32(s + 12, p->ram);
    s[16] = language + 1; s[17] = !music_on;
    put32(s + 20, checksum(s));
}
bool save_decode(const uint8_t s[SAVE_SLOT], Progress *p, bool *finished, uint32_t *seq)
{
    if (memcmp(s, "RAC1", 4) || get32(s + 20) != checksum(s) || s[8] >= level_count) return false;
    *p = (Progress){ .unlocked = s[8], .materials = s[9] & 31, .ram = get32(s + 12) & ((1u << level_count) - 1) };
    *finished = s[11]; *seq = get32(s + 4);
    return true;
}
int save_language(const uint8_t s[SAVE_SLOT]) { return s[16] <= LANGUAGES ? s[16] - 1 : -1; }
bool save_music(const uint8_t s[SAVE_SLOT]) { return s[17] != 1; }
int save_pick(const uint8_t f[SAVE_SIZE], Progress *p, bool *finished, uint32_t *seq)
{
    int best = -1;
    for (int i = 0; i < 2; i++) {
        Progress q; bool fin; uint32_t n;
        if (save_decode(f + i * SAVE_SLOT, &q, &fin, &n) && (best < 0 || (int32_t)(n - *seq) > 0)) { best = i; *p = q; *finished = fin; *seq = n; }
    }
    return best;
}

#ifdef __NDS__
#include <fat.h>
#include <nds.h>
#include <nds/arm9/dldi.h>
#include <stdio.h>
static bool ready, exists;
static int last = 1;       // la prossima scrittura va nell'altra copia
static uint32_t sequence;
static uint8_t file[SAVE_SIZE];

static bool read_file(void)
{
    FILE *f = fopen(SAVE_PATH, "rb");
    if (!f) return false;
    bool ok = fread(file, 1, SAVE_SIZE, f) == SAVE_SIZE;
    return fclose(f) == 0 && ok;
}
bool save_open(App *a)
{
    dldiSetMode(DLDI_MODE_ARM9);
    if (!fatInitDefault()) return false;
    exists = read_file();
    if (!exists) memset(file, 0, sizeof file);
    int slot = save_pick(file, &a->best, &a->finished, &sequence);
    if (slot >= 0) { last = slot; music_on = save_music(file + slot * SAVE_SLOT); }
    if (slot >= 0 && save_language(file + slot * SAVE_SLOT) >= 0) language = save_language(file + slot * SAVE_SLOT);
    return ready = true;
}
bool save_write(const App *a)
{
    if (!ready) return false;
    int slot = !last;
    uint8_t *s = file + slot * SAVE_SLOT;
    save_encode(s, &a->best, a->finished, sequence + 1);
    // Se c'è già si riscrive solo una copia: l'altra resta buona anche se si spegne a metà.
    FILE *f = fopen(SAVE_PATH, exists ? "r+b" : "wb");
    if (!f) return ready = false;
    bool ok = exists ? fseek(f, slot * SAVE_SLOT, SEEK_SET) == 0 && fwrite(s, 1, SAVE_SLOT, f) == SAVE_SLOT
                     : fwrite(file, 1, SAVE_SIZE, f) == SAVE_SIZE;
    ok = fclose(f) == 0 && ok;
    if (ok) { last = slot; sequence++; exists = true; }
    return ready = ok;
}
#endif
