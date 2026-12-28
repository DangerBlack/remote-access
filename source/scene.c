// Schermo di gioco: poligoni 2D disegnati con l'hardware 3D.
#include "scene.h"
#include "lang.h"
#include "hud.h"
#include "voices.h"
#include <string.h>
#include <gl2d.h>
#include <nds.h>

#define C_SOLID  RGB15(4, 6, 10)
#define C_EDGE   RGB15(14, 22, 27)
#define C_RUBBER RGB15(31, 12, 22)
#define C_JAMMED RGB15(24, 5, 7)
#define C_NODRAW RGB15(13, 7, 20)
#define C_PLAYER RGB15(29, 31, 31)
#define C_DANGER RGB15(31, 6, 5)
#define C_SHOT   RGB15(31, 28, 10)

enum { MAX_PARTICLES = 48, TRAIL = 6 };
typedef struct { Vec pos, vel; int life; u16 color; } Particle;
static Particle particles[MAX_PARTICLES];
static Vec trail[TRAIL], last_pos, last_bullet;
static int next_particle, tick, shake, cam;
static const u16 colors[M_COUNT] = { RGB15(31, 12, 22), RGB15(12, 20, 31), RGB15(20, 21, 23), RGB15(16, 30, 31), RGB15(24, 18, 31) };
static u32 seed = 1;

static int rnd(int n) { seed = seed * 1664525 + 1013904223; return (seed >> 16) % n; }
static void burst(Vec at, int n, int speed, u16 color)
{
    while (n--) {
        particles[next_particle] = (Particle){ at, { (rnd(2001) - 1000) * speed * 4, (rnd(2001) - 1000) * speed * 4 }, 14 + rnd(14), color };
        next_particle = (next_particle + 1) % MAX_PARTICLES;
    }
}

void scene_update(const Game *g)
{
    tick++;
    if (shake) shake--;
    u32 e = g->events;
    Vec feet = { g->pos.x, g->pos.y + FX(8) };
    if (e & EV_BOUNCE) burst(feet, 8, 1, C_RUBBER);
    if (e & EV_JUMP) burst(feet, 3, 1, C_EDGE);
    if (e & EV_SHOOT) { for (int i = 0; i < MAX_ENTITIES; i++) if (g->ent[i].type == E_TURRET && g->ent[i].state == TURRET_COOLDOWN && g->ent[i].timer == 90) burst(g->ent[i].pos, 5, 1, C_SHOT); };
    if (e & EV_REFLECT) burst(last_bullet, 10, 2, C_PLAYER);
    if (e & EV_DEATH) { burst(last_pos, 24, 2, C_PLAYER); shake = 10; }
    if (e & EV_TURRET_DEAD) {
        for (int i = 0; i < MAX_ENTITIES; i++) if (g->ent[i].type == E_TURRET && g->ent[i].state == TURRET_DEAD && g->ent[i].timer) burst(g->ent[i].pos, 32, 3, C_DANGER);
        shake = 16;
    }
    if (e & EV_PICKUP) burst(g->pos, 24, 2, RGB15(31, 31, 16));
    if (e & EV_BUILD) shake = shake ? shake : 2;
    if (e & EV_CHECKPOINT) burst(g->pos, 12, 1, RGB15(8, 30, 14));
    for (int i = 0; i < MAX_PARTICLES; i++) {
        Particle *p = &particles[i];
        if (!p->life) continue;
        p->life--;
        p->pos.x += p->vel.x; p->pos.y += p->vel.y;
        p->vel.y += FX(0.08);
    }
    if (e & EV_DEATH) for (int i = 0; i < TRAIL; i++) trail[i] = g->pos;
    if (tick % 3 == 0) {
        for (int i = TRAIL - 1; i; i--) trail[i] = trail[i - 1];
        trail[0] = g->pos;
    }
    last_pos = g->pos;
    for (int i = 0; i < MAX_BULLETS; i++) if (g->bullets[i].active) last_bullet = g->bullets[i].pos;
}

