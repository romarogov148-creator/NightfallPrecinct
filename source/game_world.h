#ifndef NIGHTFALL_GAME_WORLD_H
#define NIGHTFALL_GAME_WORLD_H

#include <ppu-types.h>

#ifdef __cplusplus
extern "C" {
#endif

#define WORLD_ROOM_COUNT 5
#define WORLD_DOOR_COUNT 4
#define WORLD_MAX_BOXES 760
#define WORLD_MAX_PROPS 128
#define WORLD_MAX_PICKUPS 48
#define WORLD_MAX_ENEMIES 24
#define WORLD_MAX_PARTICLES 240

#define INV_COLS 6
#define INV_ROWS 4
#define INV_MAX_ITEMS 20

#define WORLD_UI_NONE 0
#define WORLD_UI_STATUE 1
#define WORLD_UI_SOCKET 2

enum {
    IN_UP = 1u << 0,
    IN_DOWN = 1u << 1,
    IN_LEFT = 1u << 2,
    IN_RIGHT = 1u << 3,
    IN_L1 = 1u << 4,
    IN_R1 = 1u << 5,
    IN_L2 = 1u << 6,
    IN_R2 = 1u << 7,
    IN_CROSS = 1u << 8,
    IN_CIRCLE = 1u << 9,
    IN_TRIANGLE = 1u << 10,
    IN_SQUARE = 1u << 11,
    IN_L3 = 1u << 12,
    IN_R3 = 1u << 13,
    IN_START = 1u << 14,
    IN_SELECT = 1u << 15
};

typedef enum {
    SCREEN_TITLE = 0,
    SCREEN_PLAY,
    SCREEN_INVENTORY,
    SCREEN_DEAD,
    SCREEN_VICTORY
} GameScreen;

typedef enum {
    IT_NONE = 0,
    IT_HANDGUN,
    IT_SHOTGUN,
    IT_KNIFE,
    IT_SPRAY,
    IT_HERB,
    IT_HERB_MIX,
    IT_PISTOL_AMMO,
    IT_SHELLS,
    IT_KEYCARD,
    IT_MED_SUN,
    IT_MED_WOLF,
    IT_MED_EAGLE,
    IT_COUNT
} ItemType;

typedef enum {
    EN_SHAMBLER = 0,
    EN_RUNNER,
    EN_BRUTE,
    EN_BOSS,
    EN_TYPE_COUNT
} EnemyType;

typedef enum {
    AI_PATROL = 0,
    AI_INVESTIGATE,
    AI_CHASE,
    AI_WINDUP,
    AI_GRAB,
    AI_STUN,
    AI_DEAD
} EnemyState;

typedef enum {
    PROP_STATUE = 1,
    PROP_TYPEWRITER,
    PROP_SHELF,
    PROP_LAB_TABLE,
    PROP_LAMP,
    PROP_WINDOW,
    PROP_RACK,
    PROP_PEDESTAL,
    PROP_TERMINAL,
    PROP_CONTAINMENT,
    PROP_SOCKET
} PropType;

typedef struct {
    float x, y, z;
    float sx, sy, sz;
    float r, g, b;
    int tex;
    int solid;
    int visible;
} WorldBox;

typedef struct {
    char name[32];
    float xmin, xmax, zmin, zmax, height;
    int floor_tex, wall_tex;
} WorldRoom;

typedef struct {
    int room_a, room_b;
    int along_x;
    float hinge_x, hinge_z;
    float width, height;
    float sign;
    float open_dir;
    float open, target;
    int locked;
} WorldDoor;

typedef struct {
    int type;
    float x, y, z, yaw, scale;
    int param;
    int state;
} WorldProp;

typedef struct {
    int active;
    int type;
    float x, y, z;
    int qty;
    float phase;
} WorldPickup;

typedef struct {
    int active;
    int type;
    int state;
    float x, z, yaw;
    float home_x, home_z;
    float target_x, target_z;
    float hp, max_hp;
    float speed;
    float slow;
    float alert;
    float stun_timer;
    float attack_timer;
    float attack_cd;
    float anim;
    float scale;
    float growl_cd;
    float flash_hit;
    int patrol_dir;
} Enemy;

typedef struct {
    int type, qty;
    int col, row, w, h;
} InvItem;

typedef struct {
    float x, y, z;
    float vx, vy, vz;
    float life, max_life, size;
    float r, g, b, a;
} WorldParticle;

typedef struct {
    float eye_x, eye_y, eye_z;
    float target_x, target_y, target_z;
    float yaw, pitch, fov;
    float aim_blend;
    float shake;
} GameCamera;

typedef struct {
    float move_x, move_y;
    float look_x, look_y;
    u32 down, pressed;
} WorldInput;

typedef struct {
    WorldRoom rooms[WORLD_ROOM_COUNT];
    WorldDoor doors[WORLD_DOOR_COUNT];
    WorldBox boxes[WORLD_MAX_BOXES];
    int box_count;
    WorldProp props[WORLD_MAX_PROPS];
    int prop_count;
    WorldPickup pickups[WORLD_MAX_PICKUPS];
    Enemy enemies[WORLD_MAX_ENEMIES];
    WorldParticle particles[WORLD_MAX_PARTICLES];

    float px, pz, yaw;
    float hp;
    float stamina;
    int flashlight;
    int weapon;
    int has_pistol, has_shotgun;
    int pistol_mag, pistol_reserve;
    int shotgun_mag, shotgun_reserve;
    float reload_timer, reload_total;
    float fire_cd, muzzle_timer, knife_timer, knife_cd;
    float invuln, hurt_timer, hit_marker, step_phase, walk_amount;
    float aim_blend;
    float qte_progress, qte_time;
    int grabbed_enemy;
    float recoil_kick;

    InvItem inv[INV_MAX_ITEMS];
    int inv_count, inv_sel, inv_combine;
    int inv_inspect;
    float inv_rot;

    int current_zone, last_zone;
    float transition_timer, zone_banner_timer;
    int ui_mode, statue_sel, statue_vals[3], statue_open;
    int ui_socket, socket_choice, sockets_filled[3];
    int gate_opening;
    float gate_open;
    int boss_awake, boss_dead, keycard_used;
    int won;

    GameCamera cam;
    float muzzle_x, muzzle_y, muzzle_z;
    float laser_x, laser_y, laser_z;
    int laser_valid, crosshair_target;

    float time_played;
    int kills, headshots, shots_fired;
    float message_timer;
    char message[128];
    char prompt[128];
    float damage_flash, alarm_flash, rumble;
    u32 rng;
} World;

void world_init(World *w);
void world_update(World *w, const WorldInput *in, float dt);
void world_update_inventory(World *w, const WorldInput *in, float dt);

const char *world_item_name(int type);
const char *world_item_desc(int type);
int world_item_footprint(int type, int *w, int *h);
void world_item_color(int type, float *r, float *g, float *b);

int world_inv_has(World *w, int type);
int world_inv_add(World *w, int type, int qty);
void world_inv_remove_index(World *w, int index);
void world_set_message(World *w, const char *msg, float duration);
const char *world_statue_symbol_name(int index);

void world_save_checkpoint(World *w);
int world_load_checkpoint(World *w);
int world_checkpoint_valid(void);
void world_emit_noise(World *w, float x, float z, float radius);

#ifdef __cplusplus
}
#endif

#endif
