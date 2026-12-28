#include "game_world.h"
#include "assets_proc.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PI_F 3.14159265358979323846f
#define DOOR_ANGLE 1.52f

static World g_checkpoint;
static int g_checkpoint_valid = 0;

static float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
static float lerpf(float a, float b, float t) { return a + (b - a) * t; }

static float wrap_pi(float a) {
    while (a > PI_F) a -= PI_F * 2.0f;
    while (a < -PI_F) a += PI_F * 2.0f;
    return a;
}

static float approach_angle(float a, float b, float max_step) {
    float d = wrap_pi(b - a);
    if (d > max_step) d = max_step;
    if (d < -max_step) d = -max_step;
    return wrap_pi(a + d);
}

static float dist2d(float ax, float az, float bx, float bz) {
    float dx = ax - bx, dz = az - bz;
    return sqrtf(dx * dx + dz * dz);
}

static float frand_world(World *w) {
    w->rng = w->rng * 1664525u + 1013904223u;
    return (float)(w->rng & 0x00ffffffu) / 16777216.0f;
}

void world_set_message(World *w, const char *msg, float duration) {
    strncpy(w->message, msg, sizeof(w->message) - 1);
    w->message[sizeof(w->message) - 1] = '\0';
    w->message_timer = duration;
}

const char *world_statue_symbol_name(int index) {
    static const char *names[4] = {"LION", "SERPENT", "EAGLE", "STAG"};
    return names[index & 3];
}

const char *world_item_name(int type) {
    switch (type) {
        case IT_HANDGUN: return "P99 Service Pistol";
        case IT_SHOTGUN: return "R870 Tactical Shotgun";
        case IT_KNIFE: return "Combat Knife";
        case IT_SPRAY: return "First Aid Spray";
        case IT_HERB: return "Green Herb";
        case IT_HERB_MIX: return "Mixed Herb";
        case IT_PISTOL_AMMO: return "9mm Parabellum";
        case IT_SHELLS: return "12-Gauge Shells";
        case IT_KEYCARD: return "Security Keycard Lv.3";
        case IT_MED_SUN: return "Sun Medallion";
        case IT_MED_WOLF: return "Wolf Medallion";
        case IT_MED_EAGLE: return "Eagle Medallion";
        default: return "Unknown Item";
    }
}

const char *world_item_desc(int type) {
    switch (type) {
        case IT_HANDGUN: return "Standard police 9mm sidearm. Precise with laser sight; headshots stun, leg shots cripple.";
        case IT_SHOTGUN: return "Pump-action 12-gauge found in the armory. Devastating close-range pellets and knockback.";
        case IT_KNIFE: return "Carbon-steel field knife. Always available with Square; fast and silent, breaks grabs.";
        case IT_SPRAY: return "Pressurized trauma spray. Restores 65 points of health immediately.";
        case IT_HERB: return "Hardy urban herb. Restores 35 health. Combine two herbs for a stronger mixture.";
        case IT_HERB_MIX: return "Concentrated herbal mixture. Restores all health when used.";
        case IT_PISTOL_AMMO: return "Box of 9mm rounds. Use to move into reserve, or combine directly with the pistol.";
        case IT_SHELLS: return "Buckshot shells. Use for shotgun reserve or combine with the shotgun to load shells.";
        case IT_KEYCARD: return "Level-3 laboratory card. Unlocks the biometric terminal beside the final exit gate.";
        case IT_MED_SUN: return "Crest of Dawn. Recovered from the statue. Bears the inscription: Socket I.";
        case IT_MED_WOLF: return "Crest of the Pack. Recovered at the end of West Corridor. Bears the numeral: II.";
        case IT_MED_EAGLE: return "Crest of the Sky. Recovered in the armory. Bears the numeral: III.";
        default: return "";
    }
}

int world_item_footprint(int type, int *w, int *h) {
    int cw = 1, ch = 1;
    switch (type) {
        case IT_HANDGUN: cw = 2; ch = 1; break;
        case IT_SHOTGUN: cw = 4; ch = 1; break;
        case IT_KNIFE: cw = 1; ch = 2; break;
        case IT_SPRAY: cw = 1; ch = 2; break;
        case IT_KEYCARD: cw = 2; ch = 1; break;
        default: break;
    }
    *w = cw; *h = ch;
    return 1;
}

void world_item_color(int type, float *r, float *g, float *b) {
    switch (type) {
        case IT_HANDGUN: case IT_SHOTGUN: case IT_KNIFE: *r = 0.24f; *g = 0.32f; *b = 0.38f; break;
        case IT_SPRAY: case IT_HERB: case IT_HERB_MIX: *r = 0.18f; *g = 0.38f; *b = 0.27f; break;
        case IT_PISTOL_AMMO: case IT_SHELLS: *r = 0.44f; *g = 0.32f; *b = 0.15f; break;
        default: *r = 0.22f; *g = 0.39f; *b = 0.46f; break;
    }
}

static int item_stacks(int type) { return type == IT_PISTOL_AMMO || type == IT_SHELLS || type == IT_HERB; }

static int rects_overlap(int ax, int ay, int aw, int ah, int bx, int by, int bw, int bh) {
    return !(ax + aw <= bx || bx + bw <= ax || ay + ah <= by || by + bh <= ay);
}

static int find_grid_space(World *w, int iw, int ih, int *oc, int *orow) {
    int c, r, i, ok;
    for (r = 0; r <= INV_ROWS - ih; ++r) {
        for (c = 0; c <= INV_COLS - iw; ++c) {
            ok = 1;
            for (i = 0; i < w->inv_count; ++i) {
                if (rects_overlap(c, r, iw, ih, w->inv[i].col, w->inv[i].row, w->inv[i].w, w->inv[i].h)) { ok = 0; break; }
            }
            if (ok) { *oc = c; *orow = r; return 1; }
        }
    }
    return 0;
}

void world_inv_remove_index(World *w, int index) {
    int i;
    if (index < 0 || index >= w->inv_count) return;
    for (i = index; i < w->inv_count - 1; ++i) w->inv[i] = w->inv[i + 1];
    w->inv_count--;
    if (w->inv_count <= 0) { w->inv_count = 0; w->inv_sel = 0; w->inv_combine = -1; return; }
    if (w->inv_sel >= w->inv_count) w->inv_sel = w->inv_count - 1;
    if (w->inv_sel > index) w->inv_sel--;
    if (w->inv_combine == index) w->inv_combine = -1;
    else if (w->inv_combine > index) w->inv_combine--;
}

int world_inv_has(World *w, int type) {
    int i;
    for (i = 0; i < w->inv_count; ++i) if (w->inv[i].type == type) return i + 1;
    return 0;
}

int world_inv_add(World *w, int type, int qty) {
    int i, col = 0, row = 0, fw = 1, fh = 1;
    if (qty <= 0) qty = 1;
    if (item_stacks(type)) {
        for (i = 0; i < w->inv_count; ++i) {
            if (w->inv[i].type == type) { w->inv[i].qty += qty; return 1; }
        }
    }
    if (w->inv_count >= INV_MAX_ITEMS) return 0;
    world_item_footprint(type, &fw, &fh);
    if (!find_grid_space(w, fw, fh, &col, &row)) return 0;
    w->inv[w->inv_count].type = type; w->inv[w->inv_count].qty = qty;
    w->inv[w->inv_count].col = col; w->inv[w->inv_count].row = row;
    w->inv[w->inv_count].w = fw; w->inv[w->inv_count].h = fh;
    w->inv_count++;
    if (type == IT_HANDGUN) w->has_pistol = 1;
    if (type == IT_SHOTGUN) w->has_shotgun = 1;
    return 1;
}

static void inv_consume_one(World *w, int index) {
    w->inv[index].qty--;
    if (w->inv[index].qty <= 0) world_inv_remove_index(w, index);
}

static void inv_use_selected(World *w) {
    int idx = w->inv_sel, t;
    if (idx < 0 || idx >= w->inv_count) return;
    t = w->inv[idx].type;
    if (t == IT_HANDGUN) { w->weapon = 0; w->reload_timer = 0.0f; world_set_message(w, "P99 pistol equipped.", 2.2f); assets_audio_play(SFX_UI, 0.5f, 0.0f); }
    else if (t == IT_SHOTGUN) { w->weapon = 1; w->reload_timer = 0.0f; world_set_message(w, "R870 tactical shotgun equipped.", 2.2f); assets_audio_play(SFX_UI, 0.5f, 0.0f); }
    else if (t == IT_KNIFE) { world_set_message(w, "Knife ready. Press Square during combat for a melee slash.", 3.0f); assets_audio_play(SFX_KNIFE, 0.45f, 0.0f); }
    else if (t == IT_SPRAY || t == IT_HERB || t == IT_HERB_MIX) {
        float heal = (t == IT_SPRAY) ? 65.0f : (t == IT_HERB_MIX ? 100.0f : 35.0f);
        if (w->hp >= 99.5f) { world_set_message(w, "Health is already full.", 2.0f); return; }
        w->hp = clampf(w->hp + heal, 0.0f, 100.0f);
        inv_consume_one(w, idx);
        world_set_message(w, "Used medical supply. Vitality restored.", 2.4f);
        assets_audio_play(SFX_PICKUP, 0.8f, 0.0f);
    } else if (t == IT_PISTOL_AMMO) {
        w->pistol_reserve += w->inv[idx].qty; world_inv_remove_index(w, idx);
        world_set_message(w, "9mm rounds added to reserve ammunition.", 2.2f); assets_audio_play(SFX_RELOAD, 0.6f, 0.0f);
    } else if (t == IT_SHELLS) {
        w->shotgun_reserve += w->inv[idx].qty; world_inv_remove_index(w, idx);
        world_set_message(w, "12-gauge shells added to reserve ammunition.", 2.2f); assets_audio_play(SFX_RELOAD, 0.6f, 0.0f);
    } else if (t == IT_KEYCARD) {
        world_set_message(w, "Level-3 clearance: use it at the terminal inside the Exit Hall.", 3.4f);
    } else {
        world_set_message(w, "Place this crest into its numbered socket in the Exit Hall.", 3.2f);
    }
}

static void inv_try_combine(World *w, int a, int b) {
    int ta, tb, cap, mag, take, need;
    if (a < 0 || b < 0 || a >= w->inv_count || b >= w->inv_count || a == b) return;
    ta = w->inv[a].type; tb = w->inv[b].type;
    if ((ta == IT_PISTOL_AMMO && tb == IT_HANDGUN) || (ta == IT_HANDGUN && tb == IT_PISTOL_AMMO)) {
        int ammo_idx = (ta == IT_PISTOL_AMMO) ? a : b;
        cap = 12; mag = w->pistol_mag; need = cap - mag;
        take = w->inv[ammo_idx].qty < need ? w->inv[ammo_idx].qty : need;
        w->pistol_mag += take; w->inv[ammo_idx].qty -= take;
        if (w->inv[ammo_idx].qty <= 0) world_inv_remove_index(w, ammo_idx);
        w->weapon = 0; assets_audio_play(SFX_RELOAD, 0.8f, 0.0f);
        world_set_message(w, take > 0 ? "Combined 9mm ammo with pistol. Magazine loaded." : "Magazine is already full.", 2.5f);
        return;
    }
    if ((ta == IT_SHELLS && tb == IT_SHOTGUN) || (ta == IT_SHOTGUN && tb == IT_SHELLS)) {
        int ammo_idx = (ta == IT_SHELLS) ? a : b;
        cap = 6; mag = w->shotgun_mag; need = cap - mag;
        take = w->inv[ammo_idx].qty < need ? w->inv[ammo_idx].qty : need;
        w->shotgun_mag += take; w->inv[ammo_idx].qty -= take;
        if (w->inv[ammo_idx].qty <= 0) world_inv_remove_index(w, ammo_idx);
        w->weapon = 1; assets_audio_play(SFX_RELOAD, 0.8f, 0.0f);
        world_set_message(w, take > 0 ? "Combined shells with shotgun. Tube loaded." : "Shotgun tube is full.", 2.5f);
        return;
    }
    if (ta == tb && item_stacks(ta)) {
        int keep = b < a ? b : a, drop = b < a ? a : b;
        w->inv[keep].qty += w->inv[drop].qty; world_inv_remove_index(w, drop);
        assets_audio_play(SFX_UI, 0.55f, 0.0f); world_set_message(w, "Matching stacks combined into one pack.", 2.2f);
        return;
    }
    if ((ta == IT_HERB && tb == IT_HERB) || (ta == IT_HERB && tb == IT_SPRAY) || (ta == IT_SPRAY && tb == IT_HERB)) {
        int keep = b < a ? b : a, drop = b < a ? a : b;
        w->inv[keep].type = IT_HERB_MIX; w->inv[keep].qty = 1; w->inv[keep].w = 1; w->inv[keep].h = 1;
        world_inv_remove_index(w, drop); assets_audio_play(SFX_PICKUP, 0.75f, 0.0f);
        world_set_message(w, "Created a potent Mixed Herb. Restores full health.", 3.0f);
        return;
    }
    world_set_message(w, "These items cannot be combined.", 2.2f); assets_audio_play(SFX_DRYFIRE, 0.5f, 0.0f);
}

