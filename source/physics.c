// Le moltiplicazioni a 64 bit in Thumb diventano chiamate di funzione: qui serve ARM.
#if defined(__arm__)
#pragma GCC target("arm")
#pragma GCC optimize("O2")
#endif
#include "physics.h"
#include <string.h>

// Sul DS le parti più usate stanno nella ITCM, memoria veloce accanto alla CPU.
#if defined(__arm__)
#define HOT __attribute__((section(".itcm"), long_call, noinline))
#else
#define HOT
#endif

enum { SUBSTEPS = 2, ITERATIONS = 6 };
#define MAX_SPEED V16(5)
#define MAX_SPIN  (1 << 18)
#define MAX_IMPULSE V16(400) // oltre c'è solo un corpo incastrato
#define SLOP      FX(0.25)

uint32_t isqrt64(uint64_t v)
{
    // Newton a 32 bit quando possibile, altrimenti bit a bit partendo dal bit giusto.
    if (!v) return 0;
    uint64_t r = 0, bit = 1ull << ((63 - __builtin_clzll(v)) & ~1);
    while (bit) {
        if (v >= r + bit) { v -= r + bit; r = (r >> 1) + bit; }
        else r >>= 1;
        bit >>= 2;
    }
    return (uint32_t)r;
}
static int64_t len2(Vec v) { return (int64_t)v.x * v.x + (int64_t)v.y * v.y; }
int32_t vlen(Vec v) { return (int32_t)isqrt64(len2(v)); }
int32_t vdot(Vec a, Vec b) { return (int32_t)(((int64_t)a.x * b.x + (int64_t)a.y * b.y) >> FX_SHIFT); }
static int32_t cross(Vec a, Vec b) { return (int32_t)(((int64_t)a.x * b.y - (int64_t)a.y * b.x) >> FX_SHIFT); }
static Vec sub(Vec a, Vec b) { return (Vec){ a.x - b.x, a.y - b.y }; }
static int32_t absx(int32_t v) { return v < 0 ? -v : v; }
static int32_t clampx(int32_t v, int32_t m) { return v < -m ? -m : v > m ? m : v; }
Vec normalize(Vec v)
{
    int32_t l = vlen(v);
    if (!l) return (Vec){ 0, -FX(1) };
    return (Vec){ (int32_t)((int64_t)v.x * FX(1) / l), (int32_t)((int64_t)v.y * FX(1) / l) };
}

bool world_solid(const World *w, int tx, int ty)
{
    if (tx < 0 || tx >= MAP_W || ty < 0) return true;
    return ty < MAP_H && w->solid[ty][tx];
}

