#include "hud.h"
#include "lang.h"
#include <stdio.h>
#include <string.h>

#define C15(r, g, b) ((r) | ((g) << 5) | ((b) << 10))
enum { K_BG, K_GRID, K_PANEL, K_SOLID, K_EDGE, K_RUBBER, K_RUBBER_DIM, K_WHITE, K_MUTED, K_DANGER, K_READONLY, K_GREEN, K_GREEN_DIM, K_GOAL, K_DOOR, K_FRAME, K_MATERIAL, K_JAMMED = K_MATERIAL + M_COUNT };
const uint16_t hud_palette[HUD_COLORS] = {
    C15(1, 1, 3), C15(2, 3, 6), C15(2, 2, 5), C15(7, 10, 15), C15(14, 22, 27), C15(31, 12, 22), C15(9, 4, 8), C15(29, 31, 31),
    C15(13, 16, 20), C15(31, 6, 5), C15(9, 5, 14), C15(8, 30, 14), C15(5, 12, 8), C15(31, 31, 16), C15(27, 17, 4), C15(6, 9, 14),
    C15(31, 12, 22), C15(12, 20, 31), C15(20, 21, 23), C15(16, 30, 31), C15(24, 18, 31), C15(20, 4, 6)
};
_Alignas(32) uint8_t hud_pixels[SCREEN_H][SCREEN_W];

enum { MAP_X = 32, MAP_Y = 44, MEM_X = 32, MEM_Y = 112, MEM_W = 192 };

static const char font_chars[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.'/:-!+,?";
static const uint8_t font[][5] = {
    {0x7E,0x11,0x11,0x11,0x7E},{0x7F,0x49,0x49,0x49,0x36},{0x3E,0x41,0x41,0x41,0x22},{0x7F,0x41,0x41,0x22,0x1C},
    {0x7F,0x49,0x49,0x49,0x41},{0x7F,0x09,0x09,0x09,0x01},{0x3E,0x41,0x49,0x49,0x7A},{0x7F,0x08,0x08,0x08,0x7F},
    {0x00,0x41,0x7F,0x41,0x00},{0x20,0x40,0x41,0x3F,0x01},{0x7F,0x08,0x14,0x22,0x41},{0x7F,0x40,0x40,0x40,0x40},
    {0x7F,0x02,0x0C,0x02,0x7F},{0x7F,0x04,0x08,0x10,0x7F},{0x3E,0x41,0x41,0x41,0x3E},{0x7F,0x09,0x09,0x09,0x06},
    {0x3E,0x41,0x51,0x21,0x5E},{0x7F,0x09,0x19,0x29,0x46},{0x46,0x49,0x49,0x49,0x31},{0x01,0x01,0x7F,0x01,0x01},
    {0x3F,0x40,0x40,0x40,0x3F},{0x1F,0x20,0x40,0x20,0x1F},{0x3F,0x40,0x38,0x40,0x3F},{0x63,0x14,0x08,0x14,0x63},
    {0x07,0x08,0x70,0x08,0x07},{0x61,0x51,0x49,0x45,0x43},
    {0x3E,0x51,0x49,0x45,0x3E},{0x00,0x42,0x7F,0x40,0x00},{0x42,0x61,0x51,0x49,0x46},{0x21,0x41,0x45,0x4B,0x31},
    {0x18,0x14,0x12,0x7F,0x10},{0x27,0x45,0x45,0x45,0x39},{0x3C,0x4A,0x49,0x49,0x30},{0x01,0x71,0x09,0x05,0x03},
    {0x36,0x49,0x49,0x49,0x36},{0x06,0x49,0x49,0x29,0x1E},
    {0x00,0x60,0x60,0x00,0x00},{0x00,0x05,0x03,0x00,0x00},{0x20,0x10,0x08,0x04,0x02},{0x00,0x36,0x36,0x00,0x00},
    {0x08,0x08,0x08,0x08,0x08},{0x00,0x00,0x5F,0x00,0x00},{0x08,0x08,0x3E,0x08,0x08},{0x00,0x50,0x30,0x00,0x00},{0x02,0x01,0x51,0x09,0x06}
};

uint8_t hud_glyph(char c, int col)
{
    const char *p = c ? strchr(font_chars, c) : NULL;
    return p ? font[p - font_chars][col] : 0;
}

static void rect(int x, int y, int w, int h, int c)
{
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > SCREEN_W) w = SCREEN_W - x;
    if (y + h > SCREEN_H) h = SCREEN_H - y;
    if (w <= 0) return;
    for (int i = 0; i < h; i++) memset(&hud_pixels[y + i][x], c, w);
}
static void frame(int x, int y, int w, int h, int c)
{
    rect(x, y, w, 1, c); rect(x, y + h - 1, w, 1, c);
    rect(x, y, 1, h, c); rect(x + w - 1, y, 1, h, c);
}
const char *hud_overflow; // ultimo testo uscito dallo schermo, per i test
static void glyphs(int x, int y, const char *s, int scale, int c)
{
    if (x < 0 || x + (int)strlen(s) * 6 * scale - scale > SCREEN_W) hud_overflow = s;
    for (; *s; s++, x += 6 * scale) {
        const char *p = strchr(font_chars, *s);
        if (!p || x < 0 || x + 5 * scale > SCREEN_W) continue;
        const uint8_t *glyph = font[p - font_chars];
        for (int row = 0; row < 7 * scale; row++) {
            uint8_t *d = &hud_pixels[y + row][x];
            int bit = scale == 2 ? row >> 1 : row;
            for (int col = 0; col < 5; col++, d += scale)
                if (glyph[col] >> bit & 1) { d[0] = c; d[scale - 1] = c; }
        }
    }
}
static void text(int x, int y, const char *s, int scale, int c) { glyphs(x, y, tr(s), scale, c); }
static void text_center(int y, const char *s, int scale, int c)
{
    s = tr(s);
    glyphs((SCREEN_W - (int)strlen(s) * 6 * scale + scale) / 2, y, s, scale, c);
}
static void backdrop(int y0, int y1)
{
    static uint8_t row[SCREEN_W];
    if (!row[0]) for (int x = 0; x < SCREEN_W; x++) row[x] = x % 16 ? K_BG : K_GRID;
    for (int y = y0; y < y1; y++) {
        if (y % 16) memcpy(hud_pixels[y], row, SCREEN_W);
        else memset(hud_pixels[y], K_GRID, SCREEN_W);
    }
}