static void inv_move_selection(World *w, int dx, int dy) {
    float cx, cy, best = 1e9f; int i, pick = -1;
    if (w->inv_count <= 0) return;
    cx = (float)w->inv[w->inv_sel].col + (float)w->inv[w->inv_sel].w * 0.5f;
    cy = (float)w->inv[w->inv_sel].row + (float)w->inv[w->inv_sel].h * 0.5f;
    for (i = 0; i < w->inv_count; ++i) {
        float tx, ty, ox, oy, score;
        if (i == w->inv_sel) continue;
        tx = (float)w->inv[i].col + (float)w->inv[i].w * 0.5f;
        ty = (float)w->inv[i].row + (float)w->inv[i].h * 0.5f;
        ox = tx - cx; oy = ty - cy;
        if (dx != 0 && ox * dx <= 0.15f) continue;
        if (dy != 0 && oy * dy <= 0.15f) continue;
        score = sqrtf(ox * ox + oy * oy) + (dx != 0 ? fabsf(oy) * 2.0f : fabsf(ox) * 2.0f);
        if (score < best) { best = score; pick = i; }
    }
    if (pick >= 0) { w->inv_sel = pick; assets_audio_play(SFX_UI, 0.28f, 0.0f); }
}

void world_update_inventory(World *w, const WorldInput *in, float dt) {
    w->inv_rot += dt * 0.85f;
    if (in->down & IN_RIGHT) w->inv_rot += dt * 2.2f;
    if (in->down & IN_LEFT) w->inv_rot -= dt * 2.2f;
    if (fabsf(in->look_x) > 0.08f) w->inv_rot += in->look_x * dt * 2.4f;
    if (in->pressed & IN_R3) { w->inv_inspect = !w->inv_inspect; assets_audio_play(SFX_UI, 0.4f, 0.0f); }
    if (w->inv_inspect) {
        if (in->pressed & (IN_CIRCLE | IN_CROSS)) { w->inv_inspect = 0; assets_audio_play(SFX_UI, 0.35f, 0.0f); }
        return;
    }
    if (in->pressed & IN_LEFT) inv_move_selection(w, -1, 0);
    if (in->pressed & IN_RIGHT) inv_move_selection(w, 1, 0);
    if (in->pressed & IN_UP) inv_move_selection(w, 0, -1);
    if (in->pressed & IN_DOWN) inv_move_selection(w, 0, 1);
    if (w->inv_count > 0 && w->inv_sel >= w->inv_count) w->inv_sel = 0;
    if (in->pressed & IN_SQUARE) {
        if (w->inv_count == 0) return;
        if (w->inv_combine < 0) { w->inv_combine = w->inv_sel; world_set_message(w, "Combine source selected. Highlight target and press CROSS or SQUARE.", 3.0f); assets_audio_play(SFX_UI, 0.5f, 0.0f); }
        else if (w->inv_combine == w->inv_sel) { w->inv_combine = -1; world_set_message(w, "Combine cancelled.", 1.8f); }
        else { int a = w->inv_combine, b = w->inv_sel; w->inv_combine = -1; inv_try_combine(w, a, b); }
    }
    if (in->pressed & IN_CROSS && w->inv_count > 0) {
        if (w->inv_combine >= 0 && w->inv_combine != w->inv_sel) {
            int a = w->inv_combine, b = w->inv_sel; w->inv_combine = -1; inv_try_combine(w, a, b);
        } else { w->inv_combine = -1; inv_use_selected(w); }
    }
}

static void add_box(World *w, float x, float y, float z, float sx, float sy, float sz,
                    int tex, float r, float g, float b, int solid, int visible) {
    WorldBox *bx;
    if (w->box_count >= WORLD_MAX_BOXES) return;
    bx = &w->boxes[w->box_count++];
    bx->x = x; bx->y = y; bx->z = z; bx->sx = sx; bx->sy = sy; bx->sz = sz;
    bx->tex = tex; bx->r = r; bx->g = g; bx->b = b; bx->solid = solid; bx->visible = visible;
}

static void add_prop(World *w, int type, float x, float y, float z, float yaw, float scale, int param) {
    WorldProp *p;
    if (w->prop_count >= WORLD_MAX_PROPS) return;
    p = &w->props[w->prop_count++];
    p->type = type; p->x = x; p->y = y; p->z = z; p->yaw = yaw; p->scale = scale; p->param = param; p->state = 0;
}

static void add_pickup(World *w, int type, float x, float y, float z, int qty) {
    int i;
    for (i = 0; i < WORLD_MAX_PICKUPS; ++i) {
        if (!w->pickups[i].active) {
            WorldPickup *p = &w->pickups[i];
            p->active = 1; p->type = type; p->x = x; p->y = y; p->z = z; p->qty = qty; p->phase = (float)i * 0.73f;
            return;
        }
    }
}

static void add_enemy(World *w, int type, float x, float z, int start_active) {
    int i;
    for (i = 0; i < WORLD_MAX_ENEMIES; ++i) {
        Enemy *e = &w->enemies[i];
        if (!e->active && e->max_hp <= 0.0f) {
            memset(e, 0, sizeof(*e));
            e->active = start_active; e->type = type; e->state = AI_PATROL;
            e->x = x; e->z = z; e->home_x = x; e->home_z = z; e->target_x = x; e->target_z = z; e->yaw = (float)i * 1.3f;
            if (type == EN_RUNNER) { e->hp = e->max_hp = 62.0f; e->speed = 2.45f; e->scale = 0.96f; }
            else if (type == EN_BRUTE) { e->hp = e->max_hp = 175.0f; e->speed = 1.45f; e->scale = 1.22f; }
            else if (type == EN_BOSS) { e->hp = e->max_hp = 920.0f; e->speed = 2.15f; e->scale = 1.58f; }
            else { e->hp = e->max_hp = 88.0f; e->speed = 1.18f; e->scale = 1.0f; }
            e->growl_cd = 2.0f + (float)i * 0.4f; e->patrol_dir = (i & 1) ? 1 : -1;
            return;
        }
    }
}

static void door_center(const WorldDoor *d, float *cx, float *cz) {
    *cx = d->hinge_x + (d->along_x ? d->sign * d->width * 0.5f : 0.0f);
    *cz = d->hinge_z + (d->along_x ? 0.0f : d->sign * d->width * 0.5f);
}

static void add_wall_run(World *w, int side, float coord, float t0, float t1, float y0, float y1, float thick,
                         int tex, float r, float g, float b, int solid) {
    float len = t1 - t0;
    if (len < 0.05f || y1 - y0 < 0.05f) return;
    if (side <= 1) add_box(w, coord, (y0 + y1) * 0.5f, (t0 + t1) * 0.5f, thick, y1 - y0, len, tex, r, g, b, solid, 1);
    else add_box(w, (t0 + t1) * 0.5f, (y0 + y1) * 0.5f, coord, len, y1 - y0, thick, tex, r, g, b, solid, 1);
}

static void build_room_walls(World *w, int rid) {
    WorldRoom *rm = &w->rooms[rid];
    int side, i; float thick = 0.42f, door_h = 3.4f;
    for (side = 0; side < 4; ++side) {
        float coord = 0, tmin = 0, tmax = 0, o0 = 0, o1 = 0;
        int has_open = 0, gate_opening = 0;
        if (side == 0) { coord = rm->xmin - thick * 0.5f + 0.05f; tmin = rm->zmin; tmax = rm->zmax; }
        if (side == 1) { coord = rm->xmax + thick * 0.5f - 0.05f; tmin = rm->zmin; tmax = rm->zmax; }
        if (side == 2) { coord = rm->zmin - thick * 0.5f + 0.05f; tmin = rm->xmin; tmax = rm->xmax; }
        if (side == 3) { coord = rm->zmax + thick * 0.5f - 0.05f; tmin = rm->xmin; tmax = rm->xmax; }
        for (i = 0; i < WORLD_DOOR_COUNT; ++i) {
            WorldDoor *d = &w->doors[i];
            float dcx, dcz, a, b, span_min, span_max;
            door_center(d, &dcx, &dcz);
            span_min = d->along_x ? d->hinge_x : d->hinge_z;
            span_max = span_min + d->sign * d->width;
            a = span_min < span_max ? span_min : span_max; b = span_min < span_max ? span_max : span_min;
            if (side <= 1 && !d->along_x) {
                float wall_x = side == 0 ? rm->xmin : rm->xmax;
                if (fabsf(dcx - wall_x) < 0.2f && dcz >= tmin - 0.1f && dcz <= tmax + 0.1f) { has_open = 1; o0 = a; o1 = b; }
            }
            if (side >= 2 && d->along_x) {
                float wall_z = side == 2 ? rm->zmin : rm->zmax;
                if (fabsf(dcz - wall_z) < 0.2f && dcx >= tmin - 0.1f && dcx <= tmax + 0.1f) { has_open = 1; o0 = a; o1 = b; }
            }
        }
        if (rid == 4 && side == 1) { has_open = 1; gate_opening = 1; o0 = -22.0f; o1 = -14.0f; }
        if (has_open) {
            add_wall_run(w, side, coord, tmin, o0, 0, rm->height, thick, rm->wall_tex, 0.92f, 0.94f, 0.94f, 1);
            add_wall_run(w, side, coord, o1, tmax, 0, rm->height, thick, rm->wall_tex, 0.92f, 0.94f, 0.94f, 1);
            add_wall_run(w, side, coord, o0, o1, gate_opening ? 4.8f : door_h, rm->height, thick, rm->wall_tex, 0.88f, 0.9f, 0.9f, 1);
            add_wall_run(w, side, coord, o0 - 0.12f, o0, 0, gate_opening ? 4.8f : door_h, thick + 0.08f, PT_DARK_WOOD, 0.65f, 0.6f, 0.56f, 0);
            add_wall_run(w, side, coord, o1, o1 + 0.12f, 0, gate_opening ? 4.8f : door_h, thick + 0.08f, PT_DARK_WOOD, 0.65f, 0.6f, 0.56f, 0);
        } else {
            add_wall_run(w, side, coord, tmin, tmax, 0, rm->height, thick, rm->wall_tex, 0.92f, 0.94f, 0.94f, 1);
        }
    }
}

