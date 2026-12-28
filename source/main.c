#include "graphics.h"
#include "assets_proc.h"
#include "game_world.h"

#include <io/pad.h>
#include <sysutil/sysutil.h>
#include <sys/time.h>
#include <unistd.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static volatile int g_running = 1;
static volatile int g_xmb_paused = 0;

static void sysutil_callback(u64 status, u64 param, void *usrdata) {
    (void)param;
    (void)usrdata;
    if (status == SYSUTIL_EXIT_GAME) g_running = 0;
    else if (status == SYSUTIL_MENU_OPEN) g_xmb_paused = 1;
    else if (status == SYSUTIL_MENU_CLOSE) g_xmb_paused = 0;
}

static double wall_seconds(void) {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return (double)tv.tv_sec + (double)tv.tv_usec / 1000000.0;
}

static float stick_axis(unsigned int raw) {
    float v = ((float)raw - 128.0f) / 127.0f;
    if (v > 1.0f) v = 1.0f;
    if (v < -1.0f) v = -1.0f;
    if (v > -0.17f && v < 0.17f) v = 0.0f;
    return v;
}

static u32 read_pad_state(int port, padData *pd, WorldInput *in) {
    u32 down = 0;
    memset(pd, 0, sizeof(*pd));
    if (port >= 0) ioPadGetData((u32)port, pd);
    if (pd->BTN_UP) down |= IN_UP;
    if (pd->BTN_DOWN) down |= IN_DOWN;
    if (pd->BTN_LEFT) down |= IN_LEFT;
    if (pd->BTN_RIGHT) down |= IN_RIGHT;
    if (pd->BTN_L1) down |= IN_L1;
    if (pd->BTN_R1 || pd->PRE_R1 > 25) down |= IN_R1;
    if (pd->BTN_L2 || pd->PRE_L2 > 25) down |= IN_L2;
    if (pd->BTN_R2 || pd->PRE_R2 > 25) down |= IN_R2;
    if (pd->BTN_CROSS) down |= IN_CROSS;
    if (pd->BTN_CIRCLE) down |= IN_CIRCLE;
    if (pd->BTN_TRIANGLE) down |= IN_TRIANGLE;
    if (pd->BTN_SQUARE) down |= IN_SQUARE;
    if (pd->BTN_L3) down |= IN_L3;
    if (pd->BTN_R3) down |= IN_R3;
    if (pd->BTN_START) down |= IN_START;
    if (pd->BTN_SELECT) down |= IN_SELECT;

    in->down = down;
    in->move_x = stick_axis(pd->ANA_L_H);
    in->move_y = -stick_axis(pd->ANA_L_V);
    in->look_x = stick_axis(pd->ANA_R_H);
    in->look_y = -stick_axis(pd->ANA_R_V);
    return down;
}

static int first_connected_port(void) {
    padInfo info;
    int i;
    memset(&info, 0, sizeof(info));
    if (ioPadGetInfo(&info) < 0) return -1;
    for (i = 0; i < 7; ++i) if (info.status[i]) return i;
    return -1;
}

static void update_title_camera(World *w, float t) {
    float a = t * 0.075f;
    w->cam.eye_x = sinf(a) * 7.4f;
    w->cam.eye_y = 2.7f + sinf(t * 0.21f) * 0.35f;
    w->cam.eye_z = -1.2f + cosf(a) * 6.2f;
    w->cam.target_x = 0.0f;
    w->cam.target_y = 1.75f;
    w->cam.target_z = -3.4f;
    w->cam.fov = 52.0f;
    w->cam.shake = 0.0f;
}

static void set_rumble(int port, int *state, float amount) {
    padActParam act;
    int on = amount > 0.04f ? 1 : 0;
    if (port < 0 || on == *state) return;
    memset(&act, 0, sizeof(act));
    act.small_motor = on ? 1 : 0;
    act.large_motor = on ? (amount > 0.22f ? 180 : 90) : 0;
    ioPadSetActDirect((u32)port, &act);
    *state = on;
}