void body_init(Body *b, bool circle, int32_t hw, int32_t hh, Vec pos, int32_t density)
{
    memset(b, 0, sizeof *b);
    b->active = true; b->circle = circle;
    b->hw = hw; b->hh = circle ? hw : hh;
    b->pos = b->home = pos; b->c = 1 << 20;
    // Unità di massa: un quadrato 16x16 con densità 1 (12 bit).
    int64_t area = circle ? ((int64_t)hw * hw >> FX_SHIFT) * 201 / 64 : (int64_t)hw * hh * 4 >> FX_SHIFT;
    b->mass = (int32_t)(area * density >> 16); // area 12 + densità 12 - 16 + /256 = 16 bit
    if (b->mass < 1024) b->mass = 1024;
    b->inv_m = (int32_t)((1ll << 32) / b->mass);
    int64_t k = circle ? ((int64_t)hw * hw >> FX_SHIFT) / 2 : (((int64_t)hw * hw + (int64_t)hh * hh) >> FX_SHIFT) / 3;
    int64_t inertia = b->mass * k >> FX_SHIFT; // 16 bit
    b->inv_i = (int32_t)((1ll << 40) / (inertia ? inertia : 1));
    b->friction = FX(0.5);
    b->gravity = V16(0.18);
}
bool body_init_poly(Body *b, const Vec *pts, int n, int32_t density)
{
    // Coordinate relative al primo punto: niente traboccamenti lontano dall'origine.
    int64_t area2 = 0, sx = 0, sy = 0, in = 0;
    for (int i = 1; i + 1 < n; i++) {
        Vec p = sub(pts[i], pts[0]), q = sub(pts[i + 1], pts[0]);
        int64_t k = ((int64_t)p.x * q.y - (int64_t)p.y * q.x) >> FX_SHIFT;
        area2 += k; sx += k * (p.x + q.x); sy += k * (p.y + q.y);
    }
    if (n < 3 || n > MAX_SIDES || area2 < FX(16)) return false;
    Vec c = { pts[0].x + (int32_t)(sx / (3 * area2)), pts[0].y + (int32_t)(sy / (3 * area2)) };
    body_init(b, false, FX(8), FX(8), c, density);
    b->sides = n;
    b->hw = 0; b->hh = FX(1000);
    for (int i = 0; i < n; i++) {
        b->v[i] = sub(pts[i], c);
        int32_t r = vlen(b->v[i]) + 1;
        if (r > b->hw) b->hw = r;
    }
    for (int i = 0; i < n; i++) {
        Vec p = b->v[i], q = b->v[(i + 1) % n], d = normalize(sub(q, p));
        b->nrm[i] = (Vec){ d.y, -d.x };
        int32_t r = vdot(b->nrm[i], p);
        if (r < b->hh) b->hh = r;
        int64_t k = ((int64_t)p.x * q.y - (int64_t)p.y * q.x) >> FX_SHIFT;
        in += k * ((int64_t)vdot(p, p) + vdot(p, q) + vdot(q, q));
    }
    b->mass = (int32_t)(area2 / 2 * density >> 16);
    if (b->mass < 1024) b->mass = 1024;
    b->inv_m = (int32_t)((1ll << 32) / b->mass);
    int64_t inertia = b->mass * (in / area2 / 6) >> FX_SHIFT;
    b->inv_i = (int32_t)((1ll << 40) / (inertia ? inertia : 1));
    return true;
}
void body_rotate_to(Body *b, Vec dir) { b->c = dir.x * 256; b->s = dir.y * 256; }

static Vec axis_x(const Body *b) { return (Vec){ b->c >> 8, b->s >> 8 }; }
static Vec to_local(const Body *b, Vec p)
{
    Vec d = sub(p, b->pos), u = axis_x(b);
    return (Vec){ fxmul(d.x, u.x) + fxmul(d.y, u.y), fxmul(d.y, u.x) - fxmul(d.x, u.y) };
}
static Vec rotate(const Body *b, Vec v)
{
    Vec u = axis_x(b);
    return (Vec){ fxmul(v.x, u.x) - fxmul(v.y, u.y), fxmul(v.x, u.y) + fxmul(v.y, u.x) };
}
static void body_corners(const Body *b, Vec out[4])
{
    Vec x = rotate(b, (Vec){ b->hw, 0 }), y = rotate(b, (Vec){ 0, b->hh });
    out[0] = (Vec){ b->pos.x - x.x - y.x, b->pos.y - x.y - y.y };
    out[1] = (Vec){ b->pos.x + x.x - y.x, b->pos.y + x.y - y.y };
    out[2] = (Vec){ b->pos.x + x.x + y.x, b->pos.y + x.y + y.y };
    out[3] = (Vec){ b->pos.x - x.x + y.x, b->pos.y - x.y + y.y };
}
static Vec to_world(const Body *b, Vec l) { Vec r = rotate(b, l); return (Vec){ b->pos.x + r.x, b->pos.y + r.y }; }
int body_outline(const Body *b, Vec out[MAX_SIDES])
{
    if (!b->sides) { body_corners(b, out); return 4; }
    for (int i = 0; i < b->sides; i++) out[i] = to_world(b, b->v[i]);
    return b->sides;
}
void body_bounds(const Body *b, Vec *lo, Vec *hi)
{
    if (!b->sides) {
        Vec e;
        body_extent(b, &e.x, &e.y);
        *lo = sub(b->pos, e); *hi = (Vec){ b->pos.x + e.x, b->pos.y + e.y };
        return;
    }
    Vec v[MAX_SIDES];
    int n = body_outline(b, v);
    *lo = *hi = v[0];
    for (int i = 1; i < n; i++) {
        if (v[i].x < lo->x) lo->x = v[i].x;
        if (v[i].x > hi->x) hi->x = v[i].x;
        if (v[i].y < lo->y) lo->y = v[i].y;
        if (v[i].y > hi->y) hi->y = v[i].y;
    }
}
void body_extent(const Body *b, int32_t *ex, int32_t *ey)
{
    if (b->sides) {
        Vec lo, hi;
        body_bounds(b, &lo, &hi);
        *ex = b->pos.x - lo.x > hi.x - b->pos.x ? b->pos.x - lo.x : hi.x - b->pos.x;
        *ey = b->pos.y - lo.y > hi.y - b->pos.y ? b->pos.y - lo.y : hi.y - b->pos.y;
        return;
    }
    if (b->circle) { *ex = *ey = b->hw; return; }
    int32_t c = absx(b->c >> 8), s = absx(b->s >> 8);
    *ex = fxmul(b->hw, c) + fxmul(b->hh, s);
    *ey = fxmul(b->hw, s) + fxmul(b->hh, c);
}
static Vec velocity_r(const Body *b, Vec r)
{
    return (Vec){ b->vel.x - mul16(b->w, r.y), b->vel.y + mul16(b->w, r.x) };
}
Vec body_velocity_at(const Body *b, Vec p) { return velocity_r(b, sub(p, b->pos)); }
static void impulse_r(Body *b, Vec r, Vec j)
{
    b->vel.x += mul16(j.x, b->inv_m);
    b->vel.y += mul16(j.y, b->inv_m);
    if (b->inv_i) b->w += (int32_t)(((int64_t)b->inv_i * cross(r, j)) >> 20);
}
void body_impulse(Body *b, Vec p, Vec j) { impulse_r(b, sub(p, b->pos), j); }
static int32_t response_r(const Body *b, Vec r, Vec n)
{
    if (!b->inv_i) return b->inv_m;
    int32_t rn = cross(r, n);
    return b->inv_m + (int32_t)(((int64_t)b->inv_i * (((int64_t)rn * rn) >> FX_SHIFT)) >> 20);
}
int32_t body_response(const Body *b, Vec p, Vec n) { return response_r(b, sub(p, b->pos), n); }