static void alpha(int a, int id) { glPolyFmt(POLY_ALPHA(a) | POLY_CULL_NONE | POLY_ID(id)); }
static void box(int x, int y, int w, int h, int c) { glBoxFilled(x, y, x + w - 1, y + h - 1, c); }

static void segment(Vec a, Vec b, Vec dir, int half, int color)
{
    int nx = FX_INT(-dir.y * half + FX(0.5)), ny = FX_INT(dir.x * half + FX(0.5));
    int ax = FX_INT(a.x) - cam, ay = FX_INT(a.y), bx = FX_INT(b.x) - cam, by = FX_INT(b.y);
    glTriangleFilled(ax + nx, ay + ny, bx + nx, by + ny, bx - nx, by - ny, color);
    glTriangleFilled(ax + nx, ay + ny, bx - nx, by - ny, ax - nx, ay - ny, color);
}

static void draw_background(void)
{
    // Due griglie che scorrono a velocità diverse danno profondità.
    alpha(31, 1);
    for (int x = -(cam / 4) % 32; x < SCREEN_W; x += 32) if (x >= 0) box(x, 0, 1, SCREEN_H, RGB15(2, 3, 6));
    for (int y = 16; y < SCREEN_H; y += 32) box(0, y, SCREEN_W, 1, RGB15(2, 3, 6));
    for (int i = 0; i < 7; i++) {
        int x = (i * 83 - cam / 2) % 336;
        if (x < -40) x += 336;
        int h = 24 + i * 37 % 60;
        box(x, 40 + i * 53 % 70, 14 + i * 11 % 20, h, RGB15(2, 3, 5));
    }
}

