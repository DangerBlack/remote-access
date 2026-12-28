// Corpi rigidi 2D in virgola fissa (impulsi sequenziali, come Box2D-lite).
#ifndef PHYSICS_H
#define PHYSICS_H
#include <stdbool.h>
#include <stdint.h>

#define FX_SHIFT 12
#define FX(x) ((int32_t)((x) * (1 << FX_SHIFT)))
#define FX_INT(x) ((x) >> FX_SHIFT)
#define V16(x) ((int32_t)((x) * 65536)) // velocità, masse e impulsi: 16 bit frazionari
static inline int32_t fxmul(int32_t a, int32_t b) { return (int32_t)(((int64_t)a * b) >> FX_SHIFT); }
static inline int32_t mul16(int32_t a, int32_t b) { return (int32_t)(((int64_t)a * b) >> 16); }

enum { TILE = 8, MAP_W = 128, MAP_H = 24 };
enum { MAX_BODIES = 20, MAX_CONTACTS = 72, MAX_SIDES = 6 };

typedef struct { int32_t x, y; } Vec;

typedef struct {
    bool active, circle;
    Vec pos;              // centro, 12 bit
    int32_t c, s;         // rotazione, 20 bit
    Vec vel;              // px/frame, 16 bit
    int32_t w;            // rad/frame, 20 bit
    int32_t hw, hh;       // semilati (cerchi: hw = raggio; poligoni: raggio esterno e interno), 12 bit
    uint8_t sides;        // 0: rettangolo o cerchio, altrimenti lati del poligono convesso
    Vec v[MAX_SIDES], nrm[MAX_SIDES]; // poligono: vertici in senso orario attorno al baricentro e normali dei lati
    int32_t mass, inv_m;  // 16 bit; inv_m = 0: bloccato in posizione
    int32_t inv_i;        // 24 bit; 0: non ruota
    int32_t gravity;      // 16 bit
    int32_t friction, bounce; // 12 bit
    // dati del gioco
    uint8_t material, hp, flash;
    bool owned, pinned;
    uint8_t lift; // frame in cui un aerogel lo sostiene ancora, anche se il contatto salta
    int cost, timer;
    Vec home;
} Body;

typedef struct {
    int8_t a, b;          // b = -1: livello
    uint8_t feature;
    Vec p, n;             // normale da a verso b
    int32_t pen, pn, pt, mass_n, mass_t, bias, friction;
} Contact;

typedef struct {
    Body body[MAX_BODIES];
    Contact contact[MAX_CONTACTS];
    int contacts;
    uint8_t solid[MAP_H][MAP_W];
} World;

uint32_t isqrt64(uint64_t v);
int32_t vlen(Vec v);
Vec normalize(Vec v);
int32_t vdot(Vec a, Vec b);
bool world_solid(const World *w, int tx, int ty);

void body_init(Body *b, bool circle, int32_t hw, int32_t hh, Vec pos, int32_t density);
void body_rotate_to(Body *b, Vec dir);
bool body_init_poly(Body *b, const Vec *pts, int n, int32_t density); // punti del livello, convessi e in senso orario
int body_outline(const Body *b, Vec out[MAX_SIDES]); // vertici nel livello; restituisce quanti sono
void body_extent(const Body *b, int32_t *ex, int32_t *ey); // simmetrico attorno al centro
void body_bounds(const Body *b, Vec *lo, Vec *hi);         // riquadro esatto nel livello
Vec body_velocity_at(const Body *b, Vec p);
void body_impulse(Body *b, Vec p, Vec impulse);
int32_t body_response(const Body *b, Vec p, Vec n); // inverso della massa vista dal punto, 16 bit
// Cerchio contro corpo: penetrazione (0 = nessuna), normale verso il cerchio, punto di contatto.
int32_t body_hit_circle(const Body *b, Vec c, int32_t radius, Vec *n, Vec *p);
void world_step(World *w);
#endif
