// Le moltiplicazioni a 64 bit in Thumb diventano chiamate di funzione: qui serve ARM.
#if defined(__arm__)
#pragma GCC target("arm")
#pragma GCC optimize("O2")
#endif
#include "game.h"
#include <string.h>

#define GRAVITY    FX(0.18)
#define MAX_FALL   FX(5.0)
#define RUN_SPEED  FX(1.6)
#define RUN_ACCEL  FX(0.22)
#define AIR_ACCEL  FX(0.12)
#define JUMP_SPEED FX(3.3)
#define BOUNCE_MAX FX(6.0)
#define HALF_W     FX(5)
#define HALF_H     FX(8)
#define BODY_R     FX(5)
#define BULLET_R   FX(2)
#define BULLET_V   FX(2.5)
#define SIGHT      FX(170)
#define TURRET_R   FX(10)

const MaterialInfo materials[M_COUNT] = {
    { "GOMMA",    FX(0.7),  FX(0.7),  FX(0.8), FX(1.0), 0 },
    { "POLIMERO", FX(0.4),  FX(0.5),  0,       FX(0.75), 3 },
    { "METALLO",  FX(3.0),  FX(0.5),  0,       FX(1.5), 0 },
    { "GHIACCIO", FX(0.8),  FX(0.02), 0,       FX(0.75), 0 },
    { "AEROGEL",  FX(0.12), FX(0.6),  0,       FX(1.5), 1 },
};

static Vec sub(Vec a, Vec b) { return (Vec){ a.x - b.x, a.y - b.y }; }
static int32_t absx(int32_t v) { return v < 0 ? -v : v; }
static int64_t len2(Vec v) { return (int64_t)v.x * v.x + (int64_t)v.y * v.y; }
static int32_t approach(int32_t v, int32_t target, int32_t step)
{
    if (v < target) return v + step > target ? target : v + step;
    return v - step < target ? target : v - step;
}

static int tile_at(const Game *g, int tx, int ty)
{
    if (tx < 0 || tx >= g->map_w || ty < 0) return T_SOLID;
    if (ty >= MAP_H) return T_HAZARD;
    return g->map[ty][tx];
}
static int tile_fx(const Game *g, Vec p) { return tile_at(g, FX_INT(p.x) >> 3, FX_INT(p.y) >> 3); }
static bool level_solid(const Game *g, int tx, int ty) { return world_solid(&g->world, tx, ty); }
static bool level_solid_fx(const Game *g, Vec p) { return level_solid(g, FX_INT(p.x) >> 3, FX_INT(p.y) >> 3); }
bool game_tile_solid(const Game *g, int tx, int ty)
{
    int t = tile_at(g, tx, ty);
    return t == T_FIELD || (t != T_GRATE && level_solid(g, tx, ty));
}

static void remove_body(Game *g, Body *b);

void game_cancel_stroke(Game *g) // il pennino va rialzato prima di disegnare ancora
{
    if (g->drawing) { g->drawing = false; g->strokes = -1; }
}

static void respawn(Game *g)
{
    g->pos = g->checkpoint;
    g->vel = (Vec){ 0, 0 };
    g->on_ground = g->jumping = false;
    g->unseen = true;
    g->coyote = g->jump_buffer = 0;
    memset(g->bullets, 0, sizeof g->bullets);
    game_cancel_stroke(g);
    for (int i = 0; i < MAX_BODIES; i++) { // mai rinascere dentro una propria forma
        Body *b = &g->world.body[i];
        Vec n, p;
        for (int s = 1; s >= -1 && b->active && b->owned; s -= 2)
            if (body_hit_circle(b, (Vec){ g->pos.x, g->pos.y + s * (HALF_H - BODY_R) }, BODY_R, &n, &p)) remove_body(g, b);
    }
    for (int i = 0; i < MAX_ENTITIES; i++)
        if (g->ent[i].type == E_TURRET && g->ent[i].state != TURRET_DEAD) g->ent[i].state = TURRET_IDLE;
}

static Body *free_body(Game *g)
{
    for (int i = 0; i < MAX_BODIES; i++) if (!g->world.body[i].active) return &g->world.body[i];
    return NULL;
}
static void set_material(Body *b, int m)
{
    b->material = m; b->hp = materials[m].hp;
    b->friction = materials[m].friction; b->bounce = materials[m].bounce;
    if (m == M_ICE) b->timer = ICE_FRAMES;
    if (m == M_AEROGEL) { b->gravity = 0; b->timer = HOVER_FRAMES; }
}

void game_init(Game *g, Progress progress)
{
    memset(g, 0, sizeof *g);
    const Level *lv = &levels[progress.sector];
    progress.materials |= lv->materials;
    g->progress = progress;
    g->map_w = lv->width;
    g->memory = g->memory_max = MEMORY_BASE + 16 * __builtin_popcount(progress.ram);
    int entities = 0, jams = 0;
    for (const LevelItem *i = lv->items; i->op != OP_END; i++) {
        Vec at = { FX(i->x * TILE), FX(i->y * TILE) };
        switch (i->op) {
        case OP_FILL:
            for (int y = i->y; y <= i->y2; y++)
                for (int x = i->x; x <= i->x2; x++) g->map[y][x] = i->kind + (i->kind == T_DOOR ? i->group : 0);
            break;
        case OP_JAM: g->jams[jams++] = (Jam){ i->x * TILE, (i->x2 + 1) * TILE, i->arg }; break;
        case OP_START: g->checkpoint = (Vec){ at.x + FX(4), at.y - HALF_H }; break;
        case OP_ENTITY: {
            Entity *e = &g->ent[entities++];
            *e = (Entity){ .type = i->kind, .group = i->group, .dir = i->arg, .w = i->x2 ? i->x2 : 2, .need = i->arg * V16(0.25),
                           .pos = { at.x + FX(4), at.y + FX(4) }, 
                           .pos2 = { FX(i->x2 * TILE + 4), FX(i->y2 * TILE + 4) }, .aim = { -FX(1), 0 } };
            if (e->type == E_BUTTON) e->need = V16(0.25);
            if (e->type == E_DISPENSER) { e->dir = i->arg & 7; e->state = i->arg >> 3; e->delay = i->y2 * 6; }
            if (e->type == E_LIBRARY) e->on = progress.materials >> i->arg & 1;
            if (e->type == E_RAM) e->on = progress.ram >> progress.sector & 1;
            break;
        }
        default: { // corpi del livello: x,y = angolo; x2,y2 = dimensioni in pixel
            Body *b = free_body(g);
            Vec c = { at.x + FX(i->x2) / 2, at.y + FX(i->y2) / 2 };
            body_init(b, i->op == OP_BALL, FX(i->x2) / 2, FX(i->y2) / 2, c, materials[i->kind].density);
            set_material(b, i->kind);
            b->timer = 0;
            if (i->op == OP_SEESAW) { b->inv_m = 0; b->pinned = true; }
        }
        }
    }
    for (int i = 0; i < MAX_ENTITIES; i++) {
        int t = g->ent[i].type;
        if (t == E_TURRET || t == E_PLATE || t == E_TERMINALS || t == E_RECEIVER || t == E_BUTTON) g->group_used[g->ent[i].group] = true;
    }
    for (int y = 0; y < MAP_H; y++)
        for (int x = 0; x < MAP_W; x++) {
            int t = x < g->map_w ? g->map[y][x] : T_SOLID;
            g->world.solid[y][x] = t == T_SOLID || t == T_GRATE || t >= T_DOOR;
        }
    while (!(progress.materials >> g->material & 1) && g->material < M_COUNT - 1) g->material++;
    respawn(g);
}