// Lato del poligono più lontano dal punto (in coordinate locali); la distanza è negativa dentro.
static int far_side(const Body *b, Vec l, int32_t *dist)
{
    int best = 0;
    *dist = -FX(1000);
    for (int i = 0; i < b->sides; i++) {
        int32_t d = vdot(b->nrm[i], sub(l, b->v[i]));
        if (d > *dist) { *dist = d; best = i; }
    }
    return best;
}
static int32_t poly_hit_circle(const Body *b, Vec c, int32_t radius, Vec *n, Vec *p)
{
    int32_t dist;
    Vec l = to_local(b, c);
    int i = far_side(b, l, &dist);
    if (dist >= radius) return 0;
    Vec ln = b->nrm[i], a = b->v[i], e = b->v[(i + 1) % b->sides], q = { l.x - fxmul(ln.x, dist), l.y - fxmul(ln.y, dist) };
    int32_t pen = radius - dist;
    if (dist > 0) { // fuori: vicino a un vertice conta la distanza dal vertice
        Vec t = { -ln.y, ln.x };
        bool before = vdot(sub(l, a), t) < 0, after = vdot(sub(l, e), t) > 0;
        if (before || after) {
            q = before ? a : e;
            Vec d = sub(l, q);
            int32_t len = vlen(d);
            if (len >= radius) return 0;
            ln = normalize(d); pen = radius - len;
        }
    }
    *n = rotate(b, ln);
    *p = to_world(b, q);
    return pen;
}