// Dove il materiale scelto non funziona: puntini rossi. Nel viola no: lì non si disegna comunque.
static void draw_jams(const Game *g)
{
    for (int ty = TOOLBAR_H / TILE + 1; ty < MAP_H; ty++)
        for (int tx = (cam / TILE & ~1) + (ty & 1); tx * TILE < cam + SCREEN_W; tx += 2) {
            if (tx < 0 || tx >= g->map_w || g->map[ty][tx] != T_EMPTY) continue;
            if (game_jammed(g, FX(tx * TILE + 4), g->material)) box(tx * TILE + 4 - cam, ty * TILE + 4, 1, 1, C_JAMMED);
        }
}
static void draw_map(const Game *g)
{
    static const u16 door_colors[MAX_GROUPS] = { RGB15(27, 17, 4), RGB15(8, 20, 28), RGB15(26, 8, 8), RGB15(10, 24, 10), RGB15(20, 10, 26), RGB15(24, 24, 24), RGB15(27, 17, 4), RGB15(8, 20, 28), RGB15(26, 8, 8), RGB15(10, 24, 10) };
    int x0 = cam / TILE, x1 = x0 + SCREEN_W / TILE;
    if (x0 < 0) x0 = 0;
    if (x1 >= g->map_w) x1 = g->map_w - 1;
    for (int y = 0; y < MAP_H; y++)
        for (int x = x0; x <= x1;) {
            int t = g->map[y][x], start = x;
            while (x <= x1 && g->map[y][x] == t) x++;
            int sx = start * TILE - cam, w = (x - start) * TILE, sy = y * TILE;
            bool first = y == 0 || g->map[y - 1][start] != t;
            switch (t) {
            case T_SOLID: box(sx, sy, w, 8, C_SOLID); break;
            case T_EMPTY: break;
            case T_READONLY: if ((y * TILE + tick / 4) % 16 < 8) box(sx, sy, w, 1, C_NODRAW); break; // righe viola: non si disegna
            case T_FIELD: box(sx + ((y + tick / 8) & 3) * 2, sy, 1, 8, RGB15(20, 24, 31)); box(sx + w - 1 - ((y + tick / 8) & 3) * 2, sy, 1, 8, RGB15(10, 14, 24)); break;
            case T_GRATE: for (int i = 0; i < w; i += 4) box(sx + i, sy, 1, 8, RGB15(12, 15, 18)); box(sx, sy + 3, w, 1, RGB15(12, 15, 18)); break;
            case T_SCAN: box(sx + w / 2 - 1, sy, 2, 8, (y + tick / 3) % 6 < 2 ? RGB15(31, 20, 8) : RGB15(17, 7, 2)); break;
            default:
                if (t < T_DOOR || g->group_on[t - T_DOOR]) break;
                box(sx + 3 + ((y + tick / 4) & 1) * 2, sy, w - 8, 8, (y + tick / 6) % 4 ? door_colors[t - T_DOOR] : RGB15(31, 29, 20));
                break;
            case T_CHECKPOINT: {
                bool on = g->checkpoint.x >= FX(start * TILE);
                if (y > 7 || on) box(sx + 3, sy, 2, 8, on ? RGB15(8, 30, 14) : RGB15(5, 12, 8));
                break;
            }
            case T_GOAL:
                box(sx, sy, w, 8, (y + tick / 8) % 3 ? RGB15(8, 18, 22) : RGB15(22, 30, 31));
                box(sx, sy, 2, 8, RGB15(31, 31, 16)); box(sx + w - 2, sy, 2, 8, RGB15(31, 31, 16));
                break;
            case T_HAZARD:
                box(sx, sy, w, 8, RGB15(14, 2, 5));
                if (first) // punte che pulsano come un segnale disturbato
                    for (int i = 0; i < w; i += 8) {
                        int h = 5 + ((i / 8 + start) * 7 + tick / 6) % 5;
                        glTriangleFilled(sx + i, sy + 1, sx + i + 4, sy - h, sx + i + 8, sy + 1, C_DANGER);
                    }
                break;
            }
        }
    // Bordi luminosi: sopra e ai lati dei blocchi
    for (int y = 1; y < MAP_H; y++)
        for (int x = x0; x <= x1;) {
            int start = x;
            while (x <= x1 && g->map[y][x] == T_SOLID && g->map[y - 1][x] != T_SOLID) x++;
            if (x == start) { x++; continue; }
            box(start * TILE - cam, y * TILE, (x - start) * TILE, 1, C_EDGE);
        }
    for (int x = x0; x < x1; x++)
        for (int y = 0; y < MAP_H;) {
            int start = y;
            while (y < MAP_H && (g->map[y][x] == T_SOLID) != (g->map[y][x + 1] == T_SOLID)) y++;
            if (y == start) { y++; continue; }
            box((x + 1) * TILE - cam, start * TILE, 1, (y - start) * TILE, RGB15(8, 13, 18));
        }
}

static void quad(const Vec v[4], int color)
{
    int x[4], y[4];
    for (int i = 0; i < 4; i++) { x[i] = FX_INT(v[i].x) - cam; y[i] = FX_INT(v[i].y); }
    glTriangleFilled(x[0], y[0], x[1], y[1], x[2], y[2], color);
    glTriangleFilled(x[0], y[0], x[2], y[2], x[3], y[3], color);
}
static void shape(const Body *b, int32_t grow, int color)
{
    if (b->sides) {
        Vec v[MAX_SIDES];
        int n = body_outline(b, v), x[MAX_SIDES], y[MAX_SIDES];
        if (b->hh + grow < FX(1)) return;
        int32_t k = (int32_t)((int64_t)(b->hh + grow) * FX(1) / b->hh);
        for (int i = 0; i < n; i++) { x[i] = FX_INT(b->pos.x + fxmul(v[i].x - b->pos.x, k)) - cam; y[i] = FX_INT(b->pos.y + fxmul(v[i].y - b->pos.y, k)); }
        for (int i = 1; i + 1 < n; i++) glTriangleFilled(x[0], y[0], x[i], y[i], x[i + 1], y[i + 1], color);
        return;
    }
    Body t = *b;
    t.hw += grow; t.hh += grow;
    if (t.hw < FX(1) || t.hh < FX(1)) return;
    if (!b->circle) { Vec v[MAX_SIDES]; body_outline(&t, v); quad(v, color); return; }
    static const s16 ring[13][2] = { { 4096, 0 }, { 3547, 2048 }, { 2048, 3547 }, { 0, 4096 }, { -2048, 3547 }, { -3547, 2048 }, { -4096, 0 }, { -3547, -2048 }, { -2048, -3547 }, { 0, -4096 }, { 2048, -3547 }, { 3547, -2048 }, { 4096, 0 } };
    int x = FX_INT(b->pos.x) - cam, y = FX_INT(b->pos.y);
    for (int i = 0; i < 12; i++)
        glTriangleFilled(x, y, x + FX_INT(fxmul(ring[i][0], t.hw)), y + FX_INT(fxmul(ring[i][1], t.hw)), x + FX_INT(fxmul(ring[i + 1][0], t.hw)), y + FX_INT(fxmul(ring[i + 1][1], t.hw)), color);
}
static u16 dim(u16 c, int n) { return RGB15((c & 31) * n / 8, (c >> 5 & 31) * n / 8, (c >> 10 & 31) * n / 8); }