bool game_jammed(const Game *g, int32_t x, int material)
{
    for (int i = 0; i < MAX_JAMS; i++)
        if (FX_INT(x) >= g->jams[i].x0 && FX_INT(x) < g->jams[i].x1 && g->jams[i].mask >> material & 1) return true;
    return false;
}

static void die(Game *g)
{
    g->deaths++;
    g->lost_timer = 90;
    g->events |= EV_DEATH;
    respawn(g);
}

static void remove_body(Game *g, Body *b)
{
    b->active = false;
    if (b->owned) { g->memory += b->cost; g->owned--; g->events |= EV_ERASE; }
}

// ---------------------------------------------------------------- Personaggio

static bool box_solid(const Game *g, int32_t x, int32_t y)
{
    int x0 = FX_INT(x - HALF_W) >> 3, x1 = FX_INT(x + HALF_W - 1) >> 3;
    int y0 = FX_INT(y - HALF_H) >> 3, y1 = FX_INT(y + HALF_H - 1) >> 3;
    for (int ty = y0; ty <= y1; ty++)
        for (int tx = x0; tx <= x1; tx++)
            if (game_tile_solid(g, tx, ty)) return true;
    return false;
}
// Spostamento per asse; ogni passo deve essere minore di un tile.
static bool move_x(Game *g, int32_t d)
{
    if (!d || !box_solid(g, g->pos.x + d, g->pos.y)) { g->pos.x += d; return false; }
    if (box_solid(g, g->pos.x, g->pos.y)) return true; // già incastrato: non peggiorare
    if (d > 0) g->pos.x = FX((FX_INT(g->pos.x + d + HALF_W - 1) >> 3) * TILE) - HALF_W;
    else       g->pos.x = FX(((FX_INT(g->pos.x + d - HALF_W) >> 3) + 1) * TILE) + HALF_W;
    return true;
}
static bool move_y(Game *g, int32_t d)
{
    if (!d || !box_solid(g, g->pos.x, g->pos.y + d)) { g->pos.y += d; return false; }
    if (box_solid(g, g->pos.x, g->pos.y)) return true;
    if (d > 0) g->pos.y = FX((FX_INT(g->pos.y + d + HALF_H - 1) >> 3) * TILE) - HALF_H;
    else       g->pos.y = FX(((FX_INT(g->pos.y + d - HALF_H) >> 3) + 1) * TILE) + HALF_H;
    return true;
}

static void player_bodies(Game *g)
{
    for (int i = 0; i < MAX_BODIES; i++) {
        Body *b = &g->world.body[i];
        if (!b->active) continue;
        for (int s = 1; s >= -1; s -= 2) { // prima i piedi, poi la testa
            Vec n, p, c = { g->pos.x, g->pos.y + s * (HALF_H - BODY_R) };
            int32_t pen = body_hit_circle(b, c, BODY_R, &n, &p);
            if (!pen) continue;
            if (pen > FX(6)) pen = FX(6); // move_x e move_y vogliono passi sotto una casella
            // Un bordo basso si scavalca camminando.
            Vec lo, hi;
            body_bounds(b, &lo, &hi);
            if (s == 1 && g->coyote && b->material != M_RUBBER && absx(n.x) > FX(0.5) && (n.x > 0) != (g->vel.x > 0) && g->vel.x
                && lo.y > g->pos.y + HALF_H - FX(9) && !move_y(g, -FX(1.5))) {
                g->on_ground = true;
                g->vel.y = 0;
                break;
            }
            bool stuck = move_x(g, fxmul(n.x, pen));
            stuck |= move_y(g, fxmul(n.y, pen));
            if (stuck && b->inv_m && !level_solid_fx(g, (Vec){ b->pos.x - fxmul(n.x, pen), b->pos.y - fxmul(n.y, pen) }))
                { b->pos.x -= fxmul(n.x, pen) / 2; b->pos.y -= fxmul(n.y, pen) / 2; }
            Vec bv = body_velocity_at(b, p);
            bv.x >>= 4; bv.y >>= 4;
            int32_t vn = vdot(sub(g->vel, bv), n);
            bool floor = n.y < -FX(0.6);
            if (floor) g->carry = bv.x;
            if (vn >= 0) { if (floor && vn < FX(0.4) && b->material != M_RUBBER) g->on_ground = true; continue; }
            int32_t out = 0;
            if (b->material == M_RUBBER) {
                // Verso l'alto la gomma restituisce più energia, fino a un massimo.
                out = n.y < -FX(0.3) ? fxmul(-vn, FX(0.9)) + FX(1.5) : fxmul(-vn, FX(0.6));
                if (!b->inv_m && !b->inv_i) { if (out > BOUNCE_MAX) out = BOUNCE_MAX; }
                else if (out > FX(4.5)) out = FX(4.5);
                b->flash = 8;
                g->squash = 10;
                g->jumping = false;
                g->coyote = 0;
                g->events |= EV_BOUNCE;
            } else if (floor) { g->on_ground = true; g->on_ice = b->material == M_ICE; }
            // Il personaggio pesa 1: l'urto si divide tra lui e il corpo.
            int32_t kb = b->material == M_AEROGEL && floor ? 0 : body_response(b, p, n), k = V16(1) + kb;
            int32_t j = (int32_t)(((int64_t)(out - vn) << 20) / k); // 16 bit
            g->vel.x += fxmul(n.x, j) >> 4;
            g->vel.y += fxmul(n.y, j) >> 4;
            if (kb) body_impulse(b, p, (Vec){ -fxmul(n.x, j), -fxmul(n.y, j) });
        }
    }
}