static int last_deaths, last_memory, last_owned, last_material;
static const char *last_title;
static bool menu_shown, cache_dirty;
static int cache_row;

static void header(const Game *g)
{
    char s[32];
    int n = g->deaths > 999 ? 999 : g->deaths, c = n ? K_DANGER : K_MUTED;
    backdrop(8, 36);
    snprintf(s, sizeof s, "%.20s %02d", tr("SETTORE"), (g->progress.sector + 1) % 100);
    glyphs(32, 12, s, 1, K_MUTED);
    text(32, 22, levels[g->progress.sector].name, 2, K_WHITE);
    snprintf(s, sizeof s, "%d", n);
    int x = 224 - (int)strlen(s) * 12 + 2;
    glyphs(x, 18, s, 2, c);
    rect(x - 18, 18, 12, 9, c); rect(x - 16, 27, 8, 4, c); // teschio
    rect(x - 16, 21, 3, 3, K_BG); rect(x - 11, 21, 3, 3, K_BG); rect(x - 13, 28, 1, 3, K_BG); rect(x - 11, 28, 1, 3, K_BG);
}

void hud_init(void)
{
    backdrop(0, SCREEN_H);
    frame(MAP_X - 4, MAP_Y - 4, MEM_W + 8, MAP_H * 2 + 8, K_FRAME);
    last_deaths = last_memory = last_owned = last_material = -1;
    last_title = NULL;
    menu_shown = false;
    cache_dirty = true;
}

static int map_x(const Game *g, int32_t x) { return MAP_X + FX_INT(x) * MEM_W / (g->map_w * TILE); }
static int map_y(int32_t y) { return MAP_Y + FX_INT(y) / 4; }

static uint8_t map_cache[MAP_H][MEM_W];
static void cache_map(const Game *g, int from, int to)
{
    static const uint8_t colors[] = { K_PANEL, K_SOLID, K_DANGER, K_READONLY, K_GREEN_DIM, K_GOAL, K_READONLY, K_FRAME, K_DANGER };
    static uint8_t column_end[MAP_W]; // le divisioni sul DS sono lente: una per colonna, non per cella
    for (int x = 0; x < g->map_w; x++) column_end[x] = (x + 1) * MEM_W / g->map_w;
    for (int y = from; y < to; y++) {
        uint8_t *row = map_cache[y];
        for (int x = 0, px = 0; x < g->map_w; x++) {
            int t = g->map[y][x], c = t >= T_DOOR ? (g->group_on[t - T_DOOR] ? K_PANEL : K_DOOR) : colors[t];
            if (t == T_EMPTY && game_jammed(g, FX(x * TILE + 4), g->material)) c = K_JAMMED;
            if (t == T_CHECKPOINT && g->checkpoint.x >= FX(x * TILE)) c = K_GREEN;
            for (int end = column_end[x]; px < end; px++) row[px] = c != K_JAMMED || (y % 2 == 0 && (px + y) % 4 == 0) ? c : K_PANEL; // puntini
        }
    }
}