static void draw_bodies(const Game *g)
{
    for (int i = 0; i < MAX_BODIES; i++) {
        const Body *b = &g->world.body[i];
        int x = FX_INT(b->pos.x) - cam;
        if (!b->active || x < -80 || x > SCREEN_W + 80) continue;
        u16 c = b->flash ? C_PLAYER : colors[b->material];
        if (b->material == M_ICE && b->owned && b->timer < 180 && b->timer / 8 & 1) c = dim(c, 4); // sta per sciogliersi
        bool anchored = !b->inv_m && !b->inv_i, clear = b->material == M_ICE || b->material == M_AEROGEL;
        if (anchored) { alpha(9, 20 + i); shape(b, b->flash ? FX(6) : FX(3), colors[b->material]); alpha(31, 2); shape(b, 0, c); }
        else {
            alpha(clear ? 18 : 31, 20 + i);
            shape(b, 0, c);
            if (b->hh > FX(4)) shape(b, -FX(2), dim(c, b->owned && b->hp ? 2 + b->hp : clear ? 5 : 4)); // il bordo resta chiaro
        }
        if (b->material == M_ICE && b->owned) { // il nucleo chiaro si consuma: quanto resta prima che si sciolga
            int32_t core = b->hh < b->hw ? b->hh : b->hw;
            alpha(26, 20 + i); shape(b, -(FX(2) + (int32_t)((int64_t)core * (ICE_FRAMES - b->timer) / ICE_FRAMES)), C_PLAYER);
        }
        alpha(31, 2);
        Vec v[MAX_SIDES];
        body_outline(b, v);
        if (anchored || b->pinned) {
            if (b->pinned) { int y = FX_INT(b->pos.y); box(x - 3, y - 3, 6, 6, C_PLAYER); box(x - 1, y - 1, 2, 2, C_SOLID); }
            else for (int k = 0; k < 3; k += 2) box(FX_INT(v[k].x) - cam - 2, FX_INT(v[k].y) - 2, 4, 4, C_PLAYER);
        } else if (b->circle) { // un raggio rende visibile la rotazione
            Vec tip = { b->pos.x + fxmul(b->c >> 8, b->hw), b->pos.y + fxmul(b->s >> 8, b->hw) };
            glLine(x, FX_INT(b->pos.y), FX_INT(tip.x) - cam, FX_INT(tip.y), c);
        } else if (b->material == M_METAL && b->hh > FX(5))
            glLine(FX_INT(v[0].x) - cam, FX_INT(v[0].y), FX_INT(v[2].x) - cam, FX_INT(v[2].y), c);
    }
    if (!g->drawing || g->strokes < 2) return;
    Body plan;
    BuildError err = game_plan(g, &plan);
    alpha(31, 2);
    for (int i = 1; i < g->strokes; i++) glLine(FX_INT(g->stroke[i - 1].x) - cam, FX_INT(g->stroke[i - 1].y), FX_INT(g->stroke[i].x) - cam, FX_INT(g->stroke[i].y), err ? RGB15(20, 5, 5) : RGB15(14, 16, 20));
    if (!err) { alpha(12, 50); shape(&plan, 0, colors[g->material]); }
}