int32_t body_hit_circle(const Body *b, Vec c, int32_t radius, Vec *n, Vec *p)
{
    int32_t reach = b->circle ? b->hw : b->hw + b->hh;
    if (absx(c.x - b->pos.x) >= reach + radius || absx(c.y - b->pos.y) >= reach + radius) return 0;
    if (b->circle) {
        Vec d = sub(c, b->pos);
        int32_t l = vlen(d);
        if (l >= b->hw + radius) return 0;
        *n = normalize(d);
        *p = (Vec){ b->pos.x + fxmul(n->x, b->hw), b->pos.y + fxmul(n->y, b->hw) };
        return b->hw + radius - l;
    }
    if (b->sides) return poly_hit_circle(b, c, radius, n, p);
    Vec l = to_local(b, c), q = { clampx(l.x, b->hw), clampx(l.y, b->hh) }, d = sub(l, q), ln;
    int32_t pen;
    if (!d.x && !d.y) { // centro dentro il corpo: esce dalla faccia più vicina
        int32_t px = b->hw - absx(l.x), py = b->hh - absx(l.y);
        if (px < py) { ln = (Vec){ l.x < 0 ? -FX(1) : FX(1), 0 }; pen = px + radius; q.x = l.x < 0 ? -b->hw : b->hw; }
        else { ln = (Vec){ 0, l.y < 0 ? -FX(1) : FX(1) }; pen = py + radius; q.y = l.y < 0 ? -b->hh : b->hh; }
    } else {
        if (absx(d.x) >= radius || absx(d.y) >= radius) return 0;
        int32_t len = vlen(d);
        if (len >= radius) return 0;
        ln = d.x && d.y ? normalize(d) : (Vec){ (d.x > 0) * FX(1) - (d.x < 0) * FX(1), (d.y > 0) * FX(1) - (d.y < 0) * FX(1) };
        pen = radius - len;
    }
    *n = rotate(b, ln);
    Vec r = rotate(b, q);
    *p = (Vec){ b->pos.x + r.x, b->pos.y + r.y };
    return pen;
}

static void add_contact(World *w, int a, int b, int feature, Vec p, Vec n, int32_t pen)
{
    if (w->contacts >= MAX_CONTACTS) return;
    w->contact[w->contacts++] = (Contact){ .a = a, .b = b, .feature = feature, .p = p, .n = n, .pen = pen };
}

static void collide_circle_level(World *w, int i)
{
    const Body *b = &w->body[i];
    int x0 = FX_INT(b->pos.x - b->hw) >> 3, x1 = FX_INT(b->pos.x + b->hw) >> 3;
    int y0 = FX_INT(b->pos.y - b->hw) >> 3, y1 = FX_INT(b->pos.y + b->hw) >> 3;
    for (int ty = y0; ty <= y1; ty++)
        for (int tx = x0; tx <= x1; tx++) {
            if (!world_solid(w, tx, ty)) continue;
            int32_t l = FX(tx * TILE), t = FX(ty * TILE), r = l + FX(TILE), bt = t + FX(TILE);
            Vec q = { b->pos.x < l ? l : b->pos.x > r ? r : b->pos.x, b->pos.y < t ? t : b->pos.y > bt ? bt : b->pos.y };
            int sx = b->pos.x < l ? -1 : b->pos.x > r, sy = b->pos.y < t ? -1 : b->pos.y > bt;
            if (!sx && !sy) { add_contact(w, i, -1, (tx & 15) | (ty & 15) << 4, q, (Vec){ 0, FX(1) }, b->hw); continue; }
            // Gli spigoli interni tra tile adiacenti non devono far inciampare i cerchi.
            if ((sx && world_solid(w, tx + sx, ty)) || (sy && world_solid(w, tx, ty + sy))) continue;
            Vec d = sub(q, b->pos);
            int32_t len = vlen(d);
            if (len >= b->hw) continue;
            add_contact(w, i, -1, (tx & 15) | (ty & 15) << 4, q, normalize(d), b->hw - len);
        }
}