static void update_player(Game *g, const Input *in)
{
    int dir = (int)in->right - (int)in->left;
    if (dir) g->facing_left = dir < 0;
    if (g->on_ground) g->vel.x = approach(g->vel.x, dir * RUN_SPEED + g->carry, g->on_ice ? FX(0.04) : RUN_ACCEL);
    else if (dir) {
        // In aria non si frena chi è già più veloce nella stessa direzione.
        if (dir * g->vel.x < RUN_SPEED) g->vel.x = approach(g->vel.x, dir * RUN_SPEED, AIR_ACCEL);
    } else g->vel.x = approach(g->vel.x, 0, FX(0.03));

    g->coyote = g->on_ground ? 6 : (g->coyote ? g->coyote - 1 : 0);
    g->jump_buffer = in->jump_pressed ? 6 : (g->jump_buffer ? g->jump_buffer - 1 : 0);
    if (g->jump_buffer && g->coyote) {
        g->vel.y = -JUMP_SPEED;
        g->jumping = true;
        g->jump_buffer = g->coyote = 0;
        g->events |= EV_JUMP;
    }
    if (g->jumping && !in->jump_held && g->vel.y < -FX(1.4)) g->vel.y = -FX(1.4);
    if (g->vel.y >= 0) g->jumping = false;
    g->vel.y += GRAVITY;
    if (g->vel.y > MAX_FALL) g->vel.y = MAX_FALL;

    g->on_ground = g->on_ice = false;
    g->carry = 0;
    for (int s = 0; s < 2; s++) {
        if (move_x(g, g->vel.x / 2)) g->vel.x = 0;
        bool down = g->vel.y > 0;
        if (!down && box_solid(g, g->pos.x, g->pos.y + g->vel.y / 2)) // testa su uno spigolo: ci scivola attorno
            for (int k = 1; k <= 4; k++) {
                int32_t side = !box_solid(g, g->pos.x + FX(k), g->pos.y + g->vel.y / 2) ? FX(k) : !box_solid(g, g->pos.x - FX(k), g->pos.y + g->vel.y / 2) ? -FX(k) : 0;
                if (side) { g->pos.x += side; break; }
            }
        if (move_y(g, g->vel.y / 2)) { g->vel.y = 0; g->on_ground = down; }
        player_bodies(g);
    }

    int cx = FX_INT(g->pos.x) >> 3;
    int top = FX_INT(g->pos.y - HALF_H) >> 3, bottom = FX_INT(g->pos.y + HALF_H - 1) >> 3;
    for (int ty = top; ty <= bottom; ty++) {
        int t = tile_at(g, cx, ty);
        if (t == T_HAZARD) { die(g); return; }
        if (t == T_GOAL && !g->won) { g->won = true; g->events |= EV_WIN; }
        if (t == T_CHECKPOINT) {
            int by = ty;
            while (by < MAP_H && !game_tile_solid(g, cx, by)) by++;
            Vec cp = { FX(cx * TILE + 4), FX(by * TILE) - HALF_H };
            if (cp.x > g->checkpoint.x) { g->checkpoint = cp; g->events |= EV_CHECKPOINT; }
        }
    }
}

// ---------------------------------------------------------------- Corpi

static bool overlaps(const Body *b, int32_t x0, int32_t y0, int32_t x1, int32_t y1)
{
    Vec lo, hi;
    body_bounds(b, &lo, &hi);
    return hi.x > x0 && lo.x < x1 && hi.y > y0 && lo.y < y1;
}

static void send_home(Body *b) { b->pos = b->home; b->vel = (Vec){ 0, 0 }; b->w = 0; b->c = 1 << 20; b->s = 0; }

// L'aerogel solleva ciò che ha sopra, se il peso è entro la portata: più è grande, più porta.
// Più blocchi sotto lo stesso carico sommano la portata.
#define LIFT_RATIO 20
#define LIFT_SPEED V16(0.7)
static void lift_loads(Game *g)
{
    World *w = &g->world;
    uint32_t seen = 0;
    for (int i = 0; i < MAX_BODIES; i++) {
        #define LIFTS(k) (w->body[k].active && w->body[k].material == M_AEROGEL && w->body[k].inv_m && !w->body[k].timer)
        if (!LIFTS(i) || seen >> i & 1) continue;
        uint32_t group = 1u << i;
        for (uint32_t before = 0; before != group;) {
            before = group;
            for (int k = 0; k < w->contacts; k++) {
                const Contact *c = &w->contact[k];
                if (c->b < 0 || absx(c->n.y) < FX(0.7)) continue;
                int low = c->n.y < 0 ? c->a : c->b, high = c->n.y < 0 ? c->b : c->a; // normale da a verso b, y in giù
                if (group >> low & 1) group |= 1u << high;
                else if (group >> high & 1 && LIFTS(low)) group |= 1u << low;
            }
        }
        seen |= group;
        int32_t load = 0, power = 0;
        bool stuck = false;
        for (int k = 0; k < MAX_BODIES; k++) if (group >> k & 1) {
            const Body *b = &w->body[k];
            stuck |= !b->inv_m;
            if (b->material == M_AEROGEL) power += b->mass * LIFT_RATIO; else load += b->mass;
        }
        if (!load || stuck || load > power) continue; // niente azzeramento: con due blocchi, uno può staccarsi per un istante
        for (int k = 0; k < MAX_BODIES; k++) if (group >> k & 1) w->body[k].lift = 8;
    }
    for (int k = 0; k < MAX_BODIES; k++) {
        Body *b = &w->body[k];
        if (!b->active || !b->lift) continue;
        b->lift--;
        b->w = b->material == M_AEROGEL ? 0 : b->w / 2; b->vel.x -= b->vel.x / 4; // col carico si sale dritti
        if (b->material == M_AEROGEL) continue;
        if (b->vel.y > -LIFT_SPEED * 3 / 4) b->vel.y -= V16(0.08); // appena più lento del blocco, che così resta appoggiato
        if (b->vel.y < -LIFT_SPEED * 3 / 4) b->vel.y = -LIFT_SPEED * 3 / 4;
        b->vel.y -= b->gravity;
    }
}