static void setup_rooms_and_doors(World *w) {
    const char *names[WORLD_ROOM_COUNT] = {"MAIN HALL", "WEST CORRIDOR", "ARMORY", "LAB / ARCHIVE", "EXIT HALL"};
    int i;
    for (i = 0; i < WORLD_ROOM_COUNT; ++i) strncpy(w->rooms[i].name, names[i], sizeof(w->rooms[i].name) - 1);
    w->rooms[0].xmin = -12; w->rooms[0].xmax = 12; w->rooms[0].zmin = -12; w->rooms[0].zmax = 12; w->rooms[0].height = 8.2f; w->rooms[0].floor_tex = PT_WET_TILE; w->rooms[0].wall_tex = PT_PLASTER;
    w->rooms[1].xmin = -38; w->rooms[1].xmax = -12; w->rooms[1].zmin = -4; w->rooms[1].zmax = 4; w->rooms[1].height = 4.4f; w->rooms[1].floor_tex = PT_WET_TILE; w->rooms[1].wall_tex = PT_BRICK;
    w->rooms[2].xmin = -38; w->rooms[2].xmax = -14; w->rooms[2].zmin = -28; w->rooms[2].zmax = -4; w->rooms[2].height = 4.8f; w->rooms[2].floor_tex = PT_RUST_METAL; w->rooms[2].wall_tex = PT_RUST_METAL;
    w->rooms[3].xmin = -14; w->rooms[3].xmax = 12; w->rooms[3].zmin = -32; w->rooms[3].zmax = -12; w->rooms[3].height = 4.8f; w->rooms[3].floor_tex = PT_WET_TILE; w->rooms[3].wall_tex = PT_PLASTER;
    w->rooms[4].xmin = 12; w->rooms[4].xmax = 38; w->rooms[4].zmin = -32; w->rooms[4].zmax = -4; w->rooms[4].height = 6.4f; w->rooms[4].floor_tex = PT_RUST_METAL; w->rooms[4].wall_tex = PT_BRICK;
    for (i = 0; i < WORLD_ROOM_COUNT; ++i) {
        WorldRoom *rm = &w->rooms[i];
        add_box(w, (rm->xmin + rm->xmax) * 0.5f, -0.15f, (rm->zmin + rm->zmax) * 0.5f, rm->xmax - rm->xmin + 0.4f, 0.3f, rm->zmax - rm->zmin + 0.4f, rm->floor_tex, 0.9f, 0.95f, 0.96f, 0, 1);
        add_box(w, (rm->xmin + rm->xmax) * 0.5f, rm->height + 0.15f, (rm->zmin + rm->zmax) * 0.5f, rm->xmax - rm->xmin + 0.4f, 0.3f, rm->zmax - rm->zmin + 0.4f, PT_PLASTER, 0.55f, 0.6f, 0.62f, 0, 1);
    }
    memset(w->doors, 0, sizeof(w->doors));
    w->doors[0].room_a = 0; w->doors[0].room_b = 1; w->doors[0].along_x = 0; w->doors[0].hinge_x = -12.0f; w->doors[0].hinge_z = -1.6f; w->doors[0].width = 3.2f; w->doors[0].sign = 1.0f; w->doors[0].open_dir = 1.0f;
    w->doors[1].room_a = 1; w->doors[1].room_b = 2; w->doors[1].along_x = 1; w->doors[1].hinge_x = -28.6f; w->doors[1].hinge_z = -4.0f; w->doors[1].width = 3.2f; w->doors[1].sign = 1.0f; w->doors[1].open_dir = -1.0f;
    w->doors[2].room_a = 2; w->doors[2].room_b = 3; w->doors[2].along_x = 0; w->doors[2].hinge_x = -14.0f; w->doors[2].hinge_z = -21.6f; w->doors[2].width = 3.2f; w->doors[2].sign = 1.0f; w->doors[2].open_dir = 1.0f;
    w->doors[3].room_a = 3; w->doors[3].room_b = 4; w->doors[3].along_x = 0; w->doors[3].hinge_x = 12.0f; w->doors[3].hinge_z = -21.6f; w->doors[3].width = 3.2f; w->doors[3].sign = 1.0f; w->doors[3].open_dir = 1.0f;
    for (i = 0; i < WORLD_DOOR_COUNT; ++i) { w->doors[i].height = 3.4f; w->doors[i].locked = 0; }
    for (i = 0; i < WORLD_ROOM_COUNT; ++i) build_room_walls(w, i);
}

static void build_props_and_puzzles(World *w) {
    int i;
    add_box(w, 0, 0.012f, 4.2f, 3.4f, 0.02f, 14.0f, PT_CLOTH, 0.58f, 0.16f, 0.15f, 0, 1);
    for (i = 0; i < 10; ++i) {
        float h = 0.2f + (float)i * 0.22f;
        add_box(w, 0, h * 0.5f, -8.2f - (float)i * 0.36f, 5.6f, h, 0.38f, PT_DARK_WOOD, 0.85f, 0.8f, 0.75f, 0, 1);
        add_box(w, 0, h + 0.012f, -8.2f - (float)i * 0.36f, 2.0f, 0.02f, 0.37f, PT_CLOTH, 0.6f, 0.16f, 0.14f, 0, 1);
    }
    add_box(w, 0, 2.45f, -11.0f, 6.2f, 0.2f, 1.8f, PT_DARK_WOOD, 0.75f, 0.7f, 0.65f, 0, 1);
    add_box(w, -5.0f, 1.3f, -9.8f, 0.12f, 2.2f, 3.0f, PT_DARK_WOOD, 0.68f, 0.62f, 0.58f, 0, 1);
    add_box(w, 5.0f, 1.3f, -9.8f, 0.12f, 2.2f, 3.0f, PT_DARK_WOOD, 0.68f, 0.62f, 0.58f, 0, 1);
    {
        static const float px[4] = {-8.2f, 8.2f, -8.2f, 8.2f};
        static const float pz[4] = {-5.8f, -5.8f, 7.5f, 7.5f};
        for (i = 0; i < 4; ++i) {
            add_box(w, px[i], 4.0f, pz[i], 0.82f, 7.6f, 0.82f, PT_PLASTER, 0.82f, 0.84f, 0.84f, 1, 1);
            add_box(w, px[i], 0.2f, pz[i], 1.1f, 0.4f, 1.1f, PT_STONE, 0.78f, 0.8f, 0.8f, 0, 1);
            add_box(w, px[i], 7.85f, pz[i], 1.12f, 0.3f, 1.12f, PT_STONE, 0.78f, 0.8f, 0.8f, 0, 1);
        }
    }
    add_prop(w, PROP_STATUE, 0, 0, -4.2f, 0, 1.0f, 0);
    add_box(w, 0, 1.4f, -4.2f, 2.0f, 2.8f, 2.0f, PT_STONE, 1, 1, 1, 1, 0);
    add_prop(w, PROP_TYPEWRITER, -7.5f, 0, 5.4f, 0.15f, 1.0f, 0);
    add_box(w, -7.5f, 0.6f, 5.4f, 1.9f, 1.2f, 1.1f, PT_DARK_WOOD, 1, 1, 1, 1, 0);
    add_box(w, 7.2f, 0.55f, 5.8f, 3.4f, 1.1f, 1.2f, PT_DARK_WOOD, 0.88f, 0.82f, 0.76f, 1, 1);
    add_box(w, 7.2f, 1.13f, 5.8f, 3.5f, 0.06f, 1.3f, PT_STONE, 0.75f, 0.78f, 0.78f, 0, 1);
    add_pickup(w, IT_PISTOL_AMMO, 6.8f, 1.2f, 5.8f, 15);
    add_pickup(w, IT_HERB, -8.5f, 0.05f, 8.4f, 1);
    add_prop(w, PROP_LAMP, 0, 8.0f, 2.0f, 0, 2.1f, 1);
    add_prop(w, PROP_LAMP, -6.5f, 8.0f, -4.0f, 0, 1.6f, 1);
    add_prop(w, PROP_LAMP, 6.5f, 8.0f, -4.0f, 0, 1.6f, 1);
    add_enemy(w, EN_SHAMBLER, 6.4f, -2.0f, 1);

    add_prop(w, PROP_WINDOW, -33.5f, 0, 3.86f, PI_F, 1.0f, 0);
    add_prop(w, PROP_WINDOW, -26.5f, 0, 3.86f, PI_F, 1.0f, 0);
    add_prop(w, PROP_WINDOW, -18.0f, 0, 3.86f, PI_F, 1.0f, 0);
    add_prop(w, PROP_WINDOW, -34.5f, 0, -3.86f, 0, 1.0f, 0);
    add_prop(w, PROP_WINDOW, -19.5f, 0, -3.86f, 0, 1.0f, 0);
    for (i = 0; i < 4; ++i) add_prop(w, PROP_LAMP, -35.0f + (float)i * 6.4f, 4.35f, 0, 0, 1.15f, 0);
    add_prop(w, PROP_PEDESTAL, -36.1f, 0, 0, 0, 1.0f, 0);
    add_box(w, -36.1f, 0.5f, 0, 0.8f, 1.0f, 0.8f, PT_STONE, 1, 1, 1, 1, 0);
    add_pickup(w, IT_MED_WOLF, -36.1f, 1.22f, 0, 1);
    add_pickup(w, IT_PISTOL_AMMO, -23.0f, 0.08f, 3.1f, 12);
    add_pickup(w, IT_SPRAY, -34.5f, 0.05f, -2.7f, 1);
    add_box(w, -21.0f, 0.35f, 2.8f, 1.2f, 0.7f, 0.8f, PT_DARK_WOOD, 0.65f, 0.6f, 0.54f, 1, 1);
    add_box(w, -30.5f, 0.4f, -2.9f, 1.1f, 0.8f, 0.8f, PT_RUST_METAL, 0.75f, 0.7f, 0.65f, 1, 1);
    add_enemy(w, EN_SHAMBLER, -20.5f, 1.4f, 1);
    add_enemy(w, EN_SHAMBLER, -30.2f, -1.2f, 1);
    add_enemy(w, EN_RUNNER, -34.5f, 1.9f, 1);

    add_prop(w, PROP_RACK, -37.7f, 0, -11.5f, PI_F * 0.5f, 1.0f, 0);
    add_prop(w, PROP_RACK, -37.7f, 0, -22.0f, PI_F * 0.5f, 1.0f, 0);
    add_prop(w, PROP_RACK, -14.3f, 0, -12.0f, -PI_F * 0.5f, 1.0f, 0);
    add_prop(w, PROP_RACK, -14.3f, 0, -26.0f, -PI_F * 0.5f, 1.0f, 0);
    add_prop(w, PROP_RACK, -33.0f, 0, -27.7f, 0, 1.0f, 0);
    add_prop(w, PROP_RACK, -19.5f, 0, -27.7f, 0, 1.0f, 0);
    add_box(w, -26.0f, 0.55f, -15.5f, 3.6f, 1.1f, 1.4f, PT_GUNMETAL, 0.8f, 0.84f, 0.86f, 1, 1);
    add_pickup(w, IT_SHOTGUN, -35.9f, 1.15f, -22.0f, 1);
    add_pickup(w, IT_SHELLS, -26.8f, 1.15f, -15.5f, 8);
    add_pickup(w, IT_SHELLS, -25.2f, 1.15f, -15.5f, 8);
    add_pickup(w, IT_PISTOL_AMMO, -32.0f, 0.05f, -24.0f, 18);
    add_prop(w, PROP_PEDESTAL, -19.5f, 0, -23.0f, 0, 1.0f, 0);
    add_box(w, -19.5f, 0.5f, -23.0f, 0.8f, 1.0f, 0.8f, PT_STONE, 1, 1, 1, 1, 0);
    add_pickup(w, IT_MED_EAGLE, -19.5f, 1.22f, -23.0f, 1);
    for (i = 0; i < 3; ++i) add_prop(w, PROP_LAMP, -33.0f + (float)i * 7.0f, 4.75f, -16.0f, 0, 1.2f, 2);
    add_enemy(w, EN_BRUTE, -27.0f, -21.0f, 1);
    add_enemy(w, EN_SHAMBLER, -33.0f, -23.5f, 1);

    {
        static const float sx[4] = {-9.0f, -4.0f, 1.0f, 6.0f};
        for (i = 0; i < 4; ++i) {
            add_prop(w, PROP_SHELF, sx[i], 0, -30.7f, 0, 1.0f, 0);
            add_box(w, sx[i], 1.15f, -30.7f, 2.0f, 2.3f, 0.7f, PT_RUST_METAL, 1, 1, 1, 1, 0);
            add_prop(w, PROP_SHELF, sx[i], 0, -13.3f, PI_F, 1.0f, 0);
            add_box(w, sx[i], 1.15f, -13.3f, 2.0f, 2.3f, 0.7f, PT_RUST_METAL, 1, 1, 1, 1, 0);
        }
    }
    add_prop(w, PROP_LAB_TABLE, -7.5f, 0, -25.5f, 0.1f, 1.0f, 0);
    add_box(w, -7.5f, 0.6f, -25.5f, 2.3f, 1.2f, 1.05f, PT_GUNMETAL, 1, 1, 1, 1, 0);
    add_prop(w, PROP_LAB_TABLE, -6.5f, 0, -16.5f, -0.15f, 1.0f, 0);
    add_box(w, -6.5f, 0.6f, -16.5f, 2.3f, 1.2f, 1.05f, PT_GUNMETAL, 1, 1, 1, 1, 0);
    add_prop(w, PROP_LAB_TABLE, 4.8f, 0, -16.5f, PI_F, 1.0f, 0);
    add_box(w, 4.8f, 0.6f, -16.5f, 2.3f, 1.2f, 1.05f, PT_GUNMETAL, 1, 1, 1, 1, 0);
    add_prop(w, PROP_TERMINAL, 3.0f, 0, -26.0f, 0, 1.0f, 0);
    add_pickup(w, IT_KEYCARD, 3.0f, 1.62f, -25.82f, 1);
    add_pickup(w, IT_HERB, -10.5f, 0.05f, -28.2f, 1);
    add_pickup(w, IT_PISTOL_AMMO, 7.8f, 0.05f, -28.0f, 15);
    for (i = 0; i < 3; ++i) add_prop(w, PROP_LAMP, -8.0f + (float)i * 8.0f, 4.75f, -22.0f, 0, 1.2f, 3);
    add_enemy(w, EN_SHAMBLER, -2.0f, -23.0f, 1);
    add_enemy(w, EN_RUNNER, 7.0f, -25.0f, 1);
    add_enemy(w, EN_SHAMBLER, -9.5f, -20.5f, 1);

    add_prop(w, PROP_CONTAINMENT, 25.0f, 0, -18.0f, 0, 1.12f, 0);
    add_box(w, 25.0f, 0.5f, -18.0f, 2.0f, 1.0f, 2.0f, PT_RUST_METAL, 1, 1, 1, 1, 0);
    add_prop(w, PROP_SOCKET, 30.8f, 0, -27.0f, -PI_F * 0.5f, 1.0f, 0);
    add_prop(w, PROP_SOCKET, 33.0f, 0, -18.0f, -PI_F * 0.5f, 1.0f, 1);
    add_prop(w, PROP_SOCKET, 30.8f, 0, -9.0f, -PI_F * 0.5f, 1.0f, 2);
    add_box(w, 30.8f, 0.5f, -27.0f, 0.8f, 1.0f, 0.8f, PT_STONE, 1, 1, 1, 1, 0);
    add_box(w, 33.0f, 0.5f, -18.0f, 0.8f, 1.0f, 0.8f, PT_STONE, 1, 1, 1, 1, 0);
    add_box(w, 30.8f, 0.5f, -9.0f, 0.8f, 1.0f, 0.8f, PT_STONE, 1, 1, 1, 1, 0);
    add_prop(w, PROP_TERMINAL, 36.8f, 0, -12.8f, -PI_F * 0.5f, 1.15f, 1);
    add_box(w, 36.8f, 0.8f, -12.8f, 0.6f, 1.6f, 0.6f, PT_GUNMETAL, 1, 1, 1, 1, 0);
    add_prop(w, PROP_SHELF, 18.0f, 0, -30.7f, 0, 1.0f, 0);
    add_prop(w, PROP_SHELF, 28.0f, 0, -5.3f, PI_F, 1.0f, 0);
    add_box(w, 18.0f, 1.15f, -30.7f, 2.0f, 2.3f, 0.7f, PT_RUST_METAL, 1, 1, 1, 1, 0);
    add_box(w, 28.0f, 1.15f, -5.3f, 2.0f, 2.3f, 0.7f, PT_RUST_METAL, 1, 1, 1, 1, 0);
    add_pickup(w, IT_SPRAY, 16.5f, 0.05f, -28.5f, 1);
    add_pickup(w, IT_HERB, 17.0f, 0.05f, -7.5f, 1);
    add_pickup(w, IT_SHELLS, 35.0f, 0.05f, -29.5f, 6);
    add_pickup(w, IT_PISTOL_AMMO, 35.0f, 0.05f, -6.5f, 24);
    for (i = 0; i < 4; ++i) add_prop(w, PROP_LAMP, 17.0f + (float)i * 6.0f, 6.35f, -18.0f, 0, 1.5f, 4);
    add_enemy(w, EN_SHAMBLER, 21.0f, -26.0f, 1);
    add_enemy(w, EN_RUNNER, 29.0f, -9.0f, 1);
    add_enemy(w, EN_BOSS, 25.0f, -18.0f, 0);
}