HOT static void collide_box_level(World *w, int i)
{
    const Body *b = &w->body[i];
    Vec v[MAX_SIDES];
    int count = body_outline(b, v);
    for (int k = 0; k < count; k++) { // vertici del corpo dentro il livello
        int tx = FX_INT(v[k].x) >> 3, ty = FX_INT(v[k].y) >> 3;
        if (!world_solid(w, tx, ty)) continue;
        int32_t fx = v[k].x - FX(tx * TILE), fy = v[k].y - FX(ty * TILE), best = FX(100);
        Vec n = { 0, 0 };
        if (!world_solid(w, tx, ty - 1) && fy < best) { best = fy; n = (Vec){ 0, FX(1) }; }
        if (ty + 1 < MAP_H && !world_solid(w, tx, ty + 1) && FX(TILE) - fy < best) { best = FX(TILE) - fy; n = (Vec){ 0, -FX(1) }; }
        if (!world_solid(w, tx - 1, ty) && fx < best) { best = fx; n = (Vec){ FX(1), 0 }; }
        if (!world_solid(w, tx + 1, ty) && FX(TILE) - fx < best) { best = FX(TILE) - fx; n = (Vec){ -FX(1), 0 }; }
        for (int dy = -1; best == FX(100) && dy <= 1; dy += 2) // punta nell'angolo tra due pareti: si esce in diagonale
            for (int dx = -1; dx <= 1; dx += 2) {
                if (best < FX(100) || (dy > 0 && ty + 1 >= MAP_H) || world_solid(w, tx + dx, ty + dy)) continue;
                add_contact(w, i, -1, 80 + k, v[k], (Vec){ -dx * FX(1), 0 }, dx < 0 ? fx : FX(TILE) - fx);
                best = dy < 0 ? fy : FX(TILE) - fy; n = (Vec){ 0, -dy * FX(1) };
            }
        for (int up = 2; best == FX(100) && up < 5; up++) // sepolto in profondità: risale verso l'aria
            if (!world_solid(w, tx, ty - up)) { best = fy + FX((up - 1) * TILE); n = (Vec){ 0, FX(1) }; }
        if (best < FX(100)) add_contact(w, i, -1, k, v[k], n, best);
    }
    int32_t ex, ey;
    body_extent(b, &ex, &ey);
    int x0 = (FX_INT(b->pos.x - ex) >> 3) - 1, x1 = (FX_INT(b->pos.x + ex) >> 3) + 1;
    int y0 = (FX_INT(b->pos.y - ey) >> 3) - 1, y1 = (FX_INT(b->pos.y + ey) >> 3) + 1;
    for (int ty = y0; ty <= y1; ty++) // spigoli convessi del livello dentro il corpo
        for (int tx = x0; tx <= x1; tx++) {
            if (!world_solid(w, tx, ty)) continue;
            for (int k = 0; k < 4; k++) {
                int dx = k & 1 ? 1 : -1, dy = k & 2 ? 1 : -1;
                if (world_solid(w, tx + dx, ty) || world_solid(w, tx, ty + dy)) continue;
                Vec c = { FX((tx + (k & 1)) * TILE), FX((ty + (k >> 1)) * TILE) }, l = to_local(b, c);
                if (b->sides) {
                    int32_t dist;
                    int side = far_side(b, l, &dist);
                    if (dist < 0) add_contact(w, i, -1, 8 + ((tx * 3 + ty * 7 + k) & 63), c, rotate(b, b->nrm[side]), -dist);
                    continue;
                }
                int32_t px = b->hw - absx(l.x), py = b->hh - absx(l.y);
                if (px <= 0 || py <= 0) continue;
                Vec ln = px < py ? (Vec){ l.x < 0 ? -FX(1) : FX(1), 0 } : (Vec){ 0, l.y < 0 ? -FX(1) : FX(1) };
                Vec n = rotate(b, ln);
                add_contact(w, i, -1, 4 + ((tx * 3 + ty * 7 + k) & 63), c, n, px < py ? px : py);
            }
        }
}