static void update_bodies(Game *g)
{
    lift_loads(g);
    for (int i = 0; i < MAX_BODIES; i++) {
        Body *b = &g->world.body[i];
        if (!b->active) continue;
        if (b->flash) b->flash--;
        if (b->material == M_AEROGEL && b->timer > 0) { b->timer--; b->vel = (Vec){ 0, 0 }; b->w = 0; } // un secondo fermo, per salirci
        else if (b->material == M_AEROGEL && b->inv_m && b->vel.y > -LIFT_SPEED) b->vel.y -= V16(0.08); // poi sale piano
        if (b->material == M_AEROGEL && b->vel.y < -LIFT_SPEED) b->vel.y = -LIFT_SPEED;
        if (b->material == M_ICE && b->owned && --b->timer <= 0) { remove_body(g, b); continue; }
        Vec lo, hi;
        body_bounds(b, &lo, &hi);
        Vec feet = { b->pos.x, hi.y - FX(1) };
        bool lost = b->pos.y > FX(200) || b->pos.y < 0 || (b->inv_m && tile_fx(g, feet) == T_HAZARD);
        if (b->owned && !lost) {
            Vec corners[MAX_SIDES + 1];
            int count = body_outline(b, corners);
            corners[count] = b->pos;
            for (int k = 0; k <= count; k++) lost |= tile_fx(g, corners[k]) == T_SCAN;
        }
        if (!lost) continue;
        if (b->owned) remove_body(g, b);
        else send_home(b);
    }
}

// ---------------------------------------------------------------- Meccanismi

// Solo la geometria del livello blocca la vista: la torretta spara anche a chi ha uno scudo.
static bool line_of_sight(const Game *g, Vec a, Vec b)
{
    Vec d = sub(b, a);
    int steps = FX_INT(vlen(d)) / 4 + 1;
    for (int i = 1; i < steps; i++)
        if (level_solid_fx(g, (Vec){ a.x + d.x / steps * i, a.y + d.y / steps * i })) return false;
    return true;
}

static void kill_turret(Game *g, Entity *e)
{
    e->state = TURRET_DEAD; e->on = true; e->timer = 1; // 1 solo nel frame in cui muore: l'esplosione non va ripetuta
    g->events |= EV_TURRET_DEAD;
    g->hitstop = 5;
}

static void update_turret(Game *g, Entity *e)
{
    if (e->state == TURRET_DEAD) { e->timer = 0; return; }
    for (int i = 0; i < MAX_BODIES && e->dir; i++) { // senza corazza: una massa in caduta la schiaccia
        Body *b = &g->world.body[i];
        Vec n, p;
        if (b->active && b->inv_m && b->vel.y > V16(1) && mul16(b->mass, b->vel.y) > V16(5) && body_hit_circle(b, e->pos, TURRET_R, &n, &p)) { kill_turret(g, e); return; }
    }
    Vec d = sub(g->pos, e->pos);
    int sx = FX_INT(e->pos.x) - g->cam_x; // mai sotto tiro di qualcosa che non si vede
    bool sees = !g->unseen && sx > -8 && sx < SCREEN_W + 8 && absx(d.x) < SIGHT && absx(d.y) < SIGHT && vlen(d) < SIGHT && line_of_sight(g, e->pos, g->pos);
    switch (e->state) {
    case TURRET_IDLE:
        if (sees) { e->state = TURRET_AIM; e->timer = AIM_FRAMES; e->aim = normalize(d); }
        break;
    case TURRET_AIM:
        if (!sees) { e->state = TURRET_IDLE; break; }
        // Negli ultimi istanti la mira è bloccata: è il segnale per schivare.
        if (e->timer > 12) e->aim = normalize(d);
        if (--e->timer > 0) break;
        for (int i = 0; i < MAX_BULLETS; i++) {
            if (g->bullets[i].active) continue;
            g->bullets[i] = (Bullet){ .active = true, .life = 300,
                .pos = { e->pos.x + fxmul(e->aim.x, FX(9)), e->pos.y + fxmul(e->aim.y, FX(9)) },
                .vel = { fxmul(e->aim.x, BULLET_V), fxmul(e->aim.y, BULLET_V) } };
            g->events |= EV_SHOOT;
            break;
        }
        e->state = TURRET_COOLDOWN; e->timer = 90;
        break;
    default:
        if (--e->timer <= 0) e->state = TURRET_IDLE;
    }
}

static void update_laser(Game *g, Entity *e)
{
    static const int8_t dirs[4][2] = { { 1, 0 }, { 0, 1 }, { -1, 0 }, { 0, -1 } };
    int dx = dirs[e->dir & 3][0], dy = dirs[e->dir & 3][1];
    e->pos2 = e->pos;
    e->on = (g->group_used[e->group] && g->group_on[e->group]) == (e->dir >> 2); // dir + 4: acceso finché il gruppo è attivo
    if (!e->on) return;
    // Primo ostacolo del livello, poi il corpo più vicino lungo il raggio.
    int tx = FX_INT(e->pos.x) >> 3, ty = FX_INT(e->pos.y) >> 3, n = 0;
    while (n < MAP_W && !level_solid(g, tx + dx * (n + 1), ty + dy * (n + 1)) && ty + dy * (n + 1) < MAP_H) n++;
    int32_t reach = FX(n * TILE + 4);
    for (int i = 0; i < MAX_BODIES; i++) {
        const Body *b = &g->world.body[i];
        if (!b->active || b->material == M_ICE) continue; // il ghiaccio è trasparente
        Vec d = sub(b->pos, e->pos);
        int32_t ex, ey;
        body_extent(b, &ex, &ey);
        int32_t along = dx ? dx * d.x : dy * d.y, side = absx(dx ? d.y : d.x), ea = dx ? ex : ey, es = dx ? ey : ex;
        if (side >= es || along + ea <= 0 || along - ea >= reach) continue;
        for (int32_t t = along - ea > 0 ? along - ea : 0; t < along + ea && t < reach; t += FX(2)) {
            Vec nn, p, q = { e->pos.x + dx * t, e->pos.y + dy * t };
            if (body_hit_circle(b, q, FX(1), &nn, &p)) { reach = t; break; }
        }
    }
    e->pos2 = (Vec){ e->pos.x + dx * reach, e->pos.y + dy * reach };
    int32_t x0 = e->pos.x < e->pos2.x ? e->pos.x : e->pos2.x, x1 = e->pos.x + e->pos2.x - x0;
    int32_t y0 = e->pos.y < e->pos2.y ? e->pos.y : e->pos2.y, y1 = e->pos.y + e->pos2.y - y0;
    for (int i = 0; i < MAX_ENTITIES; i++) {
        Entity *r = &g->ent[i];
        if (r->type == E_RECEIVER && r->pos.x >= x0 - FX(9) && r->pos.x <= x1 + FX(9) && r->pos.y >= y0 - FX(9) && r->pos.y <= y1 + FX(9)) r->timer = 2;
    }
    if (g->pos.x + HALF_W - FX(1) > x0 && g->pos.x - HALF_W + FX(1) < x1 + 1 && g->pos.y + HALF_H - FX(1) > y0 && g->pos.y - HALF_H + FX(1) < y1 + 1) die(g);
}