static void draw_turret(const Game *g, const Entity *e)
{
    int x = FX_INT(e->pos.x) - cam, y = FX_INT(e->pos.y);
    if (x < -200 || x > SCREEN_W + 200) return;
    bool dead = e->state == TURRET_DEAD, aiming = e->state == TURRET_AIM;
    bool locked = aiming && e->timer <= 12;
    if (aiming) {
        int px = FX_INT(g->pos.x) - cam, py = FX_INT(g->pos.y);
        if (locked) { px = x + FX_INT(e->aim.x * 170); py = y + FX_INT(e->aim.y * 170); }
        glLine(x, y, px, py, locked ? C_SHOT : RGB15(20, 4, 4));
    }
    if (!dead) {
        Vec tip = { e->pos.x + e->aim.x * 14, e->pos.y + e->aim.y * 14 };
        segment(e->pos, tip, e->aim, 3, RGB15(19, 8, 9));
    }
    // corpo ottagonale
    int body = dead ? RGB15(5, 5, 6) : RGB15(13, 4, 6), rim = dead ? RGB15(8, 8, 9) : RGB15(22, 7, 8);
    box(x - 5, y - 9, 10, 18, rim); box(x - 9, y - 5, 18, 10, rim); box(x - 7, y - 7, 14, 14, body);
    if (!e->dir) { box(x - 10, y - 12, 20, 4, RGB15(16, 17, 19)); box(x - 6, y - 14, 12, 2, RGB15(16, 17, 19)); } // corazza
    if (!dead) {
        // L'occhio cresce mentre mira: il tempo rimasto si legge a colpo d'occhio.
        int r = aiming ? 2 + (AIM_FRAMES - e->timer) * 4 / AIM_FRAMES : 2;
        box(x - r, y - r, r * 2, r * 2, locked ? C_SHOT : C_DANGER);
    }
}

static void draw_voice(const Game *g) // la frase compare lettera per lettera, sopra la torretta o sotto se non c'è posto
{
    int entity, age;
    const char *s = voice_line(&entity, &age);
    if (!s) return;
    s = tr(s);
    const Entity *e = &g->ent[entity];
    int n = strlen(s), w = n * 6 - 1, x = FX_INT(e->pos.x) - cam, y = FX_INT(e->pos.y) - 28;
    if (x < -8 || x > SCREEN_W + 8) return;
    if (y < 20) y += 42;
    x -= w / 2;
    if (x > SCREEN_W - w - 4) x = SCREEN_W - w - 4;
    if (x < 4) x = 4;
    int shown = age / 2 < n ? age / 2 : n;
    alpha(20, 52); box(x - 3, y - 3, w + 6, 13, RGB15(2, 2, 4));
    alpha(31, 2);
    for (int i = 0; i < shown; i++) for (int col = 0; col < 5; col++) {
        int bits = hud_glyph(s[i], col);
        for (int row = 0; row < 7; row++) {
            if (!(bits >> row & 1)) continue;
            int h = 1; while (row + h < 7 && bits >> (row + h) & 1) h++;
            box(x + i * 6 + col, y + row, 1, h, RGB15(31, 22, 20));
            row += h;
        }
    }
}