HOT static void collide_boxes(World *w, int ia, int ib)
{
    const Body *a = &w->body[ia], *b = &w->body[ib];
    Vec d = sub(b->pos, a->pos), best_n = { 0, 0 };
    int32_t best = FX(1000);
    int face = 0;
    for (int k = 0; k < 4; k++) {
        const Body *r = k < 2 ? a : b, *o = k < 2 ? b : a;
        Vec n = rotate(r, k & 1 ? (Vec){ 0, FX(1) } : (Vec){ FX(1), 0 });
        Vec ox = axis_x(o), oy = { -ox.y, ox.x };
        int32_t dist = vdot(d, n);
        int32_t pen = (k & 1 ? r->hh : r->hw) + fxmul(o->hw, absx(vdot(ox, n))) + fxmul(o->hh, absx(vdot(oy, n))) - absx(dist);
        if (pen <= 0) return;
        // Preferenza per la faccia già scelta: evita che l'asse oscilli tra due valori simili.
        if (pen + (k ? FX(0.1) : 0) < best) { best = pen; face = k; best_n = dist < 0 ? (Vec){ -n.x, -n.y } : n; }
    }
    const Body *ref = face < 2 ? a : b, *inc = face < 2 ? b : a;
    Vec n = face < 2 ? best_n : (Vec){ -best_n.x, -best_n.y }; // esce dal corpo di riferimento
    // Faccia incidente: quella più opposta alla normale.
    Vec v[4], ix = axis_x(inc), iy = { -ix.y, ix.x };
    body_corners(inc, v);
    int32_t dx = vdot(ix, n), dy = vdot(iy, n);
    int e = absx(dx) > absx(dy) ? (dx > 0 ? 3 : 1) : (dy > 0 ? 0 : 2);
    Vec p[2] = { v[e], v[(e + 1) & 3] };
    Vec t = { -n.y, n.x };
    int32_t side = face & 1 ? ref->hw : ref->hh, front = vdot(ref->pos, n) + (face & 1 ? ref->hh : ref->hw);
    int32_t tc = vdot(ref->pos, t);
    for (int s = -1; s <= 1; s += 2) { // ritaglia il segmento sui fianchi
        int32_t d0 = s * (vdot(p[0], t) - tc) - side, d1 = s * (vdot(p[1], t) - tc) - side;
        if (d0 > 0 && d1 > 0) return;
        if ((d0 > 0) != (d1 > 0)) {
            int32_t f = (int32_t)((int64_t)d0 * FX(1) / (d0 - d1));
            Vec m = { p[0].x + fxmul(p[1].x - p[0].x, f), p[0].y + fxmul(p[1].y - p[0].y, f) };
            p[d0 > 0 ? 0 : 1] = m;
        }
    }
    for (int k = 0; k < 2; k++) {
        int32_t pen = front - vdot(p[k], n);
        if (pen > 0) add_contact(w, ia, ib, face << 3 | e << 1 | k, p[k], best_n, pen);
    }
}

// Vertici (relativi a o) e normali nel livello, per qualunque corpo con i lati.
static int poly_world(const Body *b, Vec o, Vec v[MAX_SIDES], Vec n[MAX_SIDES])
{
    int count = body_outline(b, v);
    for (int i = 0; i < count; i++) v[i] = sub(v[i], o);
    if (b->sides) for (int i = 0; i < count; i++) n[i] = rotate(b, b->nrm[i]);
    else {
        Vec x = axis_x(b);
        n[0] = (Vec){ x.y, -x.x }; n[1] = x; n[2] = (Vec){ -x.y, x.x }; n[3] = (Vec){ -x.x, -x.y };
    }
    return count;
}
HOT static void collide_polys(World *w, int ia, int ib)
{
    Vec v[2][MAX_SIDES], nr[2][MAX_SIDES];
    int count[2] = { poly_world(&w->body[ia], w->body[ia].pos, v[0], nr[0]), poly_world(&w->body[ib], w->body[ia].pos, v[1], nr[1]) };
    int32_t best = -FX(1000);
    int ref = 0, face = 0;
    for (int r = 0; r < 2; r++)
        for (int i = 0; i < count[r]; i++) { // asse di minima compenetrazione
            int32_t low = FX(1000);
            for (int k = 0; k < count[!r]; k++) {
                int32_t d = vdot(nr[r][i], sub(v[!r][k], v[r][i]));
                if (d < low) low = d;
            }
            if (low >= 0) return;
            if (low > best + (r || i ? FX(0.1) : 0)) { best = low; ref = r; face = i; }
        }
    Vec n = nr[ref][face], *o = v[!ref];
    int e = 0;
    int32_t low = FX(2);
    for (int i = 0; i < count[!ref]; i++) { int32_t d = vdot(nr[!ref][i], n); if (d < low) { low = d; e = i; } }
    Vec p[2] = { o[e], o[(e + 1) % count[!ref]] }, a = v[ref][face], b = v[ref][(face + 1) % count[ref]], t = { -n.y, n.x };
    for (int s = 0; s < 2; s++) { // ritaglia il segmento sui fianchi
        int32_t d0 = s ? vdot(sub(p[0], b), t) : -vdot(sub(p[0], a), t), d1 = s ? vdot(sub(p[1], b), t) : -vdot(sub(p[1], a), t);
        if (d0 > 0 && d1 > 0) return;
        if ((d0 > 0) != (d1 > 0)) {
            int32_t f = (int32_t)((int64_t)d0 * FX(1) / (d0 - d1));
            p[d0 > 0 ? 0 : 1] = (Vec){ p[0].x + fxmul(p[1].x - p[0].x, f), p[0].y + fxmul(p[1].y - p[0].y, f) };
        }
    }
    Vec out = ref ? (Vec){ -n.x, -n.y } : n, c = w->body[ia].pos; // da a verso b
    for (int k = 0; k < 2; k++) {
        int32_t pen = -vdot(sub(p[k], a), n);
        if (pen > 0) add_contact(w, ia, ib, ref << 7 | face << 4 | e << 1 | k, (Vec){ p[k].x + c.x, p[k].y + c.y }, out, pen);
    }
}