static bool touches(const Body *b, Vec p) { Vec n, q; return body_hit_circle(b, p, FX(7), &n, &q) != 0; }
static bool circuit_closed(const Game *g, const Entity *e)
{
    // La corrente passa da un corpo di metallo all'altro attraverso i contatti.
    uint32_t live = 0, metal = 0, end = 0;
    for (int i = 0; i < MAX_BODIES; i++) {
        const Body *b = &g->world.body[i];
        if (!b->active || b->material != M_METAL) continue;
        metal |= 1u << i;
        if (touches(b, e->pos)) live |= 1u << i;
        if (touches(b, e->pos2)) end |= 1u << i;
    }
    for (uint32_t before = 0; live && end && before != live;) {
        before = live;
        for (int i = 0; i < g->world.contacts; i++) {
            const Contact *c = &g->world.contact[i];
            if (c->b < 0) continue;
            uint32_t pair = 1u << c->a | 1u << c->b;
            if ((pair & metal) == pair && pair & live) live |= pair;
        }
    }
    return live & end;
}

static bool standing_on(const Game *g, const Entity *e)
{
    int32_t x0 = e->pos.x - FX(4), x1 = x0 + FX(e->w * TILE), y1 = e->pos.y - FX(4);
    return g->on_ground && g->pos.x + HALF_W > x0 && g->pos.x - HALF_W < x1 && absx(g->pos.y + HALF_H - y1) < FX(4);
}

// Lancia una palla (o una cassa) quando il suo gruppo si accende. Ne esiste una sola: ripremere la richiama.
static void update_dispenser(Game *g, Entity *e)
{
    bool on = g->group_on[e->group];
    if (on && !e->on && !e->timer) e->timer = e->delay + 1;
    e->on = on;
    if (!e->timer || --e->timer) return;
    Body *b = e->body ? &g->world.body[e->body - 1] : free_body(g);
    if (!b) return;
    e->body = (int)(b - g->world.body) + 1;
    int32_t r = FX(e->w) / 2;
    body_init(b, !e->state, r, r, (Vec){ e->pos.x, e->pos.y + r + FX(6) }, materials[e->dir].density);
    set_material(b, e->dir);
    b->timer = 0;
    g->events |= EV_BUILD;
}

// Colonna d'aria: solleva te e ciò che è leggero; il metallo resta giù.
static void update_fan(Game *g, Entity *e)
{
    e->on = !g->group_used[e->group] || g->group_on[e->group];
    if (!e->on) return;
    int32_t x0 = e->pos.x - FX(4), x1 = e->pos2.x + FX(4), y0 = e->pos.y - FX(4), y1 = e->pos2.y + FX(4);
    if (g->pos.x > x0 && g->pos.x < x1 && g->pos.y > y0 && g->pos.y < y1 ) {
        int side = e->dir == 1 ? 1 : -1; // 0 in su, 1 a destra, 2 a sinistra
        if (!e->dir) { if (g->vel.y > -FX(2)) g->vel.y -= GRAVITY + FX(0.14); g->jumping = false; }
        else if (g->on_ground) g->carry += side * FX(1.2);
        else if (side * g->vel.x < FX(3.2)) g->vel.x += side * FX(0.16);
    }
    for (int i = 0; i < MAX_BODIES; i++) {
        Body *b = &g->world.body[i];
        if (!b->active || !b->inv_m || b->pos.x < x0 || b->pos.x > x1 || b->pos.y < y0 || b->pos.y > y1) continue;
        int32_t push = (int32_t)((int64_t)V16(0.16) * FX(1) / materials[b->material].density);
        if (!e->dir) { if (b->vel.y > -V16(1.5)) b->vel.y -= push; }
        else if ((e->dir == 1 ? b->vel.x : -b->vel.x) < V16(2)) b->vel.x += e->dir == 1 ? push : -push;
    }
}

static void update_entities(Game *g)
{
    int deaths = g->deaths;
    for (int i = 0; i < MAX_ENTITIES; i++) {
        Entity *e = &g->ent[i];
        switch (e->type) {
        case E_TURRET: update_turret(g, e); break;
        case E_LASER: if (g->deaths == deaths) update_laser(g, e); break;
        case E_PLATE: {
            int32_t x0 = e->pos.x - FX(4), x1 = x0 + FX(e->w * TILE), y1 = e->pos.y - FX(4), load = 0;
            if (standing_on(g, e)) load += e->need > V16(2) ? 0 : V16(1);
            bool on[MAX_BODIES] = { false };
            for (int k = 0; k < MAX_BODIES; k++) {
                const Body *b = &g->world.body[k];
                on[k] = b->active && b->inv_m && overlaps(b, x0, y1 - FX(3), x1, y1 + FX(2));
            }
            for (bool more = true; more; ) { // conta anche ciò che è impilato sopra
                more = false;
                for (int k = 0; k < g->world.contacts; k++) {
                    const Contact *c = &g->world.contact[k];
                    if (c->b < 0) continue;
                    const Body *a = &g->world.body[c->a], *b = &g->world.body[c->b];
                    if (!a->active || !b->active || !a->inv_m || !b->inv_m || on[c->a] == on[c->b] || absx(c->n.y) < FX(0.7)) continue;
                    int top = a->pos.y < b->pos.y ? c->a : c->b;
                    if (!on[top]) on[top] = more = true;
                }
            }
            for (int k = 0; k < MAX_BODIES; k++) {
                const Body *b = &g->world.body[k];
                if (on[k] && (b->material == M_METAL || e->need <= V16(2))) load += b->mass;
            }
            e->load = load; // quelli rossi sentono solo il metallo
            e->on = load >= e->need;
            break;
        }
        case E_BUTTON: // sente solo il personaggio e resta acceso per un po'
            if (standing_on(g, e)) e->timer = e->dir * 30 + 1;
            if (e->timer) e->timer--;
            e->on = e->timer > 0 || standing_on(g, e);
            break;
        case E_DISPENSER: update_dispenser(g, e); break;
        case E_FAN: update_fan(g, e); break;
        case E_TERMINALS: e->on = circuit_closed(g, e); break;
        case E_RECEIVER: e->on = e->timer > 0; if (e->timer) e->timer--; break;
        case E_LIBRARY: case E_RAM:
            // Le librerie si prendono a qualunque altezza: saltarle può lasciare senza soluzioni.
            if (e->on || absx(g->pos.x - e->pos.x) > FX(11) || (e->type == E_RAM && absx(g->pos.y - e->pos.y) > FX(14))) break;
            e->on = true;
            g->pickup = e->type; g->pickup_arg = e->dir; g->pickup_timer = 240;
            g->events |= EV_PICKUP;
            if (e->type == E_LIBRARY) { g->progress.materials |= 1 << e->dir; g->material = e->dir; }
            else { g->progress.ram |= 1 << g->progress.sector; g->memory += 16; g->memory_max += 16; }
            break;
        }
    }
    for (int k = 0; k < MAX_GROUPS; k++) {
        if (!g->group_used[k]) continue;
        bool on = true;
        for (int i = 0; i < MAX_ENTITIES; i++) {
            const Entity *e = &g->ent[i];
            if (e->group == k && (e->type == E_TURRET || e->type == E_PLATE || e->type == E_TERMINALS || e->type == E_RECEIVER || e->type == E_BUTTON)) on &= e->on;
        }
        if (on == g->group_on[k]) continue;
        // Una porta aspetta solo il personaggio: le forme incastrate vengono cancellate.
        bool blocked = false;
        for (int y = 0; y < MAP_H && !on; y++)
            for (int x = 0; x < g->map_w; x++) {
                if (g->map[y][x] != T_DOOR + k) continue;
                int32_t l = FX(x * TILE), t = FX(y * TILE);
                blocked |= g->pos.x + HALF_W > l && g->pos.x - HALF_W < l + FX(TILE) && g->pos.y + HALF_H > t && g->pos.y - HALF_H < t + FX(TILE);
            }
        if (blocked) continue;
        for (int i = 0; i < MAX_BODIES && !on; i++) {
            Body *b = &g->world.body[i];
            Vec lo, hi;
            if (!b->active || !b->inv_m) continue;
            body_bounds(b, &lo, &hi);
            bool wedged = false;
            for (int ty = FX_INT(lo.y) >> 3; ty <= FX_INT(hi.y) >> 3; ty++)
                for (int tx = FX_INT(lo.x) >> 3; tx <= FX_INT(hi.x) >> 3; tx++) wedged |= tile_at(g, tx, ty) == T_DOOR + k;
            if (wedged) { if (b->owned) remove_body(g, b); else send_home(b); }
        }
        g->group_on[k] = on;
        g->events |= EV_SWITCH;
        for (int y = 0; y < MAP_H; y++)
            for (int x = 0; x < g->map_w; x++) if (g->map[y][x] == T_DOOR + k) g->world.solid[y][x] = !on;
    }
}