static void draw_minimap(const Game *g)
{
    // Quattro righe per frame: in un decimo di secondo la mappa è aggiornata, senza picchi.
    if (cache_dirty) { cache_map(g, 0, MAP_H); cache_dirty = false; cache_row = MAP_H; }
    static Material shown;
    if (g->events & (EV_SWITCH | EV_CHECKPOINT) || g->material != shown) cache_row = 0;
    shown = g->material;
    if (cache_row < MAP_H) { cache_map(g, cache_row, cache_row + 4); cache_row += 4; }
    for (int y = 0; y < MAP_H * 2; y++) memcpy(&hud_pixels[MAP_Y + y][MAP_X], map_cache[y / 2], MEM_W);
    for (int i = 0; i < MAX_BODIES; i++) {
        const Body *b = &g->world.body[i];
        if (b->active) rect(map_x(g, b->pos.x) - 1, map_y(b->pos.y) - 1, 3, 2, K_MATERIAL + b->material);
    }
    int l = MAP_X + g->cam_x * MEM_W / (g->map_w * TILE);
    frame(l, MAP_Y, SCREEN_W * MEM_W / (g->map_w * TILE), MAP_H * 2, K_MUTED);
    for (int i = 0; i < MAX_ENTITIES; i++) {
        const Entity *e = &g->ent[i];
        int x = map_x(g, e->pos.x), y = map_y(e->pos.y);
        if (e->type == E_TURRET && e->state != TURRET_DEAD) rect(x - 2, y - 2, 4, 4, K_DANGER);
        else if (e->type == E_BUTTON) rect(x - 1, y - 2, 4, 2, e->on ? K_GREEN : K_WHITE);
        else if (e->type == E_DISPENSER) rect(x - 2, y - 1, 5, 2, K_WHITE);
        else if (e->type == E_PLATE) rect(x - 1, y - 2, 4, 2, e->on ? K_GREEN : K_DOOR);
        else if ((e->type == E_LIBRARY || e->type == E_RAM || e->type == E_PIN) && !e->on) rect(x - 1, y - 1, 3, 3, K_GOAL);
    }
    rect(map_x(g, g->pos.x) - 1, map_y(g->pos.y) - 2, 3, 4, K_WHITE);
}

static void message(const Game *g, const char **title, const char **sub, int *color)
{
    static const char *const errors[][2] = {
        { "", "" }, { "TROPPE FORME", "SELECT CANCELLA TUTTO" }, { "MEMORIA PIENA", "TOCCA UNA FORMA PER LIBERARLA" },
        { "ZONA PROTETTA", "NON SI DISEGNA NEL VIOLA" }, { "SPAZIO INSUFFICIENTE", "" }, { "TROPPO VICINO", "" }, { "MATERIALE DISTURBATO", "QUI SERVE ALTRO" },
        { "TRATTO TROPPO CORTO", "" }, { "FORMA SENZA PERNO", "IL PERNO REGGE SOLO LE BARRE" }, { "FORMA TROPPO SOTTILE", "" } };
    static const char *const libs[][2] = {
        { "GOMMA", "RIMBALZA E RIFLETTE" }, { "POLIMERO", "LEGGERO, FA DA SCUDO" }, { "METALLO", "PESA E CONDUCE" },
        { "GHIACCIO", "SI SCIOGLIE DA SOLO IN 12 SECONDI" }, { "AEROGEL", "FERMO UN SECONDO, POI SALE" } };
    const Level *lv = &levels[g->progress.sector];
    *title = *sub = "";
    *color = K_WHITE;
    if (g->won) { *title = "SETTORE VIOLATO"; *color = K_GOAL; }
    else if (g->error_timer) { *title = errors[g->error][0]; *sub = errors[g->error][1]; *color = K_RUBBER; }
    else if (g->pickup_timer) {
        *color = K_GOAL;
        if (g->pickup == E_LIBRARY) { *title = libs[g->pickup_arg][0]; *sub = libs[g->pickup_arg][1]; }
        else if (g->pickup == E_PIN) { *title = "PERNO"; *sub = "GIU' LO ATTIVA: LA BARRA RUOTA"; }
        else { *title = "+16 MEMORIA"; *sub = memories[g->progress.sector]; }
    } else if (g->lost_timer || (g->unseen && g->deaths)) { *title = "CONNESSIONE PERSA"; *sub = "FERMO, LE DIFESE NON TI VEDONO"; *color = K_DANGER; }
    else if (g->frames < 300) { *title = lv->hint; *sub = lv->hint2; }
}