static void draw_entities(const Game *g)
{
    alpha(31, 2);
    for (int i = 0; i < MAX_ENTITIES; i++) {
        const Entity *e = &g->ent[i];
        int x = FX_INT(e->pos.x) - cam, y = FX_INT(e->pos.y), x2 = FX_INT(e->pos2.x) - cam, y2 = FX_INT(e->pos2.y);
        if (!e->type || (x < -300 && x2 < -300) || (x > 556 && x2 > 556)) continue;
        switch (e->type) {
        case E_TURRET: draw_turret(g, e); break;
        case E_LASER:
            if (e->on) {
                int l = x < x2 ? x : x2, t = y < y2 ? y : y2, w = x < x2 ? x2 - x : x - x2, h = y < y2 ? y2 - y : y - y2;
                alpha(10, 51); box(l - 2, t - 2, w + 4, h + 4, C_DANGER); alpha(31, 2);
                box(l, t, w + 1, h + 1, tick & 2 ? RGB15(31, 22, 20) : C_DANGER);
                box(x2 - 2, y2 - 2, 4, 4, C_SHOT);
            }
            box(x - 5, y - 5, 10, 10, RGB15(13, 4, 6)); box(x - 2, y - 2, 4, 4, e->on ? C_DANGER : RGB15(7, 7, 8));
            break;
        case E_PLATE: { // tacche: quanto peso serve
            int w = e->w * TILE, heavy = e->need > V16(2);
            u16 c = e->on ? RGB15(8, 30, 14) : heavy ? C_DANGER : RGB15(27, 17, 4);
            box(x - 4, y - (e->on ? 5 : 7), w, e->on ? 1 : 3, c);
            int fill = e->load >= e->need ? w : (int)((int64_t)w * e->load / e->need);
            box(x - 4, y + 4, w, 2, RGB15(8, 11, 16)); if (fill > 0) box(x - 4, y + 4, fill, 2, c); // peso presente
            for (int k = 0; k <= heavy; k++) box(x - 4 + w / 2 - 2 + k * 5 - heavy * 2, y - 1, 3, 3, c);
            break;
        }
        case E_TERMINALS: {
            u16 c = e->on ? RGB15(8, 30, 14) : C_SHOT;
            box(x - 4, y - 3, 8, 7, C_SOLID); box(x - 3, y - 2, 6, 5, c); box(x2 - 4, y2 - 3, 8, 7, C_SOLID); box(x2 - 3, y2 - 2, 6, 5, c);
            if (e->on && tick & 4) glLine(x, y - 4, x2, y2 - 4 - (tick & 3), C_PLAYER);
            break;
        }
        case E_BUTTON: { // rotondo e bianco: lo premi tu, non un peso
            int w = e->w * TILE, left = e->dir ? w * e->timer / (e->dir * 30) : 0;
            u16 c = e->on ? RGB15(8, 30, 14) : C_PLAYER;
            box(x - 4, y - 5, w, 1, RGB15(14, 16, 20)); box(x - 2, y - (e->on ? 6 : 9), w - 4, e->on ? 1 : 4, c);
            if (left > w) left = w;
            if (left > 0) box(x - 4, y + 3, left, 3, C_SHOT);
            break;
        }
        case E_DISPENSER:
            box(x - e->w / 2 - 4, y - 4, e->w + 8, 7, C_SOLID); box(x - e->w / 2 - 4, y + 3, e->w + 8, 2, e->timer ? C_SHOT : colors[e->dir]);
            box(x - e->w / 2 - 4, y + 5, 3, 5, C_SOLID); box(x + e->w / 2 + 1, y + 5, 3, 5, C_SOLID);
            break;
        case E_FAN: {
            int l = x - 4, r = x2 + 4, t = y - 4, h = y2 + 4 - t;
            if (!e->dir) box(l, y2 + 2, r - l, 2, e->on ? C_EDGE : RGB15(7, 8, 11));
            if (!e->on) break;
            alpha(9, 53);
            if (e->dir) { // vento laterale: scie orizzontali
                int w = r - l;
                for (int k = 0; k * 8 < h - 4; k++) for (int j = 0; j < w; j += 64) { int o = (k * 29 + j + tick * 3) % w; if (e->dir == 2) o = w - 1 - o; box(l + o, t + 4 + k * 8, 12, 1, C_EDGE); }
                alpha(31, 2);
                break;
            }
            for (int k = 0; k * 7 < r - l - 3; k++) for (int j = 0; j < 3; j++) { int o = (k * 37 + j * h / 3 + h * 8 - tick * 2 % h) % h; box(l + 3 + k * 7, t + o, 1, o + 12 > h ? h - o : 12, C_EDGE); }
            alpha(31, 2);
            break;
        }
        case E_RECEIVER: box(x - 5, y - 5, 10, 10, RGB15(8, 10, 14)); box(x - 3, y - 3, 6, 6, e->on ? RGB15(8, 30, 14) : RGB15(14, 6, 6)); break;
        default:
            if (e->on) break;
            y += (tick / 12) & 2;
            u16 c = e->type == E_LIBRARY ? colors[e->dir] : RGB15(31, 31, 16);
            alpha(10, 52); box(x - 9, y - 9, 18, 18, c); alpha(31, 2);
            box(x - 5, y - 5, 10, 10, c); box(x - 2, y - 2, 4, 4, C_SOLID);
        }
    }
}