static void update_bullets(Game *g)
{
    for (int k = 0; k < MAX_BULLETS; k++) {
        Bullet *u = &g->bullets[k];
        if (!u->active) continue;
        u->pos.x += u->vel.x;
        u->pos.y += u->vel.y;
        if (--u->life <= 0 || level_solid_fx(g, u->pos)) { u->active = false; continue; }
        for (int i = 0; i < MAX_BODIES && u->active; i++) {
            Body *b = &g->world.body[i];
            Vec n, p;
            int32_t pen = b->active ? body_hit_circle(b, u->pos, BULLET_R, &n, &p) : 0;
            if (!pen) continue;
            if (b->material == M_RUBBER) {
                int32_t vn = vdot(u->vel, n);
                if (vn >= 0) continue;
                u->vel.x -= 2 * fxmul(n.x, vn); u->vel.y -= 2 * fxmul(n.y, vn);
                u->pos.x += fxmul(n.x, pen); u->pos.y += fxmul(n.y, pen);
                u->reflected = true;
                b->flash = 8;
                g->events |= EV_REFLECT;
                continue;
            }
            u->active = false;
            b->flash = 8;
            if (b->inv_m) body_impulse(b, p, (Vec){ u->vel.x * 4, u->vel.y * 4 });
            if (b->owned && b->hp && --b->hp == 0) remove_body(g, b);
        }
        if (!u->active) continue;
        Vec p = sub(u->pos, g->pos);
        if (absx(p.x) < HALF_W + BULLET_R && absx(p.y) < HALF_H + BULLET_R) { die(g); return; }
        for (int i = 0; i < MAX_ENTITIES && u->reflected; i++) {
            Entity *e = &g->ent[i];
            if (e->type != E_TURRET || e->state == TURRET_DEAD || len2(sub(u->pos, e->pos)) >= (int64_t)TURRET_R * TURRET_R) continue;
            u->active = false;
            kill_turret(g, e);
            break;
        }
    }
}

// ---------------------------------------------------------------- Compilazione delle forme

static int64_t turn(Vec a, Vec b, Vec c) { return (int64_t)(b.x - a.x) * (c.y - a.y) - (int64_t)(b.y - a.y) * (c.x - a.x); }
// Contorno convesso del tratto, in senso orario; restituisce i vertici e il doppio dell'area.
static int stroke_hull(const Game *g, Vec *h, int64_t *area2)
{
    Vec p[MAX_STROKE];
    int n = g->strokes, k = 0;
    for (int i = 0; i < n; i++) { // il tratto è già quasi ordinato a pezzi: basta l'inserimento
        Vec v = g->stroke[i];
        int j = i;
        for (; j && (p[j - 1].x > v.x || (p[j - 1].x == v.x && p[j - 1].y > v.y)); j--) p[j] = p[j - 1];
        p[j] = v;
    }
    for (int i = 0; i < n; i++) { while (k >= 2 && turn(h[k - 2], h[k - 1], p[i]) <= 0) k--; h[k++] = p[i]; }
    for (int i = n - 2, low = k + 1; i >= 0; i--) { while (k >= low && turn(h[k - 2], h[k - 1], p[i]) <= 0) k--; h[k++] = p[i]; }
    k--;
    *area2 = 0;
    for (int i = 1; i + 1 < k; i++) *area2 += turn(h[0], h[i], h[i + 1]);
    return k;
}
// Toglie gli angoli meno importanti finché resta un poligono semplice.
static int simplify(Vec *h, int n, int64_t area2)
{
    while (n > 3) {
        int worst = 0;
        int64_t least = INT64_MAX;
        for (int i = 0; i < n; i++) {
            int64_t t = turn(h[(i + n - 1) % n], h[i], h[(i + 1) % n]);
            if (t < least) { least = t; worst = i; }
        }
        if (n <= MAX_SIDES && least * 100 > area2 * 10) break;
        n--;
        for (int i = worst; i < n; i++) h[i] = h[i + 1];
    }
    return n;
}
// Quanto il contorno somiglia a un cerchio (4 pi area / perimetro², in percento), senza contare lo schiacciamento.
static int roundness(const Vec *h, int n, int64_t area2, int32_t w, int32_t ht)
{
    int32_t around = 0, k = (int32_t)((int64_t)w * FX(1) / (ht + 1));
    for (int i = 0; i < n; i++) { Vec d = sub(h[(i + 1) % n], h[i]); around += vlen((Vec){ d.x, fxmul(d.y, k) }); }
    return (int)((area2 * k >> FX_SHIFT) * 628 / ((int64_t)around * around + 1));
}
// Quattro lati quasi dritti: chi disegna voleva un rettangolo.
static bool upright(const Vec *h, int n)
{
    for (int i = 0; i < n; i++) {
        Vec d = sub(h[(i + 1) % n], h[i]);
        int32_t x = absx(d.x), y = absx(d.y);
        if ((x < y ? x : y) * 4 > (x < y ? y : x)) return false;
    }
    return n == 4;
}

