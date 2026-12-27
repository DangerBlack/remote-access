#include "game.h"
#include "hud.h"
#include "scene.h"
#include <gl2d.h>
#include <nds.h>

static Game g;
#ifdef PROFILE
volatile int profile_lines, profile_game, profile_scene;
static int lines(void) { return (REG_VCOUNT - 192 + 263) % 263; }
#endif

static int sound_id = -1, sound_left;
static void beep(int freq, int frames, int duty)
{
    if (sound_id >= 0) soundKill(sound_id);
    sound_id = soundPlayPSG(duty, freq, 70, 64);
    sound_left = frames;
}
static void play_events(uint32_t e)
{
    if (sound_id >= 0 && --sound_left <= 0) { soundKill(sound_id); sound_id = -1; }
    if (e & EV_WIN) beep(1318, 30, DutyCycle_50);
    else if (e & EV_DEATH) beep(110, 16, DutyCycle_25);
    else if (e & EV_TURRET_DEAD) beep(880, 24, DutyCycle_12);
    else if (e & EV_PICKUP) beep(1175, 20, DutyCycle_25);
    else if (e & EV_SWITCH) beep(660, 10, DutyCycle_12);
    else if (e & EV_CHECKPOINT) beep(988, 12, DutyCycle_50);
    else if (e & EV_REFLECT) beep(1500, 5, DutyCycle_25);
    else if (e & EV_SHOOT) beep(300, 6, DutyCycle_12);
    else if (e & EV_BOUNCE) beep(520, 6, DutyCycle_50);
    else if (e & EV_ERROR) beep(150, 8, DutyCycle_50);
    else if (e & EV_BUILD) beep(700, 4, DutyCycle_25);
    else if (e & EV_ERASE) beep(400, 4, DutyCycle_25);
    else if (e & EV_SELECT) beep(900, 2, DutyCycle_50);
    else if (e & EV_JUMP) beep(340, 4, DutyCycle_50);
}

#ifdef REPLAY
// Rigioca una partita registrata dal bot: serve a provare la ROM vera nell'emulatore.
#include "replay_data.h"
volatile int replay_frame, replay_won, replay_deaths;
static bool next_input(Input *in)
{
    if (replay_frame >= replay_length) return false;
    const int16_t *r = replay[replay_frame++];
    *in = (Input){ .left = r[0] & 1, .right = r[0] & 2, .jump_held = r[0] & 4, .jump_pressed = r[0] & 8, .touch = r[0] & 16,
                   .pin = r[0] & 32, .clear = r[0] & 64, .cycle = r[1], .tx = r[2], .ty = r[3] };
    return true;
}
#else
static void read_input(Input *in, u32 held, u32 down)
{
    const u32 jump = KEY_UP | KEY_X | KEY_B;
    *in = (Input){
        .left = held & (KEY_LEFT | KEY_Y), .right = held & (KEY_RIGHT | KEY_A),
        .jump_pressed = down & jump, .jump_held = held & jump,
        .clear = down & KEY_SELECT, .pin = down & KEY_DOWN, .cycle = (down & KEY_R ? 1 : 0) - (down & KEY_L ? 1 : 0),
    };
    static int last_x, last_y;
    static bool valid;
    if (!(held & KEY_TOUCH)) { valid = false; return; }
    touchPosition t;
    touchRead(&t);
    // A volte il pennino che si alza produce una lettura nulla: vale l'ultima buona.
    if (t.rawx && t.rawy) { last_x = t.px; last_y = t.py; valid = true; }
    if (!valid) return;
    in->touch = true; in->tx = last_x; in->ty = last_y;
}
#endif

static void start_sector(Progress p)
{
    game_init(&g, p);
    hud_init();
}

int main(void)
{
    videoSetMode(MODE_0_3D);
    videoSetModeSub(MODE_5_2D);
    vramSetBankC(VRAM_C_SUB_BG);
    int bg = bgInitSub(3, BgType_Bmp8, BgSize_B8_256x256, 0, 0);
    dmaCopy(hud_palette, BG_PALETTE_SUB, sizeof hud_palette);
    lcdMainOnBottom();   // il gioco sta sullo schermo touch
    glScreen2D();
    glClearColor(1, 1, 3, 31);
    soundEnable();
    glEnable(GL_BLEND);

    // Finché non c'è un salvataggio, dal menu si entra in qualsiasi settore.
    Progress progress = { .unlocked = level_count - 1 };
#ifdef REPLAY
    progress = replay_progress;
#endif
    bool menu = false;
    int selected = 0, win_timer = 0;
    start_sector(progress);

    while (1) {
        scanKeys();
        u32 down = keysDown();
        Input in = { 0 };
#ifdef REPLAY
        (void)down; (void)menu; (void)selected; (void)win_timer;
        if (next_input(&in)) {
            game_update(&g, &in);
            scene_update(&g);
            replay_won = g.won; replay_deaths = g.deaths;
        }
#else
        if (down & KEY_START) { menu = !menu; selected = g.progress.sector; game_cancel_stroke(&g); }
        if (menu) {
            if (down & KEY_DOWN && selected < g.progress.unlocked) selected++;
            if (down & KEY_UP && selected > 0) selected--;
            if (down & KEY_A) { progress = g.progress; progress.sector = selected; start_sector(progress); menu = false; win_timer = 0; }
        } else {
            read_input(&in, keysHeld(), down);
            game_update(&g, &in);
            scene_update(&g);
        }
        if (!menu && g.won && ++win_timer > 120) {
            win_timer = 0;
            progress = g.progress;
            if (progress.sector + 1 < level_count) progress.sector++;
            if (progress.sector > progress.unlocked) progress.unlocked = progress.sector;
            start_sector(progress);
        }
#endif
#ifdef PROFILE
        int t0 = lines();
#endif
        scene_draw(&g);
#ifdef PROFILE
        int t1 = lines();
#endif
        if (menu) hud_menu(&g, selected); else hud_draw(&g);
        glFlush(0);
        play_events(menu ? 0 : g.events);
#ifdef PROFILE
        profile_lines = REG_VCOUNT;
        profile_game = t0; profile_scene = t1;
#endif
        swiWaitForVBlank();
        DC_FlushRange(hud_pixels, sizeof hud_pixels);
        dmaCopy(hud_pixels, bgGetGfxPtr(bg), sizeof hud_pixels);
    }
}