static void draw_toolbar(const Game *g)
{
    alpha(31, 5);
    for (int i = 0; i < M_COUNT; i++) {
        int x = i * 28 + 1;
        bool open = g->progress.materials >> i & 1, on = (int)g->material == i;
        if (!open) { box(x + 11, 6, 4, 2, RGB15(8, 11, 16)); continue; }
        if (on) box(x, 0, 26, 15, C_PLAYER);
        box(x + 1, 1, 24, 13, RGB15(3, 4, 7));
        box(x + 5, 4, 16, 7, colors[i]); box(x + 5, 4, 16, 1, C_PLAYER);
        if (!game_usable(g, i)) box(x + 3, 6, 20, 3, C_DANGER);
    }
    bool loose = false;
    for (int i = 0; i < MAX_BODIES; i++) loose |= game_loose_body(g, i);
    if (g->owned || loose) { // cancella tutto
        box(229, 1, 24, 13, RGB15(12, 4, 6));
        for (int k = 0; k < 2; k++) { glLine(237 + k, 4, 244 + k, 11, C_PLAYER); glLine(244 + k, 4, 237 + k, 11, C_PLAYER); }
    }
}

static void draw_player(const Game *g)
{
    int x = FX_INT(g->pos.x) - cam, y = FX_INT(g->pos.y);
    bool moving = g->vel.x > FX(0.3) || g->vel.x < -FX(0.3);
    if (!g->on_ground)
        for (int i = TRAIL - 1; i > 0; i--) {
            alpha(3 + (TRAIL - i) * 2, 10 + i);
            box(FX_INT(trail[i].x) - cam - 3, FX_INT(trail[i].y) - 5, 6, 10, C_EDGE);
        }
    alpha(31, 4);
    // Si schiaccia sul rimbalzo e si allunga in velocità; la collisione non cambia.
    if (g->unseen) alpha(tick / 8 & 1 ? 12 : 22, 4); // non ancora visibile alle difese
    int w = 10, h = 12;
    if (g->squash > 6) { w = 14; h = 8; }
    else if (!g->on_ground && (g->vel.y < -FX(2.5) || g->vel.y > FX(3))) { w = 8; h = 14; }
    int bottom = y + 5, step = moving && g->on_ground ? (tick / 4) & 1 : 0;
    box(x - 4, bottom, 3, g->on_ground ? 3 - step : 2, C_EDGE);
    box(x + 1, bottom, 3, g->on_ground ? 2 + step : 3, C_EDGE);
    box(x - w / 2, bottom - h, w, h, C_PLAYER);
    int vx = g->facing_left ? x - w / 2 : x + w / 2 - 6;
    box(vx, bottom - h + 3, 6, 3, tick % 180 < 6 ? C_EDGE : RGB15(2, 14, 20));
    box(vx + (g->facing_left ? 1 : 3), bottom - h + 3, 2, 1, RGB15(12, 31, 31));
}