static BuildError place(const Game *g, Body *b) // spazio libero per cubi e cerchi
{
    int32_t cx = b->pos.x, cy = b->pos.y;
    Vec lo, hi;
    body_bounds(b, &lo, &hi);
    lo = (Vec){ lo.x - cx + FX(1), lo.y - cy + FX(1) }; hi = (Vec){ hi.x - cx - FX(1), hi.y - cy - FX(1) };
    static const int8_t shifts[][2] = { { 0, 0 }, { 0, -4 }, { 0, -8 }, { 4, 0 }, { -4, 0 }, { 8, 0 }, { -8, 0 }, { 0, -12 }, { 0, 6 }, { 0, -16 } };
    BuildError err = ERR_BLOCKED;
    for (unsigned i = 0; i < sizeof shifts / sizeof *shifts; i++) {
        b->pos = (Vec){ cx + FX(shifts[i][0]), cy + FX(shifts[i][1]) };
        bool blocked = false, readonly = false;
        for (int ty = FX_INT(b->pos.y + lo.y) >> 3; ty <= FX_INT(b->pos.y + hi.y) >> 3; ty++)
            for (int tx = FX_INT(b->pos.x + lo.x) >> 3; tx <= FX_INT(b->pos.x + hi.x) >> 3; tx++) {
                int t = tile_at(g, tx, ty);
                blocked |= level_solid(g, tx, ty) || t == T_HAZARD;
                readonly |= t == T_READONLY || t == T_SCAN || t >= T_DOOR;
            }
        if (readonly) { err = ERR_READONLY; continue; }
        if (!blocked) return ERR_NONE;
    }
    b->pos = (Vec){ cx, cy };
    return err;
}

BuildError game_plan(const Game *g, Body *out)
{
    memset(out, 0, sizeof *out);
    const MaterialInfo *m = &materials[g->material];
    if (g->owned >= MAX_OWNED) return ERR_LIMIT;
    Vec a = g->stroke[0], b = g->stroke[g->strokes - 1];
    // Un tratto che torna vicino all'inizio è una forma chiusa.
    int32_t path = 0, x0 = a.x, x1 = a.x, y0 = a.y, y1 = a.y;
    for (int i = 0; i < g->strokes; i++) {
        Vec p = g->stroke[i];
        if (i + 1 < g->strokes) path += vlen(sub(g->stroke[i + 1], p));
        if (p.x < x0) x0 = p.x;
        if (p.x > x1) x1 = p.x;
        if (p.y < y0) y0 = p.y;
        if (p.y > y1) y1 = p.y;
    }
    int32_t chord = vlen(sub(b, a));
    int cost;
    BuildError err = ERR_NONE;
    if (path > FX(32) && chord < path * 3 / 10) {
        int32_t w = x1 - x0, h = y1 - y0;
        if (w < FX(SHAPE_MIN)) w = FX(SHAPE_MIN);
        if (h < FX(SHAPE_MIN)) h = FX(SHAPE_MIN);
        if (w > FX(SHAPE_MAX)) w = FX(SHAPE_MAX);
        if (h > FX(SHAPE_MAX)) h = FX(SHAPE_MAX);
        // Quanta parte del riquadro è piena: cerchio 0,79, rettangolo quasi 1, triangolo e rombo 0,5.
        Vec hull[MAX_STROKE + 1], mid = { (x0 + x1) / 2, (y0 + y1) / 2 };
        int64_t area2;
        int sides = stroke_hull(g, hull, &area2);
        int64_t fill = area2 / 2 * 100 / ((int64_t)(x1 - x0 + 1) * (y1 - y0 + 1));
        bool circle = w * 10 < h * 16 && h * 10 < w * 16 && roundness(hull, sides, area2, x1 - x0, y1 - y0) >= 92;
        if (circle) w = h = (w + h) / 2;
        else sides = simplify(hull, sides, area2);
        cost = fxmul((w + h) * 3 / 4, m->cost) >> FX_SHIFT;
        if (circle || fill >= 86 || (fill >= 72 && upright(hull, sides))) body_init(out, circle, w / 2, h / 2, mid, m->density);
        else { // tutto il resto segue il tratto, con pochi lati
            int32_t big = x1 - x0 > y1 - y0 ? x1 - x0 : y1 - y0, scale = big > FX(SHAPE_MAX) ? (int32_t)((int64_t)FX(SHAPE_MAX) * FX(1) / big) : FX(1), around = 0;
            for (int i = 0; i < sides; i++) hull[i] = (Vec){ mid.x + fxmul(hull[i].x - mid.x, scale), mid.y + fxmul(hull[i].y - mid.y, scale) };
            for (int i = 0; i < sides; i++) around += vlen(sub(hull[(i + 1) % sides], hull[i]));
            if (!body_init_poly(out, hull, sides, m->density) || out->hh < FX(3)) return ERR_THIN;
            cost = fxmul(around * 3 / 8, m->cost) >> FX_SHIFT;
        }
        out->active = false;
        err = place(g, out);
    } else {
        Vec dir = normalize(sub(b, a));
        int len = FX_INT(chord);
        if (len > BAR_MAX) len = BAR_MAX;
        int room = (int)((int64_t)FX(g->memory) / m->cost);
        if (len > room) len = room;
        if (FX_INT(chord) < BAR_MIN) return ERR_SHORT;
        if (len < BAR_MIN) return ERR_MEMORY;
        // Il tratto viene ritagliato: salta l'inizio dentro un muro o una zona vietata, si ferma alla successiva.
        int start = -1, end = -1;
        bool forbidden = false;
        for (int i = 0; i <= len; i++) {
            Vec p = { a.x + dir.x * i, a.y + dir.y * i };
            int t = tile_fx(g, p);
            bool no = t == T_READONLY || t == T_SCAN || t >= T_DOOR;
            forbidden |= no;
            if (no || level_solid_fx(g, p)) { if (start >= 0 && end - start >= BAR_MIN) break; start = -1; } // un frammento troppo corto non conta
            else { if (start < 0) start = i; end = i; }
        }
        if (start < 0 || end - start < BAR_MIN) return forbidden ? ERR_READONLY : ERR_BLOCKED;
        len = end - start;
        cost = fxmul(FX(len), m->cost) >> FX_SHIFT;
        Vec mid = { a.x + dir.x * start + dir.x * len / 2, a.y + dir.y * start + dir.y * len / 2 };
        bool anchored = g->material == M_RUBBER;
        body_init(out, false, FX(len) / 2, anchored ? FX(2) : FX(3), mid, m->density);
        out->active = false;
        body_rotate_to(out, dir);
        if (anchored) out->inv_m = out->inv_i = 0; // membrana tesa: resta dove la tracci
    }
    set_material(out, g->material);
    out->cost = cost;
    out->owned = true;
    if (game_jammed(g, out->pos.x, g->material)) return ERR_JAMMED;
    if (err) return err;
    if (cost > g->memory) return ERR_MEMORY;
    Vec n, p;
    for (int s = 1; s >= -1; s -= 2)
        if (body_hit_circle(out, (Vec){ g->pos.x, g->pos.y + s * (HALF_H - BODY_R) }, BODY_R, &n, &p)) return ERR_PLAYER;
    return ERR_NONE;
}