void hud_draw(const Game *g)
{
    if (menu_shown) hud_init();
    draw_minimap(g);
    if (g->deaths != last_deaths) { last_deaths = g->deaths; header(g); }
    int material = g->material + (g->pin_tool ? 16 : 0);
    bool busy = false; // al massimo un pannello di testo per frame: niente picchi
    if (g->memory != last_memory || material != last_material) {
        busy = material != last_material;
        int c = K_MATERIAL + g->material;
        if (material != last_material) {
            backdrop(MEM_Y - 6, MEM_Y + 7);
            text(MEM_X, MEM_Y - 3, materials[g->material].name, 1, c);
            if (g->pin_tool) text(MEM_X + 162, MEM_Y - 3, "PERNO", 1, K_GOAL);
        }
        last_memory = g->memory; last_material = material;
        rect(MEM_X, MEM_Y + 8, MEM_W, 10, K_FRAME);
        rect(MEM_X, MEM_Y + 8, g->memory * MEM_W / g->memory_max, 10, c);
        for (int i = 16; i < g->memory_max; i += 16) rect(MEM_X + i * MEM_W / g->memory_max - 1, MEM_Y + 8, 1, 10, K_BG);
    }
    if (g->owned != last_owned) {
        last_owned = g->owned;
        for (int i = 0; i < MAX_OWNED; i++) rect(MEM_X + i * 24, MEM_Y + 23, 23, 5, i < g->owned ? K_WHITE : K_FRAME);
    }
    const char *title, *sub;
    int color;
    message(g, &title, &sub, &color);
    if (title != last_title && !busy) {
        last_title = title;
        backdrop(148, 184);
        text_center(152, title, 2, color);
        text_center(173, sub, 1, K_MUTED);
    }
}