void world_init(World *w) {
    memset(w, 0, sizeof(*w));
    w->rng = 0x13579bdfu;
    w->statue_vals[0] = 1; w->statue_vals[1] = 0; w->statue_vals[2] = 2;
    w->inv_combine = -1; w->grabbed_enemy = -1;
    setup_rooms_and_doors(w);
    build_props_and_puzzles(w);
    w->px = 0.0f; w->pz = 9.5f; w->yaw = PI_F;
    w->hp = 100.0f; w->stamina = 100.0f; w->flashlight = 1;
    w->has_pistol = 1; w->weapon = 0; w->pistol_mag = 12; w->pistol_reserve = 36;
    w->current_zone = 0; w->last_zone = 0; w->zone_banner_timer = 4.0f;
    world_inv_add(w, IT_HANDGUN, 1);
    world_inv_add(w, IT_KNIFE, 1);
    world_inv_add(w, IT_HERB, 1);
    w->inv_sel = 0;
    w->cam.yaw = PI_F; w->cam.pitch = -0.04f; w->cam.fov = 64.0f;
    w->cam.eye_x = 0; w->cam.eye_y = 2.3f; w->cam.eye_z = 14.5f;
    w->cam.target_x = 0; w->cam.target_y = 1.4f; w->cam.target_z = 2.0f;
    world_set_message(w, "Find a way out. Inspect the statue, search the west corridor and armory.", 6.0f);
}

static int point_in_room(const World *w, int r, float x, float z) {
    const WorldRoom *rm = &w->rooms[r];
    return x >= rm->xmin && x <= rm->xmax && z >= rm->zmin && z <= rm->zmax;
}

static int zone_at(const World *w, float x, float z) {
    int i;
    for (i = 0; i < WORLD_ROOM_COUNT; ++i) if (point_in_room(w, i, x, z)) return i;
    return -1;
}

static void door_panel_u(const WorldDoor *d, float u_open, float *ux, float *uz) {
    float x = d->along_x ? d->sign : 0.0f, z = d->along_x ? 0.0f : d->sign;
    float a = u_open * DOOR_ANGLE * d->open_dir, c = cosf(a), s = sinf(a);
    *ux = x * c + z * s; *uz = -x * s + z * c;
}

static void push_from_segment(float *x, float *z, float r, float x0, float z0, float ux, float uz, float len, float half_w) {
    float rx = *x - x0, rz = *z - z0, s = rx * ux + rz * uz, sc = clampf(s, 0.0f, len);
    float cx = x0 + ux * sc, cz = z0 + uz * sc, dx = *x - cx, dz = *z - cz, d2 = dx * dx + dz * dz, min_d = r + half_w;
    if (d2 < min_d * min_d) {
        float d = sqrtf(d2);
        if (d < 0.0001f) { dx = -uz; dz = ux; d = 1.0f; }
        *x = cx + (dx / d) * min_d; *z = cz + (dz / d) * min_d;
    }
}

static void resolve_circle(const World *w, float *x, float *z, float r) {
    int iter, i;
    for (iter = 0; iter < 2; ++iter) {
        for (i = 0; i < w->box_count; ++i) {
            const WorldBox *b = &w->boxes[i];
            float top, bot, minx, maxx, minz, maxz, ox0, ox1, oz0, oz1;
            if (!b->solid) continue;
            bot = b->y - b->sy * 0.5f; top = b->y + b->sy * 0.5f;
            if (bot > 1.7f || top < 0.18f) continue;
            minx = b->x - b->sx * 0.5f; maxx = b->x + b->sx * 0.5f;
            minz = b->z - b->sz * 0.5f; maxz = b->z + b->sz * 0.5f;
            if (*x <= minx - r || *x >= maxx + r || *z <= minz - r || *z >= maxz + r) continue;
            ox0 = *x - (minx - r); ox1 = maxx + r - *x; oz0 = *z - (minz - r); oz1 = maxz + r - *z;
            {
                float m = ox0; int axis = 0, sign = -1;
                if (ox1 < m) { m = ox1; axis = 0; sign = 1; }
                if (oz0 < m) { m = oz0; axis = 1; sign = -1; }
                if (oz1 < m) { m = oz1; axis = 1; sign = 1; }
                if (axis == 0) *x += sign * m; else *z += sign * m;
            }
        }
        for (i = 0; i < WORLD_DOOR_COUNT; ++i) {
            const WorldDoor *d = &w->doors[i]; float ux, uz;
            door_panel_u(d, d->open, &ux, &uz);
            push_from_segment(x, z, r, d->hinge_x, d->hinge_z, ux, uz, d->width, 0.1f);
        }
        if (w->gate_open < 0.98f) {
            float shift = w->gate_open * 4.15f;
            push_from_segment(x, z, r, 38.0f, -22.0f - shift, 0.0f, 1.0f, 4.0f, 0.24f);
            push_from_segment(x, z, r, 38.0f, -14.0f + shift, 0.0f, 1.0f, 4.0f, 0.24f);
        }
    }
}

static int point_solid_3d(const World *w, float x, float y, float z) {
    int i;
    if (y < 0.0f) return 1;
    for (i = 0; i < w->box_count; ++i) {
        const WorldBox *b = &w->boxes[i];
        if (b->solid && fabsf(x - b->x) <= b->sx * 0.5f && fabsf(y - b->y) <= b->sy * 0.5f && fabsf(z - b->z) <= b->sz * 0.5f) return 1;
    }
    if (y < 3.4f) {
        for (i = 0; i < WORLD_DOOR_COUNT; ++i) {
            const WorldDoor *d = &w->doors[i];
            float ux, uz, t, s, dx, dz;
            door_panel_u(d, d->open, &ux, &uz);
            t = (x - d->hinge_x) * ux + (z - d->hinge_z) * uz; s = clampf(t, 0.0f, d->width);
            dx = x - (d->hinge_x + ux * s); dz = z - (d->hinge_z + uz * s);
            if (dx * dx + dz * dz < 0.022f) return 1;
        }
    }
    return 0;
}

static float ray_wall_dist(const World *w, float ox, float oy, float oz, float dx, float dy, float dz, float max_d) {
    float t;
    for (t = 0.15f; t < max_d; t += 0.18f) if (point_solid_3d(w, ox + dx * t, oy + dy * t, oz + dz * t)) return t;
    return max_d;
}

static void move_actor(World *w, float *x, float *z, float dx, float dz, float r, int is_player) {
    float ox = *x, oz = *z;
    *x += dx; *z += dz;
    resolve_circle(w, x, z, r);
    if (is_player) {
        if (w->gate_open > 0.8f && *x > 37.8f && *x < 41.5f && *z > -22.0f && *z < -14.0f) return;
        if (zone_at(w, *x, *z) < 0) { *x = ox; *z = oz; }
    } else if (zone_at(w, *x, *z) < 0) { *x = ox; *z = oz; }
}

static void spawn_particle(World *w, float x, float y, float z, float vx, float vy, float vz,
                           float life, float size, float r, float g, float b, float a) {
    int i, slot = -1; float best = 1e9f;
    for (i = 0; i < WORLD_MAX_PARTICLES; ++i) {
        if (w->particles[i].life <= 0.0f) { slot = i; break; }
        if (w->particles[i].life < best) { best = w->particles[i].life; slot = i; }
    }
    if (slot < 0) return;
    w->particles[slot].x = x; w->particles[slot].y = y; w->particles[slot].z = z;
    w->particles[slot].vx = vx; w->particles[slot].vy = vy; w->particles[slot].vz = vz;
    w->particles[slot].life = life; w->particles[slot].max_life = life; w->particles[slot].size = size;
    w->particles[slot].r = r; w->particles[slot].g = g; w->particles[slot].b = b; w->particles[slot].a = a;
}

static void burst_particles(World *w, float x, float y, float z, int count, float speed, float r, float g, float b, float a, float size) {
    int i;
    for (i = 0; i < count; ++i) {
        float vx = frand_world(w) * 2.0f - 1.0f, vz = frand_world(w) * 2.0f - 1.0f, vy = frand_world(w) * 1.2f - 0.2f;
        spawn_particle(w, x, y, z, vx * speed, vy * speed, vz * speed, 0.35f + frand_world(w) * 0.55f,
                       size * (0.6f + frand_world(w) * 0.8f), r, g, b, a);
    }
}