bool game_usable(const Game *g, int material)
{
    if (game_jammed(g, g->pos.x, material)) return false;
    for (int x = 0; x < SCREEN_W; x += TILE) if (!game_jammed(g, FX(g->cam_x + x), material)) return true;
    return false;
}

bool game_loose_body(const Game *g, int i)
{
    const Body *b = &g->world.body[i];
    if (!b->active || b->owned || !b->inv_m) return false;
    for (int k = 0; k < MAX_ENTITIES; k++) if (g->ent[k].type == E_DISPENSER && g->ent[k].body == i + 1) return false;
    return true;
}

static void toolbar(Game *g, int x)
{
    int slot = x / 28;
    g->events |= EV_SELECT;
    if (slot < M_COUNT && g->progress.materials >> slot & 1) g->material = slot;
    else if (x >= 224) for (int i = 0; i < MAX_BODIES; i++) { // cancella le forme e rimette a posto le casse
        if (g->world.body[i].active && g->world.body[i].owned) remove_body(g, &g->world.body[i]);
        else if (game_loose_body(g, i)) send_home(&g->world.body[i]);
    }
    else g->events &= ~EV_SELECT;
}

static void update_drawing(Game *g, const Input *in)
{
    if (in->touch) {
        if (!g->drawing) {
            if (g->strokes < 0) return; // il tocco era iniziato sulla barra strumenti
            if (in->ty < TOOLBAR_H) { toolbar(g, in->tx); g->strokes = -1; return; }
            g->drawing = true; g->strokes = 0;
        }
        Vec p = { FX(in->tx + g->cam_x), FX(in->ty) };
        if (g->strokes && len2(sub(p, g->stroke[g->strokes - 1])) < (int64_t)FX(2) * FX(2)) return;
        if (g->strokes == MAX_STROKE) { // tratto lungo: si dimezza la risoluzione
            for (int i = 0; i < MAX_STROKE / 2; i++) g->stroke[i] = g->stroke[i * 2];
            g->strokes = MAX_STROKE / 2;
        }
        g->stroke[g->strokes++] = p;
        return;
    }
    if (!g->drawing) { g->strokes = 0; return; }
    g->drawing = false;
    Vec last = g->stroke[g->strokes - 1];
    int32_t far = 0;
    for (int i = 0; i < g->strokes; i++) { int32_t d = vlen(sub(g->stroke[i], g->stroke[0])); if (d > far) far = d; }
    if (far < FX(8)) { // tocco breve: cancella
        Body *best = NULL; // tra forme vicine vince quella toccata meglio
        int32_t best_pen = 0;
        for (int i = 0; i < MAX_BODIES; i++) {
            Body *b = &g->world.body[i];
            Vec n, p;
            int32_t pen = b->active && b->owned ? body_hit_circle(b, last, FX(8), &n, &p) : 0;
            if (pen > best_pen) { best_pen = pen; best = b; }
        }
        if (best) remove_body(g, best);
        return;
    }
    Body plan, *slot = free_body(g);
    g->error = slot ? game_plan(g, &plan) : ERR_LIMIT;
    if (g->error) { g->error_timer = 90; g->events |= EV_ERROR; return; }
    g->error_timer = 0;
    *slot = plan;
    slot->active = true;
    g->owned++;
    g->memory -= plan.cost;
    g->events |= EV_BUILD;
}

void game_give_up(Game *g) { die(g); }

void game_update(Game *g, const Input *in)
{
    g->events = 0;
    if (in->left || in->right || in->jump_pressed) g->unseen = false;
    if (in->clear) toolbar(g, 240);
    if (in->cycle) {
        int m = g->material;
        do m = (m + M_COUNT + in->cycle) % M_COUNT; while (!(g->progress.materials >> m & 1) && m != (int)g->material);
        if (m != (int)g->material) { g->material = m; g->events |= EV_SELECT; }
    }
    if (g->hitstop) { // una breve pausa dà peso ai colpi importanti, senza perdere gli input
        g->hitstop--;
        if (in->jump_pressed) g->jump_buffer = 6;
        update_drawing(g, in);
        return;
    }
    if (!g->won) g->frames++;
    if (g->error_timer) g->error_timer--;
    if (g->lost_timer) g->lost_timer--;
    if (g->pickup_timer) g->pickup_timer--;
    if (g->squash) g->squash--;
    update_drawing(g, in);
    update_player(g, in);
    update_bodies(g);
    world_step(&g->world);
    update_entities(g);
    update_bullets(g);

    // La telecamera guarda avanti quando si corre con decisione, e sta ferma mentre si disegna
    // (il tratto non deve scappare sotto il pennino) finché il personaggio resta inquadrato.
    int x = FX_INT(g->pos.x), on_screen = x - g->cam_x;
    if (g->drawing && on_screen > 32 && on_screen < SCREEN_W - 32) return;
    if (in->right && !in->left && g->look < 40) g->look++;
    if (in->left && !in->right && g->look > -40) g->look--;
    int target = x + g->look - SCREEN_W / 2, right = g->map_w * TILE - SCREEN_W;
    if (target < 0) target = 0;
    if (target > right) target = right;
    int d = target - g->cam_x;
    g->cam_x += (d > -8 && d < 8) ? (d > 0) - (d < 0) : d / 8;
}