static void map_list(const App *a, const Game *g)
{
    char s[8];
    text(32, 12, "SETTORI RAGGIUNTI", 1, K_MUTED);
    int count = a->best.unlocked + 1, first = a->selected > 4 ? a->selected - 4 : 0;
    if (first > count - 9) first = count - 9;
    if (first < 0) first = 0;
    for (int i = first; i < count && i < first + 9; i++) {
        int y = 28 + (i - first) * 16;
        if (i == a->selected) rect(26, y - 4, 204, 15, K_FRAME);
        snprintf(s, sizeof s, "%02d", (i + 1) % 100);
        glyphs(32, y, s, 1, K_MUTED);
        text(56, y, levels[i].name, 1, K_WHITE);
        if (a->best.ram >> i & 1) glyphs(200, y, "+16", 1, K_GOAL);
        if (a->started && i == g->progress.sector) rect(182, y + 1, 5, 5, K_GREEN);
    }
    bool found = a->best.ram >> a->selected & 1;
    if (memories[a->selected][0]) text_center(178, found ? memories[a->selected] : "QUI C'E' UN RICORDO DA TROVARE", 1, found ? K_GOAL : K_MUTED);
}
static void big_title(int shift, bool finished)
{
    // Ogni tanto due fasce del titolo scivolano di lato, come un segnale disturbato.
    static const char *const words[] = { "REMOTE", "ACCESS" };
    backdrop(32, 116);
    for (int w = 0; w < 2; w++)
        for (int i = 0; i < 6; i++)
            for (int col = 0; col < 5; col++) {
                int bits = hud_glyph(words[w][i], col);
                for (int row = 0; row < 7; row++) {
                    int dx = row == 2 || row == 5 ? shift : 0;
                    if (bits >> row & 1) rect(40 + i * 30 + col * 5 + dx, 34 + w * 43 + row * 5, 5, 5, finished && !w ? K_FRAME : dx ? K_RUBBER : K_WHITE);
                }
            }
}
static void lines(int y, const char *const *t, int n)
{
    for (int i = 0; i < n; i++, y += 16) text_center(y, t[i], 1, K_WHITE);
}
void hud_screen(const App *a, const Game *g)
{
    static int last_key, tick, last_shift;
    int key = (language * 16 + a->state) * 64 + a->selected;
    bool fresh = !menu_shown || key != last_key;
    int t = tick++ % 150, shift = t < 4 ? 6 : t < 7 ? -4 : 0;
    if (a->state <= APP_MENU && (fresh || shift != last_shift)) { if (fresh) backdrop(0, SCREEN_H); big_title(shift, a->finished); }
    last_shift = shift;
    if (!fresh) return;
    menu_shown = true; last_key = key;
    switch (a->state) {
    case APP_SPLASH: case APP_MENU:
        text_center(132, a->no_card && a->state == APP_MENU ? "SALVATAGGIO NON DISPONIBILE" : a->finished ? "CONNESSIONE STABILITA" : a->state == APP_SPLASH ? "CONNESSIONE IN CORSO..." : "TRENTA FIREWALL", 1, K_MUTED);
        return;
    case APP_HELP: {
        static const char *const rows[][2] = {
            { "CROCE", "MUOVITI E SALTA" }, { "PENNINO", "TRACCIA UNA FORMA" }, { "TOCCO", "CANCELLA UNA FORMA" }, { "L / R", "CAMBIA MATERIALE" },
            { "GIU'", "PERNO: LA BARRA RUOTA" }, { "SELECT", "CANCELLA TUTTO" }, { "START", "PAUSA" }, { "X / B", "SALTA" }, { "Y / A", "MUOVITI, PER MANCINI" } };
        backdrop(0, SCREEN_H);
        text(24, 12, "COMANDI", 2, K_WHITE);
        for (int i = 0; i < 9; i++) { text(24, 40 + i * 16, rows[i][0], 1, K_RUBBER); text(84, 40 + i * 16, rows[i][1], 1, K_WHITE); }
        return;
    }
    case APP_MAP: backdrop(0, SCREEN_H); map_list(a, g); return;
    case APP_CARD: {
        char s[32];
        int l = layer_of(a->next.sector);
        backdrop(0, SCREEN_H);
        snprintf(s, sizeof s, "%.20s %d", tr("STRATO"), (l + 1) % 10);
        glyphs((SCREEN_W - (int)strlen(s) * 6 + 1) / 2, 36, s, 1, K_MUTED);
        text_center(48, layers[l].name, 2, K_RUBBER);
        lines(88, layers[l].text, 4);
        return;
    }
    case APP_OPTIONS: backdrop(0, SCREEN_H); text_center(88, "OPZIONI", 2, K_WHITE); return;
    case APP_PAUSE:
        backdrop(0, SCREEN_H);
        text_center(76, "PAUSA", 2, K_WHITE);
        text_center(100, levels[g->progress.sector].name, 1, K_MUTED);
        return;
    case APP_CHOICE: {
        static const char *const t[] = { "LA CELLA DI VERA E' APERTA.", "POTETE USCIRE IN DUE, IN SILENZIO,", "O APRIRE ANCHE TUTTE LE ALTRE.", "SAI COSA SI PROVA, LI' DENTRO.", "MA MERIDIANA VI VEDREBBE." };
        backdrop(0, SCREEN_H); lines(56, t, 5);
        return;
    }
    case APP_ENDING: {
        static const char *const t[2][5] = {
            { "USCITE IN DUE. NESSUNO VI VEDE.", "", "VERA SI FERMA AD ASCOLTARE.", "DA UN'ALTRA CELLA,", "DUE COLPI." },
            { "LE PORTE SI APRONO TUTTE.", "MIGLIAIA DI VOCI, INSIEME.", "", "VERA TI TROVA SUBITO.", "ALLORA, DICE. DOV'E' IL MARE?" } };
        backdrop(0, SCREEN_H); lines(56, t[a->ending], 5);
        return;
    }
    case APP_CONFIRM: {
        static const char *const t[] = { "HAI GIA' UNA PARTITA.", "RICOMINCIARE DALL'INIZIO", "CANCELLA PROGRESSI E RICORDI." };
        backdrop(0, SCREEN_H);
        text_center(52, "SICURO?", 2, K_RUBBER); lines(84, t, 3);
        return;
    }
    case APP_PLAY: return;
    }
}