static void update_particles(World *w, float dt) {
    int i;
    for (i = 0; i < WORLD_MAX_PARTICLES; ++i) {
        WorldParticle *p = &w->particles[i];
        if (p->life <= 0.0f) continue;
        p->life -= dt; p->vy -= 4.5f * dt;
        p->x += p->vx * dt; p->y += p->vy * dt; p->z += p->vz * dt;
        if (p->y < 0.03f) { p->y = 0.03f; p->vy *= -0.2f; p->vx *= 0.7f; p->vz *= 0.7f; }
        p->vx *= (1.0f - dt * 1.8f); p->vz *= (1.0f - dt * 1.8f);
    }
}

void world_save_checkpoint(World *w) {
    w->hp = clampf(w->hp + 30.0f, 0.0f, 100.0f);
    w->grabbed_enemy = -1; w->inv_inspect = 0; w->ui_mode = WORLD_UI_NONE;
    memcpy(&g_checkpoint, w, sizeof(World)); g_checkpoint_valid = 1;
    world_set_message(w, "Typewriter: progress recorded. Vitality partially restored.", 4.0f);
    assets_audio_play(SFX_PUZZLE, 0.55f, 0.0f);
}

int world_load_checkpoint(World *w) {
    if (!g_checkpoint_valid) return 0;
    memcpy(w, &g_checkpoint, sizeof(World));
    w->grabbed_enemy = -1; w->inv_inspect = 0; w->ui_mode = WORLD_UI_NONE;
    world_set_message(w, "Checkpoint restored.", 3.0f);
    return 1;
}

int world_checkpoint_valid(void) { return g_checkpoint_valid; }

void world_emit_noise(World *w, float x, float z, float radius) {
    int i;
    for (i = 0; i < WORLD_MAX_ENEMIES; ++i) {
        Enemy *e = &w->enemies[i]; float d;
        if (!e->active || e->state == AI_DEAD || e->state == AI_GRAB) continue;
        d = dist2d(x, z, e->x, e->z);
        if (d < radius) {
            e->target_x = x; e->target_z = z;
            e->alert = clampf(e->alert + (1.0f - d / radius) * 1.2f, 0.0f, 1.5f);
            if (e->state == AI_PATROL || e->state == AI_INVESTIGATE) e->state = AI_INVESTIGATE;
        }
    }
}

static int ray_sphere(float ox, float oy, float oz, float dx, float dy, float dz, float cx, float cy, float cz, float r, float *t_out) {
    float ocx = ox - cx, ocy = oy - cy, ocz = oz - cz;
    float b = ocx * dx + ocy * dy + ocz * dz, c = ocx * ocx + ocy * ocy + ocz * ocz - r * r, disc = b * b - c, t;
    if (disc < 0.0f) return 0;
    disc = sqrtf(disc); t = -b - disc;
    if (t < 0.0f) t = -b + disc;
    if (t < 0.0f) return 0;
    *t_out = t; return 1;
}

static int test_ray_enemies(World *w, float ox, float oy, float oz, float dx, float dy, float dz,
                            float max_t, int *best_part, float *hit_x, float *hit_y, float *hit_z) {
    int i, best = -1, part = 0; float best_t = max_t;
    for (i = 0; i < WORLD_MAX_ENEMIES; ++i) {
        Enemy *e = &w->enemies[i]; float s, t, fx, fz;
        if (!e->active || e->state == AI_DEAD) continue;
        s = e->scale; fx = sinf(e->yaw); fz = cosf(e->yaw);
        if (ray_sphere(ox, oy, oz, dx, dy, dz, e->x + fx * 0.03f * s, 1.62f * s, e->z + fz * 0.03f * s, 0.23f * s, &t)) if (t < best_t) { best_t = t; best = i; part = 1; }
        if (ray_sphere(ox, oy, oz, dx, dy, dz, e->x, 1.12f * s, e->z, 0.38f * s, &t)) if (t < best_t) { best_t = t; best = i; part = 2; }
        if (ray_sphere(ox, oy, oz, dx, dy, dz, e->x, 0.78f * s, e->z, 0.33f * s, &t)) if (t < best_t) { best_t = t; best = i; part = 2; }
        if (ray_sphere(ox, oy, oz, dx, dy, dz, e->x - fx * 0.05f, 0.36f * s, e->z - fz * 0.05f, 0.31f * s, &t)) if (t < best_t) { best_t = t; best = i; part = 3; }
    }
    if (best >= 0) {
        if (best_part) *best_part = part;
        if (hit_x) { *hit_x = ox + dx * best_t; *hit_y = oy + dy * best_t; *hit_z = oz + dz * best_t; }
    }
    return best;
}

static void damage_enemy(World *w, int index, float dmg, int part, float dir_x, float dir_z, float knock) {
    Enemy *e = &w->enemies[index];
    float dmg_mul = 1.0f;
    if (!e->active || e->state == AI_DEAD) return;
    if (e->type == EN_BOSS && part != 1) dmg_mul = 0.68f;
    e->hp -= dmg * dmg_mul; e->flash_hit = 0.2f; e->alert = 1.5f;
    if (e->state != AI_GRAB) {
        e->target_x = w->px; e->target_z = w->pz;
        if (part == 1) { e->state = AI_STUN; e->stun_timer = e->type == EN_BOSS ? 0.42f : (e->type == EN_BRUTE ? 0.85f : 1.35f); }
        else if (part == 3) { e->slow = clampf(e->slow + 0.23f, 0.0f, 0.68f); e->stun_timer = 0.22f; }
        else if (e->type != EN_BOSS) { e->state = AI_STUN; e->stun_timer = 0.3f; }
    }
    burst_particles(w, e->x, (part == 1 ? 1.6f : (part == 3 ? 0.4f : 1.1f)) * e->scale, e->z,
                    part == 1 ? 16 : 10, 2.4f, 0.62f, 0.06f, 0.05f, 0.95f, 0.075f);
    if (knock > 0.0f) move_actor(w, &e->x, &e->z, dir_x * knock, dir_z * knock, 0.36f * e->scale, 0);
    if (e->hp <= 0.0f) {
        e->hp = 0.0f; e->state = AI_DEAD; w->kills++;
        if (part == 1) w->headshots++;
        burst_particles(w, e->x, 0.7f * e->scale, e->z, 22, 2.2f, 0.45f, 0.03f, 0.03f, 0.95f, 0.1f);
        if (e->type == EN_BOSS) {
            w->boss_dead = 1; w->alarm_flash = 1.0f;
            world_set_message(w, "The Mutant Warden is down! Use the Keycard at the Exit Terminal.", 6.5f);
            assets_audio_play(SFX_BOSS, 0.9f, 0.0f);
            add_pickup(w, IT_SPRAY, e->x, 0.05f, e->z, 1); add_pickup(w, IT_SHELLS, e->x + 0.7f, 0.05f, e->z, 8);
        } else {
            assets_audio_play(SFX_ZOMBIE, 0.42f, 0.0f);
            if (frand_world(w) < 0.34f) {
                int drop = frand_world(w) < 0.7f ? IT_PISTOL_AMMO : IT_HERB;
                add_pickup(w, drop, e->x, 0.05f, e->z, drop == IT_PISTOL_AMMO ? 8 : 1);
            }
        }
    }
}

static void damage_player(World *w, float dmg, float src_x, float src_z) {
    float dx, dz, d;
    if (w->invuln > 0.0f || w->won) return;
    w->hp -= dmg; w->invuln = 0.75f; w->hurt_timer = 0.5f; w->damage_flash = 0.95f; w->cam.shake += 0.28f; w->rumble = 0.45f;
    assets_audio_play(SFX_HURT, 0.9f, 0.0f);
    dx = w->px - src_x; dz = w->pz - src_z; d = sqrtf(dx * dx + dz * dz);
    if (d > 0.01f) move_actor(w, &w->px, &w->pz, dx / d * 0.45f, dz / d * 0.45f, 0.38f, 1);
    if (w->hp < 0.0f) w->hp = 0.0f;
}

static void fire_weapon(World *w) {
    int is_sg = (w->weapon == 1), pellets = is_sg ? 7 : 1, p;
    float base_spread = is_sg ? (w->aim_blend > 0.6f ? 0.042f : 0.075f) : (w->aim_blend > 0.6f ? 0.0045f : 0.026f);
    float ox = w->cam.eye_x, oy = w->cam.eye_y, oz = w->cam.eye_z;
    float dx = w->cam.target_x - ox, dy = w->cam.target_y - oy, dz = w->cam.target_z - oz, len, rx, rz, ux, uy, uz;
    if (w->reload_timer > 0.0f || w->fire_cd > 0.0f || w->grabbed_enemy >= 0) return;
    if ((is_sg && w->shotgun_mag <= 0) || (!is_sg && w->pistol_mag <= 0)) {
        int reserve = is_sg ? w->shotgun_reserve : w->pistol_reserve;
        w->fire_cd = 0.28f;
        if (reserve > 0) { w->reload_total = is_sg ? 1.55f : 1.15f; w->reload_timer = w->reload_total; assets_audio_play(SFX_RELOAD, 0.8f, 0.0f); }
        else { assets_audio_play(SFX_DRYFIRE, 0.75f, 0.0f); world_set_message(w, is_sg ? "Out of 12-gauge shells." : "Out of 9mm ammunition. Check your case.", 2.4f); }
        return;
    }
    if (is_sg) w->shotgun_mag--; else w->pistol_mag--;
    w->shots_fired++; w->fire_cd = is_sg ? 0.78f : 0.24f; w->muzzle_timer = 0.075f; w->recoil_kick = is_sg ? 0.09f : 0.035f;
    w->cam.pitch = clampf(w->cam.pitch + (is_sg ? 0.035f : 0.014f), -0.6f, 0.65f);
    w->cam.shake += is_sg ? 0.12f : 0.045f; w->rumble = is_sg ? 0.35f : 0.16f;
    assets_audio_play(is_sg ? SFX_SHOTGUN : SFX_PISTOL, 1.0f, 0.05f);
    world_emit_noise(w, w->px, w->pz, is_sg ? 34.0f : 23.0f);
    len = sqrtf(dx * dx + dy * dy + dz * dz); dx /= len; dy /= len; dz /= len;
    rx = dz; rz = -dx; len = sqrtf(rx * rx + rz * rz); if (len > 0.0001f) { rx /= len; rz /= len; }
    ux = dy * rz - dz * 0.0f; uy = dz * rx - dx * rz; uz = -dy * rx;
    len = sqrtf(ux * ux + uy * uy + uz * uz); if (len > 0.0001f) { ux /= len; uy /= len; uz /= len; }
    burst_particles(w, w->muzzle_x, w->muzzle_y, w->muzzle_z, is_sg ? 7 : 3, 1.4f, 0.75f, 0.72f, 0.65f, 0.4f, 0.06f);
    for (p = 0; p < pellets; ++p) {
        float sx = (frand_world(w) - 0.5f) * 2.0f * base_spread, sy = (frand_world(w) - 0.5f) * 2.0f * base_spread;
        float pdx = dx + rx * sx + ux * sy, pdy = dy + uy * sy, pdz = dz + rz * sx + uz * sy;
        float pl = sqrtf(pdx * pdx + pdy * pdy + pdz * pdz), max_t, hx = 0, hy = 0, hz = 0;
        int part = 0, enemy_idx;
        pdx /= pl; pdy /= pl; pdz /= pl;
        max_t = ray_wall_dist(w, ox, oy, oz, pdx, pdy, pdz, 34.0f);
        enemy_idx = test_ray_enemies(w, ox, oy, oz, pdx, pdy, pdz, max_t, &part, &hx, &hy, &hz);
        if (enemy_idx >= 0) {
            float base_dmg = is_sg ? 15.5f : 26.0f, push = is_sg ? 0.24f : 0.08f;
            if (part == 1) { base_dmg = is_sg ? 31.0f : 74.0f; push = 0.15f; }
            else if (part == 3) base_dmg = is_sg ? 10.5f : 18.0f;
            damage_enemy(w, enemy_idx, base_dmg, part, pdx, pdz, push); w->hit_marker = 0.18f;
        } else {
            burst_particles(w, ox + pdx * max_t, oy + pdy * max_t, oz + pdz * max_t, 3, 1.6f, 0.85f, 0.7f, 0.4f, 0.85f, 0.04f);
        }
    }
}

