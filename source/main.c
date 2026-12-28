#include "app.h"
#include "hud.h"
#include "lang.h"
#include "voices.h"
#include "music.h"
#include "save.h"
#include "scene.h"
#include <gl2d.h>
#include <nds.h>

static Game g;
static App app;
#ifdef SAVE_TEST
volatile int force_win;
#endif
#ifdef PROFILE
volatile int profile_lines, profile_game, profile_scene;
static int lines(void) { return (REG_VCOUNT - 192 + 263) % 263; }
#endif

// Canali fissi: 8-11 e 14 alla musica, 13 agli effetti. Il DS divide per 8 la frequenza dei toni.
enum { SFX = 13 };
static int sound_left;
static void beep(int freq, int frames, int duty)
{
    soundPlayPSGChannel(SFX, duty, freq * 8, 60, 64);
    sound_left = frames;
}
static const int channel[VOICES] = { 8, 9, 10, 11, 14 };
static void music_init(void)
{
    static const DutyCycle duty[V_DRUMS] = { DutyCycle_25, DutyCycle_25, DutyCycle_12, DutyCycle_50 };
    static const int pan[V_DRUMS] = { 56, 84, 40, 64 };
    for (int v = 0; v < V_DRUMS; v++) soundPlayPSGChannel(channel[v], duty[v], 3520, 0, pan[v]);
    soundPlayNoiseChannel(channel[V_DRUMS], 3200, 0, 64);
}
static void music_update(void) // manda all'altro processore solo ciò che cambia
{
    static Voice sent[VOICES];
    // Un brano per settore; in pausa continua piano, nei menu c'è il suo.
    if (app.state == APP_PLAY) music_play(g.progress.sector + 1);
    else if (app.state <= APP_MENU || app.state == APP_CARD || app.state == APP_CHOICE || app.state == APP_ENDING) music_play(MUSIC_MENU);
    music_frame(app.state != APP_PLAY && app.state > APP_MENU && app.state != APP_CARD && app.state != APP_ENDING);
    for (int v = 0; v < VOICES; v++) {
        Voice n = music_voice[v];
        if (n.freq != sent[v].freq && n.volume) { soundSetFreq(channel[v], n.freq); sent[v].freq = n.freq; }
        if (n.volume != sent[v].volume) { soundSetVolume(channel[v], n.volume); sent[v].volume = n.volume; }
    }
}
static void play_events(uint32_t e)
{
    if (sound_left && !--sound_left) soundKill(SFX);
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
                   .clear = r[0] & 64, .cycle = r[1], .tx = r[2], .ty = r[3] };
    return true;
}
#else
static void read_input(Input *in, u32 held, u32 down)
{
    const u32 jump = KEY_UP | KEY_X | KEY_B;
    *in = (Input){
        .left = held & (KEY_LEFT | KEY_Y), .right = held & (KEY_RIGHT | KEY_A),
        .jump_pressed = down & jump, .jump_held = held & jump,
        .clear = down & KEY_SELECT, .cycle = (down & KEY_R ? 1 : 0) - (down & KEY_L ? 1 : 0),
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
    music_init();
    glEnable(GL_BLEND);

    app_init(&app);
#ifndef REPLAY
    swiWaitForVBlank();
    language = PersonalData->language == 4 ? LANG_IT : LANG_EN; // 4: DS in italiano. Poi vale la scelta salvata
    scanKeys();
    app.no_card = !save_open(&app);
    if ((keysHeld() & (KEY_L | KEY_R)) == (KEY_L | KEY_R)) app_unlock_all(&app); // per le prove: L+R all'accensione
#endif
#ifdef REPLAY
    game_init(&g, replay_progress);
    hud_init(); voice_reset();
    app.state = APP_PLAY;
#else
    bool pen_lock = false, pen_was = false; // il tocco che preme un pulsante non deve anche disegnare
#endif

    while (1) {
        scanKeys();
        Input in = { 0 };
        uint32_t events = 0;
#ifdef REPLAY
        if (next_input(&in)) {
            game_update(&g, &in);
            scene_update(&g);
            voice_update(&g);
            replay_won = g.won; replay_deaths = g.deaths;
        }
        events = g.events;
#else
        u32 down = keysDown();
        read_input(&in, keysHeld(), down);
        AppState before = app.state;
        int focus = app.focus, selected = app.selected;
        app_update(&app, &g, &(UiInput){ .up = down & KEY_UP, .down = down & KEY_DOWN, .a = down & KEY_A, .b = down & KEY_B, .start = down & KEY_START,
                                         .tap = in.touch && !pen_was, .tx = in.tx, .ty = in.ty });
        pen_was = in.touch;
        if (app.save && !app.no_card) app.no_card = !save_write(&app);
#ifdef SAVE_TEST
        if (force_win) { force_win = 0; g.won = true; }
#endif
        if (app.new_sector) { hud_init(); voice_reset(); }
        if (app.state != before) pen_lock = true;
        else if (app.state == APP_PLAY) {
            if (!in.touch) pen_lock = false;
            if (pen_lock) in.touch = false;
            game_update(&g, &in);
            scene_update(&g);
            voice_update(&g);
            events = g.events;
        }
        if (app.state != before || focus != app.focus || selected != app.selected) events = EV_SELECT;
#endif
#ifdef PROFILE
        int t0 = lines();
#endif
        if (app.state == APP_PLAY) scene_draw(&g); else scene_screen(&app, &g);
#ifdef PROFILE
        int t1 = lines();
#endif
        if (app.state == APP_PLAY) hud_draw(&g); else hud_screen(&app, &g);
        glFlush(0);
        play_events(events);
        music_update();
#ifdef PROFILE
        profile_lines = REG_VCOUNT;
        profile_game = t0; profile_scene = t1;
#endif
        swiWaitForVBlank();
        DC_FlushRange(hud_pixels, sizeof hud_pixels);
        dmaCopy(hud_pixels, bgGetGfxPtr(bg), sizeof hud_pixels);
    }
}