s32 main(s32 argc, const char *argv[]) {
    World *world;
    WorldInput input;
    GameScreen screen = SCREEN_TITLE;
    int title_sel = 0, active_port = -1, rumble_state = 0, title_stick_held = 0;
    u32 prev_buttons = 0;
    double prev_t, now;
    float global_time = 0.0f;

    (void)argc; (void)argv;
    padData paddata;

    world = (World *)malloc(sizeof(World));
    if (!world) return 1;
    world_init(world);

    sysUtilRegisterCallback(SYSUTIL_EVENT_SLOT0, sysutil_callback, NULL);
    ioPadInit(7);

    if (!graphics_init()) {
        graphics_shutdown();
        ioPadEnd();
        sysUtilUnregisterCallback(SYSUTIL_EVENT_SLOT0);
        free(world);
        return 1;
    }
    assets_audio_init();

    memset(&input, 0, sizeof(input));
    prev_t = wall_seconds();

    while (g_running) {
        float dt;
        int port;
        now = wall_seconds();
        dt = (float)(now - prev_t);
        prev_t = now;
        if (dt < 0.001f) dt = 0.001f;
        if (dt > 0.05f) dt = 0.05f;
        global_time += dt;

        port = first_connected_port();
        active_port = port;
        read_pad_state(port, &paddata, &input);
        input.pressed = input.down & ~prev_buttons;

        if (!g_xmb_paused) {
            if (screen == SCREEN_TITLE) {
                update_title_camera(world, global_time);
                if (input.pressed & IN_UP) { title_sel = (title_sel + 1) % 2; assets_audio_play(SFX_UI, 0.5f, 0.0f); }
                if (input.pressed & IN_DOWN) { title_sel = (title_sel + 1) % 2; assets_audio_play(SFX_UI, 0.5f, 0.0f); }
                if (fabsf(input.move_y) > 0.65f && !title_stick_held) { title_sel = (title_sel + 1) % 2; title_stick_held = 1; assets_audio_play(SFX_UI, 0.5f, 0.0f); }
                else if (fabsf(input.move_y) < 0.35f) title_stick_held = 0;
                if (input.pressed & IN_CROSS) {
                    if (title_sel == 0) {
                        world_init(world);
                        screen = SCREEN_PLAY;
                        assets_audio_play(SFX_PICKUP, 0.8f, 0.0f);
                    } else if (world_load_checkpoint(world)) {
                        screen = SCREEN_PLAY;
                        assets_audio_play(SFX_PICKUP, 0.8f, 0.0f);
                    } else {
                        world_set_message(world, "No checkpoint recorded yet.", 2.0f);
                        assets_audio_play(SFX_DRYFIRE, 0.7f, 0.0f);
                    }
                }
                assets_audio_set_ambience(0.17f);
            } else if (screen == SCREEN_PLAY) {
                if ((input.pressed & (IN_TRIANGLE | IN_SELECT | IN_START)) && world->ui_mode == WORLD_UI_NONE && world->grabbed_enemy < 0) {
                    screen = SCREEN_INVENTORY;
                    world->inv_inspect = 0;
                    world->inv_combine = -1;
                    world->rumble = 0.0f;
                    assets_audio_play(SFX_UI, 0.65f, 0.0f);
                } else {
                    world_update(world, &input, dt);
                    if (world->won) {
                        screen = SCREEN_VICTORY;
                        assets_audio_play(SFX_PUZZLE, 1.0f, 0.0f);
                    } else if (world->hp <= 0.0f) {
                        screen = SCREEN_DEAD;
                        assets_audio_play(SFX_HURT, 1.0f, 0.0f);
                    }
                }
                assets_audio_set_ambience(world->boss_awake && !world->boss_dead ? 0.38f : (world->hp < 35.0f ? 0.32f : 0.22f));
            } else if (screen == SCREEN_INVENTORY) {
                int close_inv = !world->inv_inspect && (input.pressed & (IN_TRIANGLE | IN_SELECT | IN_CIRCLE));
                if (close_inv) {
                    screen = SCREEN_PLAY;
                    world->inv_combine = -1;
                    world->inv_inspect = 0;
                    assets_audio_play(SFX_UI, 0.5f, 0.0f);
                } else {
                    world_update_inventory(world, &input, dt);
                }
                assets_audio_set_ambience(0.13f);
            } else if (screen == SCREEN_DEAD) {
                if (input.pressed & IN_CROSS) {
                    if (!world_load_checkpoint(world)) world_init(world);
                    screen = SCREEN_PLAY;
                    assets_audio_play(SFX_PICKUP, 0.75f, 0.0f);
                } else if (input.pressed & IN_CIRCLE) {
                    world_init(world);
                    screen = SCREEN_TITLE;
                    title_sel = 0;
                    assets_audio_play(SFX_UI, 0.6f, 0.0f);
                }
                assets_audio_set_ambience(0.11f);
            } else if (screen == SCREEN_VICTORY) {
                if (input.pressed & IN_CROSS) {
                    world_init(world);
                    screen = SCREEN_PLAY;
                    assets_audio_play(SFX_PICKUP, 0.9f, 0.0f);
                } else if (input.pressed & IN_CIRCLE) {
                    world_init(world);
                    screen = SCREEN_TITLE;
                    title_sel = 0;
                    assets_audio_play(SFX_UI, 0.6f, 0.0f);
                }
                assets_audio_set_ambience(0.16f);
            }
        }

        set_rumble(port, &rumble_state, (screen == SCREEN_PLAY && !g_xmb_paused) ? world->rumble : 0.0f);
        assets_audio_update();
        graphics_render(world, screen, global_time, title_sel);
        prev_buttons = input.down;
        usleep(1000);
    }

    set_rumble(active_port, &rumble_state, 0.0f);
    assets_audio_shutdown();
    graphics_shutdown();
    ioPadEnd();
    sysUtilUnregisterCallback(SYSUTIL_EVENT_SLOT0);
    free(world);
    return 0;
}