static void start_reload(World *w, int manual) {
    int is_sg = w->weapon == 1, cap = is_sg ? 6 : 12, mag = is_sg ? w->shotgun_mag : w->pistol_mag, reserve = is_sg ? w->shotgun_reserve : w->pistol_reserve;
    if (w->reload_timer > 0.0f || mag >= cap) return;
    if (reserve <= 0) { if (manual) { assets_audio_play(SFX_DRYFIRE, 0.6f, 0.0f); world_set_message(w, "No reserve ammunition for this weapon.", 2.2f); } return; }
    w->reload_total = is_sg ? 1.65f : 1.15f; w->reload_timer = w->reload_total; assets_audio_play(SFX_RELOAD, 0.8f, 0.0f);
}

static void finish_reload(World *w) {
    int is_sg = w->weapon == 1, cap = is_sg ? 6 : 12;
    int *mag = is_sg ? &w->shotgun_mag : &w->pistol_mag, *reserve = is_sg ? &w->shotgun_reserve : &w->pistol_reserve;
    int need = cap - *mag, take = *reserve < need ? *reserve : need;
    *mag += take; *reserve -= take;
}

static void knife_attack(World *w) {
    int i, hits = 0; float fx, fz;
    if (w->knife_cd > 0.0f) return;
    w->knife_cd = 0.58f; w->knife_timer = 0.28f; w->reload_timer = 0.0f; assets_audio_play(SFX_KNIFE, 0.9f, 0.0f);
    fx = sinf(w->yaw); fz = cosf(w->yaw);
    if (w->grabbed_enemy >= 0) {
        int gi = w->grabbed_enemy;
        if (gi >= 0 && gi < WORLD_MAX_ENEMIES) {
            Enemy *e = &w->enemies[gi]; e->state = AI_STUN; e->stun_timer = 1.1f;
            damage_enemy(w, gi, 18.0f, 2, fx, fz, 0.5f);
        }
        w->grabbed_enemy = -1; w->invuln = 0.7f; world_set_message(w, "Knife counter! Broke the grab.", 2.0f);
        return;
    }
    for (i = 0; i < WORLD_MAX_ENEMIES; ++i) {
        Enemy *e = &w->enemies[i]; float dx, dz, d, dot;
        if (!e->active || e->state == AI_DEAD) continue;
        dx = e->x - w->px; dz = e->z - w->pz; d = sqrtf(dx * dx + dz * dz);
        if (d < 1.85f + e->scale * 0.2f && d > 0.001f) {
            dot = (dx * fx + dz * fz) / d;
            if (dot > 0.38f) { damage_enemy(w, i, e->type == EN_BOSS ? 24.0f : 38.0f, 2, fx, fz, 0.32f); hits++; }
        }
    }
    if (hits > 0) { w->hit_marker = 0.16f; w->rumble = 0.18f; }
}

static int line_clear(const World *w, float x0, float z0, float x1, float z1) {
    float dx = x1 - x0, dz = z1 - z0, d = sqrtf(dx * dx + dz * dz);
    if (d < 0.05f) return 1;
    return ray_wall_dist(w, x0, 1.3f, z0, dx / d, 0.0f, dz / d, d) >= d - 0.05f;
}

static void update_grab(World *w, const WorldInput *in, float dt) {
    int idx = w->grabbed_enemy;
    Enemy *e; float dx, dz, d;
    if (idx < 0 || idx >= WORLD_MAX_ENEMIES) { w->grabbed_enemy = -1; return; }
    e = &w->enemies[idx];
    if (!e->active || e->state == AI_DEAD) { w->grabbed_enemy = -1; return; }
    e->state = AI_GRAB; w->qte_time += dt; w->qte_progress -= dt * 0.1f;
    if (in->pressed & IN_CROSS) { w->qte_progress += 0.16f; assets_audio_play(SFX_HURT, 0.24f, 0.0f); w->rumble = 0.16f; }
    if (in->pressed & IN_CIRCLE) { w->qte_progress += 0.14f; w->rumble = 0.14f; }
    dx = e->x - w->px; dz = e->z - w->pz; d = sqrtf(dx * dx + dz * dz);
    if (d > 0.01f) e->yaw = atan2f(dx, dz);
    if (d > 0.92f) move_actor(w, &w->px, &w->pz, (dx / d) * dt * 2.0f, (dz / d) * dt * 2.0f, 0.38f, 1);
    if (w->qte_progress >= 1.0f) {
        e->state = AI_STUN; e->stun_timer = 1.25f;
        if (d > 0.01f) move_actor(w, &e->x, &e->z, (dx / d) * 1.5f, (dz / d) * 1.5f, 0.38f, 0);
        w->grabbed_enemy = -1; w->qte_progress = 0.0f; w->invuln = 1.1f;
        world_set_message(w, "Escaped the grab!", 2.0f); assets_audio_play(SFX_PUZZLE, 0.4f, 0.0f);
    } else if (w->qte_time >= 4.5f) {
        w->grabbed_enemy = -1; w->invuln = 0.0f;
        damage_player(w, e->type == EN_BRUTE ? 30.0f : 23.0f, e->x, e->z);
        e->state = AI_CHASE; e->attack_cd = 1.6f; w->qte_progress = 0.0f;
        world_set_message(w, "Shaken off, but mauled in the struggle.", 2.6f);
    }
}

static void update_enemies(World *w, const WorldInput *in, float dt) {
    int i, j; float pfx = sinf(w->yaw), pfz = cosf(w->yaw);
    if (w->grabbed_enemy >= 0) update_grab(w, in, dt);
    for (i = 0; i < WORLD_MAX_ENEMIES; ++i) {
        Enemy *e = &w->enemies[i];
        float dx, dz, dist, spd = 0.0f, mx = 0.0f, mz = 0.0f;
        if (!e->active || e->state == AI_DEAD) continue;
        if (e->flash_hit > 0.0f) e->flash_hit -= dt;
        e->attack_cd -= dt; e->growl_cd -= dt;
        if (e->growl_cd <= 0.0f) {
            float d = dist2d(e->x, e->z, w->px, w->pz);
            if (d < 14.0f) {
                float pan = clampf((e->x - w->px) * 0.08f, -0.9f, 0.9f);
                assets_audio_play(e->type == EN_BOSS ? SFX_BOSS : SFX_ZOMBIE, e->type == EN_BOSS ? 0.55f : 0.5f, pan);
            }
            e->growl_cd = 5.5f + frand_world(w) * 6.0f;
        }
        if (w->grabbed_enemy == i) continue;
        if (e->stun_timer > 0.0f || e->state == AI_STUN) {
            e->stun_timer -= dt; e->state = AI_STUN;
            if (e->stun_timer <= 0.0f) { e->stun_timer = 0.0f; e->state = AI_CHASE; e->alert = 1.2f; }
            continue;
        }
        dx = w->px - e->x; dz = w->pz - e->z; dist = sqrtf(dx * dx + dz * dz);
        if (dist > 0.01f) { dx /= dist; dz /= dist; }
        if (w->flashlight && dist > 0.1f) {
            float to_ex = e->x - w->px, to_ez = e->z - w->pz;
            float tl = sqrtf(to_ex * to_ex + to_ez * to_ez);
            if (tl > 0.1f && (pfx * to_ex + pfz * to_ez) / tl > 0.84f && dist < 13.5f && line_clear(w, w->px, w->pz, e->x, e->z)) {
                e->alert += dt * (0.65f + (13.5f - dist) * 0.06f);
            }
        }
        if (dist < 4.2f && line_clear(w, e->x, e->z, w->px, w->pz)) e->alert += dt * 1.6f;
        if (e->alert > 1.5f) e->alert = 1.5f;

        if (e->state == AI_PATROL || e->state == AI_INVESTIGATE) {
            if (e->alert > 0.9f || (dist < 3.2f && line_clear(w, e->x, e->z, w->px, w->pz))) {
                e->state = AI_CHASE; e->target_x = w->px; e->target_z = w->pz;
            } else {
                float tx, tz;
                e->state = AI_INVESTIGATE; tx = e->target_x; tz = e->target_z;
                if (dist2d(e->x, e->z, tx, tz) < 0.8f) {
                    e->alert -= dt * 0.22f; e->patrol_dir = -e->patrol_dir;
                    e->target_x = e->home_x + sinf(e->anim * 0.37f + (float)i) * 2.2f * e->patrol_dir;
                    e->target_z = e->home_z + cosf(e->anim * 0.29f + (float)i) * 1.6f;
                    tx = e->target_x; tz = e->target_z;
                }
                dx = tx - e->x; dz = tz - e->z;
                { float dl = sqrtf(dx * dx + dz * dz); if (dl > 0.01f) { dx /= dl; dz /= dl; } else { dx = 0; dz = 0; } }
                spd = e->speed * (e->type == EN_BOSS ? 0.4f : 0.34f);
                e->yaw = approach_angle(e->yaw, atan2f(dx, dz), dt * 2.6f);
                mx = dx * spd * dt; mz = dz * spd * dt;
            }
        }
        if (e->state == AI_CHASE) {
            e->target_x = w->px; e->target_z = w->pz;
            e->yaw = approach_angle(e->yaw, atan2f(w->px - e->x, w->pz - e->z), dt * (e->type == EN_RUNNER ? 7.5f : 4.2f));
            spd = e->speed * (1.0f - e->slow) * (0.86f + 0.14f * sinf(e->anim * 4.0f));
            if (w->grabbed_enemy >= 0) spd *= 0.4f;
            mx = sinf(e->yaw) * spd * dt; mz = cosf(e->yaw) * spd * dt;
            if (dist < 1.22f * e->scale + 0.2f && e->attack_cd <= 0.0f && w->grabbed_enemy < 0) {
                e->state = AI_WINDUP; e->attack_timer = e->type == EN_BOSS ? 0.72f : (e->type == EN_RUNNER ? 0.36f : 0.52f);
                mx = 0.0f; mz = 0.0f;
            }
        } else if (e->state == AI_WINDUP) {
            e->yaw = approach_angle(e->yaw, atan2f(w->px - e->x, w->pz - e->z), dt * 4.5f);
            e->attack_timer -= dt;
            if (e->attack_timer <= 0.0f) {
                e->state = AI_CHASE; e->attack_cd = e->type == EN_RUNNER ? 1.05f : (e->type == EN_BOSS ? 1.65f : 1.35f);
                if (dist < 1.65f * e->scale + 0.15f && w->grabbed_enemy < 0 && w->invuln <= 0.0f) {
                    int do_grab = e->type != EN_BOSS && e->type != EN_BRUTE && frand_world(w) < 0.38f;
                    if (do_grab) {
                        w->grabbed_enemy = i; e->state = AI_GRAB; w->qte_progress = 0.22f; w->qte_time = 0.0f;
                        world_set_message(w, "GRABBED! Mash CROSS / CIRCLE or press SQUARE for knife counter!", 4.0f);
                        assets_audio_play(SFX_HURT, 0.65f, 0.0f);
                    } else {
                        damage_player(w, e->type == EN_BOSS ? 29.0f : (e->type == EN_BRUTE ? 21.0f : 14.0f), e->x, e->z);
                        if (e->type == EN_BOSS) burst_particles(w, w->px, 0.2f, w->pz, 14, 3.0f, 0.5f, 0.42f, 0.3f, 0.7f, 0.08f);
                    }
                }
            }
        }
        if (mx != 0.0f || mz != 0.0f) { move_actor(w, &e->x, &e->z, mx, mz, 0.34f * e->scale, 0); e->anim += dt * spd * 3.4f; }
        else e->anim += dt * 0.9f;
        e->alert = clampf(e->alert - dt * 0.025f, 0.0f, 1.5f);
    }
    for (i = 0; i < WORLD_MAX_ENEMIES; ++i) {
        Enemy *a = &w->enemies[i];
        if (!a->active || a->state == AI_DEAD) continue;
        for (j = i + 1; j < WORLD_MAX_ENEMIES; ++j) {
            Enemy *b = &w->enemies[j]; float dx, dz, d, min_d;
            if (!b->active || b->state == AI_DEAD) continue;
            dx = b->x - a->x; dz = b->z - a->z; d = sqrtf(dx * dx + dz * dz);
            min_d = (a->scale + b->scale) * 0.42f;
            if (d < min_d && d > 0.001f) {
                float push = (min_d - d) * 0.5f;
                move_actor(w, &a->x, &a->z, -dx / d * push, -dz / d * push, 0.3f, 0);
                move_actor(w, &b->x, &b->z, dx / d * push, dz / d * push, 0.3f, 0);
            }
        }
    }
}