HOT static void find_contacts(World *w)
{
    static Contact old[MAX_CONTACTS];
    int n_old = w->contacts;
    memcpy(old, w->contact, n_old * sizeof *old);
    w->contacts = 0;
    for (int i = 0; i < MAX_BODIES; i++) {
        Body *a = &w->body[i];
        if (!a->active) continue;
        if (a->inv_m || a->inv_i) { if (a->circle) collide_circle_level(w, i); else collide_box_level(w, i); }
        int32_t ax, ay;
        body_extent(a, &ax, &ay);
        for (int j = i + 1; j < MAX_BODIES; j++) {
            Body *b = &w->body[j];
            if (!b->active || !(a->inv_m | b->inv_m)) continue; // perni e membrane tra loro non si urtano
            int32_t bx, by;
            body_extent(b, &bx, &by);
            if (absx(a->pos.x - b->pos.x) >= ax + bx || absx(a->pos.y - b->pos.y) >= ay + by) continue;
            Vec n, p;
            int32_t pen;
            if (b->circle) { if ((pen = body_hit_circle(a, b->pos, b->hw, &n, &p))) add_contact(w, i, j, 0, p, n, pen); }
            else if (a->circle) { if ((pen = body_hit_circle(b, a->pos, a->hw, &n, &p))) add_contact(w, i, j, 0, p, (Vec){ -n.x, -n.y }, pen); }
            else if (a->sides || b->sides) collide_polys(w, i, j);
            else collide_boxes(w, i, j);
        }
    }
    for (int i = 0; i < w->contacts; i++) // gli impulsi del passo precedente stabilizzano le pile
        for (int k = 0; k < n_old; k++)
            if (old[k].a == w->contact[i].a && old[k].b == w->contact[i].b && old[k].feature == w->contact[i].feature) {
                w->contact[i].pn = old[k].pn; w->contact[i].pt = old[k].pt;
                old[k].a = -2; // ogni impulso si riusa una volta sola
                break;
            }
}

static Vec relative(const Body *a, const Body *b, Vec ra, Vec rb)
{
    Vec va = velocity_r(a, ra), vb = b ? velocity_r(b, rb) : (Vec){ 0, 0 };
    return sub(vb, va);
}
static void apply(Body *a, Body *b, Vec ra, Vec rb, Vec j)
{
    impulse_r(a, ra, (Vec){ -j.x, -j.y });
    if (b) impulse_r(b, rb, j);
}