void scene_draw(const Game *g)
{
    cam = g->cam_x + (shake ? (shake & 2) - 1 : 0) * (shake > 6 ? 3 : 1);
    glBegin2D();
    draw_background();
    draw_jams(g);
    draw_map(g);
    draw_entities(g);
    draw_bodies(g);
    alpha(31, 2);
    for (int i = 0; i < MAX_BULLETS; i++) {
        const Bullet *u = &g->bullets[i];
        if (!u->active) continue;
        int x = FX_INT(u->pos.x) - cam, y = FX_INT(u->pos.y);
        glLine(x, y, x - FX_INT(u->vel.x * 5), y - FX_INT(u->vel.y * 5), u->reflected ? C_RUBBER : RGB15(20, 14, 4));
        box(x - 3, y - 3, 6, 6, u->reflected ? C_RUBBER : C_SHOT);
        box(x - 1, y - 1, 2, 2, C_PLAYER);
    }
    draw_player(g);
    for (int i = 0; i < MAX_PARTICLES; i++) {
        const Particle *p = &particles[i];
        int x = FX_INT(p->pos.x) - cam, y = FX_INT(p->pos.y);
        if (p->life && x >= 0 && x < SCREEN_W && y >= 0 && y < SCREEN_H) box(x, y, p->life > 10 ? 2 : 1, p->life > 10 ? 2 : 1, p->color);
    }
    draw_voice(g);
    draw_toolbar(g);
    glEnd2D();
}

static void label(int x, int y, const char *s, int c) // ingrandito due volte, a strisce verticali
{
    for (; *s; s++, x += 12)
        for (int col = 0; col < 5; col++) {
            int bits = hud_glyph(*s, col);
            for (int row = 0; row < 7; row++) {
                int from = row;
                while (row < 7 && bits >> row & 1) row++;
                if (row > from) box(x + col * 2, y + from * 2, 2, (row - from) * 2, c);
            }
        }
}
void scene_screen(const App *a, const Game *g)
{
    static int t;
    t++;
    cam = 0;
    glBegin2D();
    draw_background();
    // Cinque firewall concentrici: quelli violati hanno una breccia, il punto rosa corre lungo il prossimo.
    int now = a->state == APP_CARD ? layer_of(a->next.sector) : a->state == APP_PAUSE ? layer_of(g->progress.sector) : a->state == APP_ENDING ? LAYERS : t / 150 % LAYERS;
    for (int i = 0; i < LAYERS; i++) {
        int w = 122 - i * 22, h = 90 - i * 16, x0 = 128 - w, x1 = 127 + w, y0 = 96 - h, y1 = 95 + h, thick = i == now ? 2 : 1;
        int c = i < now ? RGB15(12, 5, 11) : i == now ? RGB15(14, 22, 27) : RGB15(5, 8, 13);
        box(x0, y0, 2 * w, thick, c); box(x0, y1 - thick + 1, 2 * w, thick, c);
        int gap = i < now ? 14 : 0, side = i & 1;
        for (int k = 0; k < 2; k++) {
            int x = k ? x1 - thick + 1 : x0;
            if (k == side && gap) { box(x, y0, thick, h - gap, c); box(x, 96 + gap, thick, h - gap, c); }
            else box(x, y0, thick, 2 * h, c);
        }
        if (i != now) continue;
        int p = t * 3 % (4 * (w + h)), x, y;
        if (p < 2 * w) { x = x0 + p; y = y0; }
        else if ((p -= 2 * w) < 2 * h) { x = x1; y = y0 + p; }
        else if ((p -= 2 * h) < 2 * w) { x = x1 - p; y = y1; }
        else { x = x0; y = y1 - (p - 2 * w); }
        box(x - 3, y - 3, 6, 6, C_RUBBER); box(x - 1, y - 1, 2, 2, C_PLAYER);
    }
    const char *l[5];
    int n = app_buttons(a, l);
    for (int i = 0; i < n; i++) {
        int y = app_button_y(n, i);
        bool on = i == a->focus;
        box(BUTTON_X, y, BUTTON_W, BUTTON_H, on ? C_RUBBER : RGB15(7, 10, 15));
        box(BUTTON_X + 1, y + 1, BUTTON_W - 2, BUTTON_H - 2, on ? RGB15(9, 4, 8) : RGB15(2, 3, 6));
        const char *name = tr(l[i]);
        label(128 - (int)strlen(name) * 6 + 1, y + 5, name, on ? C_PLAYER : RGB15(18, 22, 25));
    }
    glEnd2D();
}