static int handle_modal(World *w, const WorldInput *in) {
    if (w->ui_mode == WORLD_UI_STATUE) {
        static const int target[3] = {0, 2, 3};
        if (in->pressed & IN_LEFT) { w->statue_sel = (w->statue_sel + 2) % 3; assets_audio_play(SFX_UI, 0.4f, 0.0f); }
        if (in->pressed & IN_RIGHT) { w->statue_sel = (w->statue_sel + 1) % 3; assets_audio_play(SFX_UI, 0.4f, 0.0f); }
        if (in->pressed & IN_CROSS) {
            w->statue_vals[w->statue_sel] = (w->statue_vals[w->statue_sel] + 1) % 4;
            assets_audio_play(SFX_DRYFIRE, 0.6f, 0.0f);
            if (w->statue_vals[0] == target[0] && w->statue_vals[1] == target[1] && w->statue_vals[2] == target[2]) {
                int i;
                w->statue_open = 1; w->ui_mode = WORLD_UI_NONE;
                if (!world_inv_add(w, IT_MED_SUN, 1)) add_pickup(w, IT_MED_SUN, 0, 0.1f, -2.5f, 1);
                for (i = 0; i < w->prop_count; ++i) if (w->props[i].type == PROP_STATUE) w->props[i].state = 1;
                world_set_message(w, "Statue released the SUN MEDALLION!", 4.5f);
                assets_audio_play(SFX_PUZZLE, 0.95f, 0.0f);
            }
        }
        if (in->pressed & IN_CIRCLE) { w->ui_mode = WORLD_UI_NONE; assets_audio_play(SFX_UI, 0.4f, 0.0f); }
        return 1;
    }
    if (w->ui_mode == WORLD_UI_SOCKET) {
        static const int med_types[3] = {IT_MED_SUN, IT_MED_WOLF, IT_MED_EAGLE};
        static const char *romans[3] = {"I", "II", "III"};
        if (in->pressed & IN_LEFT) { w->socket_choice = (w->socket_choice + 2) % 3; assets_audio_play(SFX_UI, 0.4f, 0.0f); }
        if (in->pressed & IN_RIGHT) { w->socket_choice = (w->socket_choice + 1) % 3; assets_audio_play(SFX_UI, 0.4f, 0.0f); }
        if (in->pressed & IN_CROSS) {
            int mt = med_types[w->socket_choice], found = world_inv_has(w, mt);
            if (!found) { world_set_message(w, "You do not carry this medallion. Search the precinct and statue.", 3.2f); assets_audio_play(SFX_DRYFIRE, 0.6f, 0.0f); }
            else if (w->socket_choice == w->ui_socket) {
                w->sockets_filled[w->ui_socket] = 1; world_inv_remove_index(w, found - 1); assets_audio_play(SFX_PUZZLE, 0.85f, 0.0f);
                if (w->sockets_filled[0] && w->sockets_filled[1] && w->sockets_filled[2] && !w->boss_awake) {
                    int i;
                    w->boss_awake = 1; w->ui_mode = WORLD_UI_NONE; w->alarm_flash = 1.0f; w->cam.shake = 0.6f;
                    for (i = 0; i < WORLD_MAX_ENEMIES; ++i) {
                        if (w->enemies[i].type == EN_BOSS) { w->enemies[i].active = 1; w->enemies[i].state = AI_CHASE; w->enemies[i].alert = 1.5f; w->enemies[i].hp = w->enemies[i].max_hp; }
                    }
                    world_set_message(w, "All medallions aligned. CONTAINMENT BREACH - eliminate the Mutant Warden!", 7.0f);
                    assets_audio_play(SFX_BOSS, 1.0f, 0.0f);
                } else { world_set_message(w, "Medallion seated. Socket lock disengaged.", 3.0f); w->ui_mode = WORLD_UI_NONE; }
            } else {
                char tmp[160];
                snprintf(tmp, sizeof(tmp), "The crest rejects socket %s. Check the numeral on the medallion.", romans[w->ui_socket]);
                world_set_message(w, tmp, 3.4f); assets_audio_play(SFX_DRYFIRE, 0.9f, 0.0f); w->cam.shake += 0.12f;
            }
        }
        if (in->pressed & IN_CIRCLE) { w->ui_mode = WORLD_UI_NONE; assets_audio_play(SFX_UI, 0.4f, 0.0f); }
        return 1;
    }
    return 0;
}

static void pickup_item(World *w, int slot) {
    WorldPickup *p = &w->pickups[slot];
    int ok = 0;
    if (!p->active) return;
    if (p->type == IT_SHOTGUN) {
        ok = world_inv_add(w, IT_SHOTGUN, 1);
        if (ok) {
            w->has_shotgun = 1;
            w->weapon = 1;
            w->shotgun_mag = 4;
            if (!world_inv_add(w, IT_SHELLS, 8)) w->shotgun_reserve += 8;
            world_set_message(w, "Acquired R870 Tactical Shotgun and buckshot shells!", 4.0f);
        }
    } else {
        ok = world_inv_add(w, p->type, p->qty);
        if (ok) {
            if (p->type == IT_KEYCARD) world_set_message(w, "Picked up Security Keycard Lv.3. It opens the final Exit Terminal.", 4.0f);
            else {
                char tmp[128];
                snprintf(tmp, sizeof(tmp), "Picked up %s.", world_item_name(p->type));
                world_set_message(w, tmp, 2.8f);
            }
        }
    }
    if (!ok) {
        world_set_message(w, "The attaché case is full. Combine or use items first.", 3.0f);
        assets_audio_play(SFX_DRYFIRE, 0.55f, 0.0f);
        return;
    }
    p->active = 0;
    assets_audio_play(SFX_PICKUP, 0.85f, 0.0f);
}

static float dist_to_door(const WorldDoor *d, float x, float z) {
    float dcx, dcz;
    door_center(d, &dcx, &dcz);
    return dist2d(x, z, dcx, dcz);
}

static void update_interactions(World *w, const WorldInput *in) {
    float best = 99.0f;
    int kind = 0, index = -1, i;
    w->prompt[0] = '\0';

    for (i = 0; i < WORLD_DOOR_COUNT; ++i) {
        float d = dist_to_door(&w->doors[i], w->px, w->pz);
        if (d < 2.45f && d < best) { best = d; kind = 1; index = i; }
    }
    for (i = 0; i < WORLD_MAX_PICKUPS; ++i) {
        if (!w->pickups[i].active) continue;
        {
            float d = dist2d(w->px, w->pz, w->pickups[i].x, w->pickups[i].z);
            if (d < 1.65f && d - 0.25f < best) { best = d - 0.25f; kind = 2; index = i; }
        }
    }
    for (i = 0; i < w->prop_count; ++i) {
        const WorldProp *p = &w->props[i];
        float d = dist2d(w->px, w->pz, p->x, p->z);
        if (p->type == PROP_TYPEWRITER && d < 2.2f && d < best) { best = d; kind = 3; index = i; }
        else if (p->type == PROP_STATUE && !w->statue_open && d < 2.8f && d < best) { best = d; kind = 4; index = i; }
        else if (p->type == PROP_SOCKET && !w->sockets_filled[p->param] && d < 2.25f && d < best) { best = d; kind = 5; index = i; }
        else if (p->type == PROP_TERMINAL && p->param == 1 && d < 2.5f && d < best) { best = d; kind = 6; index = i; }
    }

    if (kind == 1) {
        const WorldDoor *d = &w->doors[index];
        int other = (w->current_zone == d->room_a) ? d->room_b : d->room_a;
        snprintf(w->prompt, sizeof(w->prompt), "[CROSS] %s door to %s", d->target > 0.5f ? "Close" : "Open", w->rooms[other].name);
    } else if (kind == 2) {
        snprintf(w->prompt, sizeof(w->prompt), "[CROSS] Take %s", world_item_name(w->pickups[index].type));
    } else if (kind == 3) {
        snprintf(w->prompt, sizeof(w->prompt), "[CROSS] Typewriter: Save checkpoint & heal");
    } else if (kind == 4) {
        snprintf(w->prompt, sizeof(w->prompt), "[CROSS] Examine the three-crest statue");
    } else if (kind == 5) {
        static const char *romans[3] = {"I", "II", "III"};
        int sidx = w->props[index].param;
        snprintf(w->prompt, sizeof(w->prompt), "[CROSS] Medallion socket %s (check medallion numerals)", romans[sidx]);
    } else if (kind == 6) {
        if (w->keycard_used) snprintf(w->prompt, sizeof(w->prompt), "Exit gate unlocked - proceed through the gate");
        else if (!w->boss_dead) snprintf(w->prompt, sizeof(w->prompt), "Exit terminal locked: neutralize the bio-hazard threat");
        else if (!world_inv_has(w, IT_KEYCARD)) snprintf(w->prompt, sizeof(w->prompt), "Requires Security Keycard Lv.3 (Lab / Archive)");
        else snprintf(w->prompt, sizeof(w->prompt), "[CROSS] Swipe Security Keycard at Exit Terminal");
    }
    if (w->gate_open > 0.88f && w->px > 33.0f) {
        snprintf(w->prompt, sizeof(w->prompt), "[CROSS] Escape the precinct");
        if (in->pressed & IN_CROSS) { w->won = 1; return; }
    }

    if (!(in->pressed & IN_CROSS) || kind == 0) return;
    if (kind == 1) {
        WorldDoor *d = &w->doors[index];
        d->target = d->target > 0.5f ? 0.0f : 1.0f;
        assets_audio_play(SFX_DOOR, 0.85f, 0.0f);
        world_emit_noise(w, d->hinge_x, d->hinge_z, 5.0f);
    } else if (kind == 2) {
        pickup_item(w, index);
    } else if (kind == 3) {
        world_save_checkpoint(w);
    } else if (kind == 4) {
        w->ui_mode = WORLD_UI_STATUE;
        w->statue_sel = 0;
        assets_audio_play(SFX_UI, 0.6f, 0.0f);
    } else if (kind == 5) {
        w->ui_mode = WORLD_UI_SOCKET;
        w->ui_socket = w->props[index].param;
        w->socket_choice = 0;
        assets_audio_play(SFX_UI, 0.6f, 0.0f);
    } else if (kind == 6) {
        if (w->boss_dead && !w->keycard_used && world_inv_has(w, IT_KEYCARD)) {
            w->keycard_used = 1;
            w->gate_opening = 1;
            w->alarm_flash = 1.0f;
            world_set_message(w, "Keycard accepted. Emergency exit gate opening!", 5.0f);
            assets_audio_play(SFX_PUZZLE, 1.0f, 0.0f);
        }
    }
}