HOT static void solve(World *w)
{
    for (int i = 0; i < w->contacts; i++) {
        Contact *c = &w->contact[i];
        Body *a = &w->body[c->a], *b = c->b < 0 ? NULL : &w->body[c->b];
        Vec ra = sub(c->p, a->pos), rb = b ? sub(c->p, b->pos) : ra, t = { -c->n.y, c->n.x };
        int32_t kn = response_r(a, ra, c->n) + (b ? response_r(b, rb, c->n) : 0);
        int32_t kt = response_r(a, ra, t) + (b ? response_r(b, rb, t) : 0);
        c->mass_n = kn > 16 ? (int32_t)((1ll << 32) / kn) : 0;
        c->mass_t = kt > 16 ? (int32_t)((1ll << 32) / kt) : 0;
        // Senza terreno marcato l'attrito è la media; il ghiaccio vince sempre.
        int32_t fa = a->friction, fb = b ? b->friction : FX(0.6);
        c->friction = fa < FX(0.1) || fb < FX(0.1) ? (fa < fb ? fa : fb) : (fa + fb) / 2;
        int32_t over = c->pen > SLOP ? c->pen - SLOP : 0;
        c->bias = over * 5; // ~0.3 px/frame per px di compenetrazione, 16 bit
        if (c->bias > V16(1.5)) c->bias = V16(1.5);
        int32_t e = b && b->bounce > a->bounce ? b->bounce : a->bounce;
        int32_t vn = vdot(relative(a, b, ra, rb), c->n);
        if (e && vn < -V16(0.6) && fxmul(-vn, e) > c->bias) c->bias = fxmul(-vn, e);
        if (vn > V16(0.3)) c->pn = c->pt = 0; // si stanno già separando: non frenare il rimbalzo
    }
    // Solo dopo aver letto tutte le velocità: gli impulsi riusati non devono contare come urti.
    for (int i = 0; i < w->contacts; i++) {
        Contact *c = &w->contact[i];
        Body *a = &w->body[c->a], *b = c->b < 0 ? NULL : &w->body[c->b];
        Vec ra = sub(c->p, a->pos), rb = b ? sub(c->p, b->pos) : ra, t = { -c->n.y, c->n.x };
        Vec j = { fxmul(c->n.x, c->pn) + fxmul(t.x, c->pt), fxmul(c->n.y, c->pn) + fxmul(t.y, c->pt) };
        apply(a, b, ra, rb, j);
    }
    int iterations = w->contacts > 28 ? ITERATIONS - 2 : ITERATIONS; // con molte pile vale di più la fluidità
    for (int it = 0; it < iterations; it++)
        for (int i = 0; i < w->contacts; i++) {
            Contact *c = &w->contact[i];
            Body *a = &w->body[c->a], *b = c->b < 0 ? NULL : &w->body[c->b];
            Vec ra = sub(c->p, a->pos), rb = b ? sub(c->p, b->pos) : ra, t = { -c->n.y, c->n.x };
            int32_t d = mul16(c->bias - vdot(relative(a, b, ra, rb), c->n), c->mass_n), old = c->pn;
            c->pn = clampx(d, MAX_IMPULSE) + old;
            if (c->pn < 0) c->pn = 0;
            if (c->pn > MAX_IMPULSE) c->pn = MAX_IMPULSE;
            d = c->pn - old;
            apply(a, b, ra, rb, (Vec){ fxmul(c->n.x, d), fxmul(c->n.y, d) });
            d = mul16(-vdot(relative(a, b, ra, rb), t), c->mass_t); old = c->pt;
            c->pt = clampx(old + clampx(d, MAX_IMPULSE), fxmul(c->pn, c->friction));
            d = c->pt - old;
            apply(a, b, ra, rb, (Vec){ fxmul(t.x, d), fxmul(t.y, d) });
        }
}

void world_step(World *w)
{
    for (int s = 0; s < SUBSTEPS; s++) {
        for (int i = 0; i < MAX_BODIES; i++) {
            Body *b = &w->body[i];
            if (b->active && b->inv_m) b->vel.y += b->gravity / SUBSTEPS;
        }
        find_contacts(w);
        solve(w);
        for (int i = 0; i < MAX_BODIES; i++) {
            Body *b = &w->body[i];
            if (!b->active) continue;
            b->vel.x = clampx(b->vel.x - b->vel.x / 512, MAX_SPEED);
            b->vel.y = clampx(b->vel.y - b->vel.y / 512, MAX_SPEED);
            b->w = clampx(b->w - b->w / 128, MAX_SPIN);
            if (absx(b->vel.x) < 200 && absx(b->vel.y) < 200 && absx(b->w) < 300) { b->vel = (Vec){ 0, 0 }; b->w = 0; }
            b->pos.x += b->vel.x / (16 * SUBSTEPS);
            b->pos.y += b->vel.y / (16 * SUBSTEPS);
            if (b->w) {
                int32_t dw = b->w / SUBSTEPS;
                int32_t c = b->c - (int32_t)(((int64_t)b->s * dw) >> 20), sn = b->s + (int32_t)(((int64_t)b->c * dw) >> 20);
                int32_t k = (int32_t)((3 * (1ll << 20) - (((int64_t)c * c + (int64_t)sn * sn) >> 20)) / 2);
                b->c = (int32_t)(((int64_t)c * k) >> 20); b->s = (int32_t)(((int64_t)sn * k) >> 20);
            }
        }
    }
}
