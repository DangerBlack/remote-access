// Logica di gioco in virgola fissa, senza dipendenze dall'hardware del DS.
#ifndef GAME_H
#define GAME_H
#include "physics.h"

enum { SCREEN_W = 256, SCREEN_H = 192, TOOLBAR_H = 16 };
enum { MAX_OWNED = 8, MEMORY_BASE = 160, BAR_MIN = 12, BAR_MAX = 64, SHAPE_MIN = 12, SHAPE_MAX = 40 };
enum { MAX_ENTITIES = 24, MAX_BULLETS = 4, MAX_GROUPS = 10, MAX_JAMS = 4, MAX_STROKE = 64, AIM_FRAMES = 60, ICE_FRAMES = 720, HOVER_FRAMES = 60 };

typedef enum { T_EMPTY, T_SOLID, T_HAZARD, T_READONLY, T_CHECKPOINT, T_GOAL, T_FIELD, T_GRATE, T_SCAN, T_DOOR } Tile; // T_DOOR + gruppo
typedef enum { M_RUBBER, M_POLYMER, M_METAL, M_ICE, M_AEROGEL, M_COUNT } Material;
typedef enum { TURRET_IDLE, TURRET_AIM, TURRET_COOLDOWN, TURRET_DEAD } TurretState;
typedef enum { ERR_NONE, ERR_LIMIT, ERR_MEMORY, ERR_READONLY, ERR_BLOCKED, ERR_PLAYER, ERR_JAMMED, ERR_SHORT, ERR_PIN_BAR, ERR_THIN } BuildError;
typedef enum { E_NONE, E_TURRET, E_LASER, E_PLATE, E_TERMINALS, E_RECEIVER, E_LIBRARY, E_RAM, E_PIN, E_BUTTON, E_DISPENSER, E_FAN } EntityType;

enum { // eventi del frame, per suoni ed effetti
    EV_JUMP = 1, EV_BOUNCE = 2, EV_BUILD = 4, EV_ERASE = 8, EV_ERROR = 16, EV_SHOOT = 32, EV_REFLECT = 64,
    EV_TURRET_DEAD = 128, EV_DEATH = 256, EV_CHECKPOINT = 512, EV_WIN = 1024, EV_PICKUP = 2048, EV_SWITCH = 4096, EV_SELECT = 8192
};

typedef struct { const char *name; int32_t density, friction, bounce, cost; int hp; } MaterialInfo;
extern const MaterialInfo materials[M_COUNT];

typedef struct {
    uint8_t type, group, dir, w;
    bool on;                 // attivatore acceso, oppure oggetto già raccolto
    int32_t need, load;      // massa richiesta e presente sul pulsante, 16 bit
    Vec pos, pos2, aim;      // pos2: fine del raggio o secondo terminale
    int state, timer;
    int delay, body;         // erogatore: attesa prima del lancio, corpo lanciato + 1
} Entity;

typedef struct { int x0, x1; uint8_t mask; } Jam; // colonne in cui certi materiali non si compilano

typedef struct { bool active, reflected; Vec pos, vel; int life; } Bullet;

typedef struct { // ciò che resta tra un settore e l'altro
    uint8_t materials, sector, unlocked;
    bool pin;
    uint32_t ram;            // un bit per settore
} Progress;

typedef struct {
    bool left, right, jump_pressed, jump_held, clear, pin;
    int cycle;               // -1 / +1: materiale precedente o successivo
    bool touch;
    int tx, ty;              // coordinate dello schermo inferiore
} Input;

typedef struct {
    World world;             // corpi e celle solide
    uint8_t map[MAP_H][MAP_W];
    int map_w;
    Entity ent[MAX_ENTITIES];
    bool group_on[MAX_GROUPS], group_used[MAX_GROUPS];
    Jam jams[MAX_JAMS];
    Bullet bullets[MAX_BULLETS];
    Vec pos, vel;            // centro del personaggio, 12 bit
    int32_t carry;           // velocità del corpo su cui si sta
    bool on_ground, jumping, facing_left, on_ice;
    int coyote, jump_buffer, squash;
    Material material; bool pin_tool;
    int memory, memory_max, owned;
    bool drawing; Vec stroke[MAX_STROKE]; int strokes;
    Vec checkpoint;
    bool unseen; // appena rinati: le torrette ignorano chi non si è ancora mosso
    int cam_x, look, hitstop, deaths, frames, error_timer, pickup_timer, lost_timer;
    EntityType pickup; int pickup_arg;
    BuildError error;
    bool won;
    uint32_t events;
    Progress progress;
} Game;

void game_init(Game *g, Progress progress); // carica progress.sector
void game_update(Game *g, const Input *in);
bool game_tile_solid(const Game *g, int tx, int ty); // per il personaggio
bool game_loose_body(const Game *g, int i); // cassa del livello, spostabile e non lanciata da un erogatore
void game_give_up(Game *g); // si torna al checkpoint
bool game_usable(const Game *g, int material); // no se è disturbato dove sta il personaggio o in tutta l'inquadratura
bool game_jammed(const Game *g, int32_t x, int material);
void game_cancel_stroke(Game *g);
BuildError game_plan(const Game *g, Body *out);      // forma che nascerebbe dal tratto corrente

// Settori
typedef enum { OP_END, OP_FILL, OP_START, OP_ENTITY, OP_CRATE, OP_BALL, OP_SEESAW, OP_JAM } LevelOp;
typedef struct { uint8_t op, x, y, x2, y2, kind, group, arg; } LevelItem;
typedef struct { const char *name, *hint, *hint2; int width; const LevelItem *items; uint8_t materials; bool pin; } Level; // materials, pin: dotazione minima all'ingresso
extern const Level levels[];
extern const int level_count;
#endif