static void update_camera(World *w, const WorldInput *in, float dt) {
    float aim_target = (in->down & (IN_L1 | IN_L2)) && w->grabbed_enemy < 0 && w->knife_timer <= 0.0f ? 1.0f : 0.0f;
    float lx, ly, lz, rx, rz, shoulder, dist, px_x, px_z, dx, dy, dz, d;
    float eye_x, eye_y, eye_z, safe_t;
    GameCamera *c = &w->cam;

    w->aim_blend += (aim_target - w->aim_blend) * (1.0f - expf(-11.0f * dt));
    c->aim_blend = w->aim_blend;
    if (w->ui_mode == WORLD_UI_NONE && w->grabbed_enemy < 0) {
        c->yaw = wrap_pi(c->yaw + in->look_x * dt * 2.7f);
        c->pitch = clampf(c->pitch + in->look_y * dt * 2.1f, -0.55f, 0.55f);
    }
    c->fov = lerpf(65.0f, 47.0f, w->aim_blend);

    lx = sinf(c->yaw) * cosf(c->pitch);
    ly = sinf(c->pitch);
    lz = cosf(c->yaw) * cosf(c->pitch);
    rx = -cosf(c->yaw); rz = sinf(c->yaw);

    shoulder = lerpf(0.32f, 0.76f, w->aim_blend);
    dist = lerpf(3.05f, 1.62f, w->aim_blend);
    if (w->grabbed_enemy >= 0) { dist += 0.7f; shoulder *= 0.5f; }

    px_x = w->px + rx * shoulder;
    px_z = w->pz + rz * shoulder;
    eye_x = px_x - lx * dist;
    eye_y = (1.48f - ly * dist) + (1.0f - w->aim_blend) * 0.12f;
    eye_z = px_z - lz * dist;

    {
        float vx = eye_x - px_x, vy = eye_y - 1.48f, vz = eye_z - px_z;
        float vl = sqrtf(vx * vx + vy * vy + vz * vz);
        if (vl > 0.05f) {
            float wall_d = ray_wall_dist(w, px_x, 1.48f, px_z, vx / vl, vy / vl, vz / vl, vl);
            safe_t = wall_d < vl ? clampf((wall_d - 0.16f) / vl, 0.2f, 1.0f) : 1.0f;
            eye_x = lerpf(px_x, eye_x, safe_t);
            eye_y = lerpf(1.48f, eye_y, safe_t);
            eye_z = lerpf(px_z, eye_z, safe_t);
        }
    }
    {
        float k = 1.0f - expf(-15.0f * dt);
        c->eye_x = lerpf(c->eye_x, eye_x, k);
        c->eye_y = lerpf(c->eye_y, eye_y, k);
        c->eye_z = lerpf(c->eye_z, eye_z, k);
    }
    dx = px_x + lx * 10.0f; dy = 1.48f + ly * 10.0f;
    dz = px_z + lz * 10.0f;
    c->target_x = lerpf(c->target_x, dx, 1.0f - expf(-20.0f * dt));
    c->target_y = lerpf(c->target_y, dy, 1.0f - expf(-20.0f * dt));
    c->target_z = lerpf(c->target_z, dz, 1.0f - expf(-20.0f * dt));

    c->shake *= expf(-9.0f * dt);
    if (c->shake > 0.001f) {
        float sx = (frand_world(w) - 0.5f) * c->shake;
        float sy = (frand_world(w) - 0.5f) * c->shake;
        c->eye_x += sx; c->eye_y += sy;
        c->target_x -= sx * 0.5f; c->target_y -= sy;
    }
    d = dist2d(c->eye_x, c->eye_z, c->target_x, c->target_z);
    if (d < 0.05f) c->target_z += 0.2f;
}

static void update_laser_and_muzzle(World *w) {
    float fx = sinf(w->yaw), fz = cosf(w->yaw), rx = -cosf(w->yaw), rz = sinf(w->yaw);
    float is_sg = (w->weapon == 1) ? 1.0f : 0.0f;
    float r_off = 0.28f + 0.08f * w->aim_blend;
    float f_off = lerpf(0.44f, 0.78f, is_sg);
    float y_off = lerpf(1.37f, 1.33f, is_sg) - (w->reload_timer > 0.0f ? 0.2f : 0.0f);
    float dx, dy, dz, len, wall_t, hx, hy, hz;
    int part;

    w->muzzle_x = w->px + rx * r_off + fx * f_off;
    w->muzzle_y = y_off;
    w->muzzle_z = w->pz + rz * r_off + fz * f_off;

    dx = w->cam.target_x - w->cam.eye_x;
    dy = w->cam.target_y - w->cam.eye_y;
    dz = w->cam.target_z - w->cam.eye_z;
    len = sqrtf(dx * dx + dy * dy + dz * dz);
    if (len < 0.001f) { dx = fx; dy = 0; dz = fz; len = 1.0f; }
    dx /= len; dy /= len; dz /= len;
    wall_t = ray_wall_dist(w, w->cam.eye_x, w->cam.eye_y, w->cam.eye_z, dx, dy, dz, 32.0f);
    w->crosshair_target = test_ray_enemies(w, w->cam.eye_x, w->cam.eye_y, w->cam.eye_z, dx, dy, dz, wall_t, &part, &hx, &hy, &hz);
    if (w->crosshair_target >= 0) { w->laser_x = hx; w->laser_y = hy; w->laser_z = hz; }
    else { w->laser_x = w->cam.eye_x + dx * wall_t; w->laser_y = w->cam.eye_y + dy * wall_t; w->laser_z = w->cam.eye_z + dz * wall_t; }
    w->laser_valid = 1;
}

void world_update(World *w, const WorldInput *in_arg, float dt) {
    WorldInput in_copy = *in_arg;
    const WorldInput *in = &in_copy;
    int i;
    float aiming, sprinting, move_len, vx = 0.0f, vz = 0.0f, speed, fwd_x, fwd_z, right_x, right_z;

    w->time_played += dt;
    w->message_timer = (w->message_timer > 0.0f) ? w->message_timer - dt : 0.0f;
    w->transition_timer = (w->transition_timer > 0.0f) ? w->transition_timer - dt : 0.0f;
    w->zone_banner_timer = (w->zone_banner_timer > 0.0f) ? w->zone_banner_timer - dt : 0.0f;
    w->damage_flash = (w->damage_flash > 0.0f) ? w->damage_flash - dt * 1.8f : 0.0f;
    w->alarm_flash = (w->alarm_flash > 0.0f) ? w->alarm_flash - dt * 0.65f : 0.0f;
    w->hit_marker = (w->hit_marker > 0.0f) ? w->hit_marker - dt : 0.0f;
    w->muzzle_timer = (w->muzzle_timer > 0.0f) ? w->muzzle_timer - dt : 0.0f;
    w->fire_cd -= dt;
    w->knife_cd -= dt;
    w->knife_timer = (w->knife_timer > 0.0f) ? w->knife_timer - dt : 0.0f;
    w->invuln = (w->invuln > 0.0f) ? w->invuln - dt : 0.0f;
    w->hurt_timer = (w->hurt_timer > 0.0f) ? w->hurt_timer - dt : 0.0f;
    w->recoil_kick *= expf(-12.0f * dt);
    w->rumble = (w->rumble > 0.0f) ? w->rumble - dt : 0.0f;

    for (i = 0; i < WORLD_DOOR_COUNT; ++i) {
        WorldDoor *d = &w->doors[i];
        float diff = d->target - d->open;
        if (diff > 0.0f) { d->open += dt * 0.78f; if (d->open > d->target) d->open = d->target; }
        else if (diff < 0.0f) { d->open -= dt * 0.78f; if (d->open < d->target) d->open = d->target; }
        if (d->open < 0.0f) d->open = 0.0f;
        if (d->open > 1.0f) d->open = 1.0f;
    }
    if (w->gate_opening && w->gate_open < 1.0f) {
        w->gate_open += dt * 0.36f;
        if (w->gate_open > 1.0f) w->gate_open = 1.0f;
    }

    update_particles(w, dt);
    w->prompt[0] = '\0';

    if (handle_modal(w, in)) {
        update_camera(w, in, dt);
        update_laser_and_muzzle(w);
        return;
    }

    if (in->pressed & IN_UP) {
        w->flashlight = !w->flashlight;
        assets_audio_play(SFX_UI, 0.4f, 0.0f);
        world_set_message(w, w->flashlight ? "Flashlight ON." : "Flashlight OFF. Harder for infected to spot you.", 2.4f);
    }
    if (in->pressed & IN_LEFT) {
        if (w->weapon == 0 && w->has_shotgun) { w->weapon = 1; world_set_message(w, "Equipped R870 Shotgun.", 1.6f); assets_audio_play(SFX_UI, 0.45f, 0.0f); }
    }
    if (in->pressed & IN_RIGHT) {
        if (w->weapon == 1 || !w->has_shotgun) { w->weapon = 0; world_set_message(w, "Equipped P99 Pistol.", 1.6f); assets_audio_play(SFX_UI, 0.45f, 0.0f); }
    }

    aiming = (in->down & (IN_L1 | IN_L2)) ? 1.0f : 0.0f;
    fwd_x = sinf(w->cam.yaw); fwd_z = cosf(w->cam.yaw);
    right_x = -cosf(w->cam.yaw); right_z = sinf(w->cam.yaw);
    vx = right_x * in->move_x + fwd_x * in->move_y;
    vz = right_z * in->move_x + fwd_z * in->move_y;
    move_len = sqrtf(vx * vx + vz * vz);
    if (move_len > 1.0f) { vx /= move_len; vz /= move_len; move_len = 1.0f; }

    /* Quick 180-degree turn: pull stick back + Cross or Circle, or D-pad Down + Cross/Circle. */
    if ((in->move_y < -0.78f || (in->down & IN_DOWN)) && (in->pressed & (IN_CROSS | IN_CIRCLE)) && w->grabbed_enemy < 0) {
        w->yaw = wrap_pi(w->yaw + PI_F);
        w->cam.yaw = wrap_pi(w->cam.yaw + PI_F);
        w->cam.shake += 0.08f;
        w->reload_timer = 0.0f;
        in_copy.pressed &= ~(IN_CROSS | IN_CIRCLE);
        in_copy.down &= ~IN_CROSS;
        assets_audio_play(SFX_STEP, 0.75f, 0.0f);
    }

    if (w->grabbed_enemy < 0) {
        sprinting = ((in->down & (IN_CIRCLE | IN_L3)) && move_len > 0.25f && !aiming && w->stamina > 4.0f) ? 1.0f : 0.0f;
        if (sprinting) w->stamina = clampf(w->stamina - dt * 23.0f, 0.0f, 100.0f);
        else w->stamina = clampf(w->stamina + dt * 17.0f, 0.0f, 100.0f);
        speed = aiming > 0.5f ? 1.45f : (sprinting ? 4.35f : 2.45f);
        if (w->reload_timer > 0.0f && !sprinting) speed *= 0.82f;
        if (move_len > 0.05f) {
            move_actor(w, &w->px, &w->pz, vx * speed * dt, vz * speed * dt, 0.37f, 1);
            w->walk_amount = lerpf(w->walk_amount, sprinting ? 1.5f : 1.0f, dt * 8.0f);
            w->step_phase += dt * (sprinting ? 10.5f : (aiming > 0.5f ? 5.0f : 7.2f));
            if (sinf(w->step_phase) * sinf(w->step_phase - dt * 6.0f) <= 0.0f) {
                assets_audio_play(SFX_STEP, sprinting ? 0.6f : 0.36f, (frand_world(w) - 0.5f) * 0.3f);
                if (sprinting) world_emit_noise(w, w->px, w->pz, 5.5f);
            }
        } else {
            w->walk_amount = lerpf(w->walk_amount, 0.0f, dt * 8.0f);
        }
        if (aiming > 0.5f) w->yaw = approach_angle(w->yaw, w->cam.yaw, dt * 15.0f);
        else if (move_len > 0.1f) w->yaw = approach_angle(w->yaw, atan2f(vx, vz), dt * 11.0f);
    }

    if (w->reload_timer > 0.0f) {
        w->reload_timer -= dt;
        if (w->reload_timer <= 0.0f) { w->reload_timer = 0.0f; finish_reload(w); }
    }
    if (in->pressed & IN_R3) start_reload(w, 1);
    if (in->pressed & IN_SQUARE) knife_attack(w);
    if (w->grabbed_enemy < 0 && w->knife_timer <= 0.05f && (in->down & (IN_R1 | IN_R2))) fire_weapon(w);

    update_enemies(w, in, dt);
    update_interactions(w, in);

    {
        int z = zone_at(w, w->px, w->pz);
        if (z >= 0 && z != w->current_zone) {
            w->last_zone = w->current_zone;
            w->current_zone = z;
            w->transition_timer = 1.15f;
            w->zone_banner_timer = 4.5f;
            assets_audio_play(SFX_DOOR, 0.55f, 0.0f);
        }
    }

    update_camera(w, in, dt);
    update_laser_and_muzzle(w);

    if (w->gate_open > 0.85f && w->px > 38.55f && w->pz > -22.0f && w->pz < -14.0f) {
        w->won = 1;
        assets_audio_play(SFX_PUZZLE, 1.0f, 0.0f);
    }
}
