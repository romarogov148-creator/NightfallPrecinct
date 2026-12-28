#include "graphics.h"
#include "assets_proc.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <tiny3d.h>
#include <matrix.h>

#define PI_G 3.14159265358979323846f
#define FONT_TEX_W 128
#define FONT_TEX_H 64

typedef struct { float m[16]; } Mat4;

static u32 g_font_offset = 0;
static float g_render_time = 0.0f;
static int g_graphics_ready = 0;
static float g_view_fx = 0, g_view_fy = 0, g_view_fz = 1, g_view_ex = 0, g_view_ey = 0, g_view_ez = 0;
static float g_lamp_fl[128];

static const unsigned char g_font5x7[95][5] = {
    {0x00, 0x00, 0x00, 0x00, 0x00},
    {0x00, 0x00, 0x5f, 0x00, 0x00},
    {0x00, 0x07, 0x00, 0x07, 0x00},
    {0x14, 0x7f, 0x14, 0x7f, 0x14},
    {0x24, 0x2a, 0x7f, 0x2a, 0x12},
    {0x23, 0x13, 0x08, 0x64, 0x62},
    {0x36, 0x49, 0x56, 0x20, 0x50},
    {0x00, 0x08, 0x07, 0x03, 0x00},
    {0x00, 0x1c, 0x22, 0x41, 0x00},
    {0x00, 0x41, 0x22, 0x1c, 0x00},
    {0x2a, 0x1c, 0x7f, 0x1c, 0x2a},
    {0x08, 0x08, 0x3e, 0x08, 0x08},
    {0x00, 0x80, 0x70, 0x30, 0x00},
    {0x08, 0x08, 0x08, 0x08, 0x08},
    {0x00, 0x00, 0x60, 0x60, 0x00},
    {0x20, 0x10, 0x08, 0x04, 0x02},
    {0x3e, 0x51, 0x49, 0x45, 0x3e},
    {0x00, 0x42, 0x7f, 0x40, 0x00},
    {0x72, 0x49, 0x49, 0x49, 0x46},
    {0x21, 0x41, 0x49, 0x4d, 0x33},
    {0x18, 0x14, 0x12, 0x7f, 0x10},
    {0x27, 0x45, 0x45, 0x45, 0x39},
    {0x3c, 0x4a, 0x49, 0x49, 0x31},
    {0x41, 0x21, 0x11, 0x09, 0x07},
    {0x36, 0x49, 0x49, 0x49, 0x36},
    {0x46, 0x49, 0x49, 0x29, 0x1e},
    {0x00, 0x00, 0x14, 0x00, 0x00},
    {0x00, 0x40, 0x34, 0x00, 0x00},
    {0x00, 0x08, 0x14, 0x22, 0x41},
    {0x14, 0x14, 0x14, 0x14, 0x14},
    {0x00, 0x41, 0x22, 0x14, 0x08},
    {0x02, 0x01, 0x59, 0x09, 0x06},
    {0x3e, 0x41, 0x5d, 0x59, 0x4e},
    {0x7c, 0x12, 0x11, 0x12, 0x7c},
    {0x7f, 0x49, 0x49, 0x49, 0x36},
    {0x3e, 0x41, 0x41, 0x41, 0x22},
    {0x7f, 0x41, 0x41, 0x41, 0x3e},
    {0x7f, 0x49, 0x49, 0x49, 0x41},
    {0x7f, 0x09, 0x09, 0x09, 0x01},
    {0x3e, 0x41, 0x41, 0x51, 0x73},
    {0x7f, 0x08, 0x08, 0x08, 0x7f},
    {0x00, 0x41, 0x7f, 0x41, 0x00},
    {0x20, 0x40, 0x41, 0x3f, 0x01},
    {0x7f, 0x08, 0x14, 0x22, 0x41},
    {0x7f, 0x40, 0x40, 0x40, 0x40},
    {0x7f, 0x02, 0x1c, 0x02, 0x7f},
    {0x7f, 0x04, 0x08, 0x10, 0x7f},
    {0x3e, 0x41, 0x41, 0x41, 0x3e},
    {0x7f, 0x09, 0x09, 0x09, 0x06},
    {0x3e, 0x41, 0x51, 0x21, 0x5e},
    {0x7f, 0x09, 0x19, 0x29, 0x46},
    {0x26, 0x49, 0x49, 0x49, 0x32},
    {0x03, 0x01, 0x7f, 0x01, 0x03},
    {0x3f, 0x40, 0x40, 0x40, 0x3f},
    {0x1f, 0x20, 0x40, 0x20, 0x1f},
    {0x3f, 0x40, 0x38, 0x40, 0x3f},
    {0x63, 0x14, 0x08, 0x14, 0x63},
    {0x03, 0x04, 0x78, 0x04, 0x03},
    {0x61, 0x59, 0x49, 0x4d, 0x43},
    {0x00, 0x7f, 0x41, 0x41, 0x41},
    {0x02, 0x04, 0x08, 0x10, 0x20},
    {0x00, 0x41, 0x41, 0x41, 0x7f},
    {0x04, 0x02, 0x01, 0x02, 0x04},
    {0x40, 0x40, 0x40, 0x40, 0x40},
    {0x00, 0x03, 0x07, 0x08, 0x00},
    {0x20, 0x54, 0x54, 0x78, 0x40},
    {0x7f, 0x28, 0x44, 0x44, 0x38},
    {0x38, 0x44, 0x44, 0x44, 0x28},
    {0x38, 0x44, 0x44, 0x28, 0x7f},
    {0x38, 0x54, 0x54, 0x54, 0x18},
    {0x00, 0x08, 0x7e, 0x09, 0x02},
    {0x18, 0xa4, 0xa4, 0x9c, 0x78},
    {0x7f, 0x08, 0x04, 0x04, 0x78},
    {0x00, 0x44, 0x7d, 0x40, 0x00},
    {0x20, 0x40, 0x40, 0x3d, 0x00},
    {0x7f, 0x10, 0x28, 0x44, 0x00},
    {0x00, 0x41, 0x7f, 0x40, 0x00},
    {0x7c, 0x04, 0x78, 0x04, 0x78},
    {0x7c, 0x08, 0x04, 0x04, 0x78},
    {0x38, 0x44, 0x44, 0x44, 0x38},
    {0xfc, 0x18, 0x24, 0x24, 0x18},
    {0x18, 0x24, 0x24, 0x18, 0xfc},
    {0x7c, 0x08, 0x04, 0x04, 0x08},
    {0x48, 0x54, 0x54, 0x54, 0x24},
    {0x04, 0x04, 0x3f, 0x44, 0x24},
    {0x3c, 0x40, 0x40, 0x20, 0x7c},
    {0x1c, 0x20, 0x40, 0x20, 0x1c},
    {0x3c, 0x40, 0x30, 0x40, 0x3c},
    {0x44, 0x28, 0x10, 0x28, 0x44},
    {0x4c, 0x90, 0x90, 0x90, 0x7c},
    {0x44, 0x64, 0x54, 0x4c, 0x44},
    {0x00, 0x08, 0x36, 0x41, 0x00},
    {0x00, 0x00, 0x77, 0x00, 0x00},
    {0x00, 0x41, 0x36, 0x08, 0x00},
    {0x02, 0x01, 0x02, 0x04, 0x02},
};

static Mat4 mat_id(void) {
    Mat4 r; memset(&r, 0, sizeof(r));
    r.m[0] = 1; r.m[5] = 1; r.m[10] = 1; r.m[15] = 1;
    return r;
}

static Mat4 mat_mul(Mat4 a, Mat4 b) {
    Mat4 r; int rr, cc, k;
    for (cc = 0; cc < 4; ++cc) {
        for (rr = 0; rr < 4; ++rr) {
            float s = 0.0f;
            for (k = 0; k < 4; ++k) s += a.m[k * 4 + rr] * b.m[cc * 4 + k];
            r.m[cc * 4 + rr] = s;
        }
    }
    return r;
}

static Mat4 mat_t(float x, float y, float z) { Mat4 r = mat_id(); r.m[12] = x; r.m[13] = y; r.m[14] = z; return r; }
static Mat4 mat_s(float x, float y, float z) { Mat4 r = mat_id(); r.m[0] = x; r.m[5] = y; r.m[10] = z; return r; }

static Mat4 mat_ry(float a) {
    Mat4 r = mat_id(); float c = cosf(a), s = sinf(a);
    r.m[0] = c; r.m[8] = s; r.m[2] = -s; r.m[10] = c;
    return r;
}

static Mat4 mat_rx(float a) {
    Mat4 r = mat_id(); float c = cosf(a), s = sinf(a);
    r.m[5] = c; r.m[9] = -s; r.m[6] = s; r.m[10] = c;
    return r;
}

static Mat4 mat_rz(float a) {
    Mat4 r = mat_id(); float c = cosf(a), s = sinf(a);
    r.m[0] = c; r.m[4] = -s; r.m[1] = s; r.m[5] = c;
    return r;
}

static Mat4 trs(float x, float y, float z, float yaw, float pitch, float roll, float sx, float sy, float sz) {
    Mat4 m = mat_t(x, y, z);
    m = mat_mul(m, mat_ry(yaw));
    m = mat_mul(m, mat_rx(pitch));
    m = mat_mul(m, mat_rz(roll));
    m = mat_mul(m, mat_s(sx, sy, sz));
    return m;
}

static void mat_point(Mat4 m, float x, float y, float z, float *ox, float *oy, float *oz) {
    *ox = m.m[0] * x + m.m[4] * y + m.m[8] * z + m.m[12];
    *oy = m.m[1] * x + m.m[5] * y + m.m[9] * z + m.m[13];
    *oz = m.m[2] * x + m.m[6] * y + m.m[10] * z + m.m[14];
}

static void mat_dir(Mat4 m, float x, float y, float z, float *ox, float *oy, float *oz) {
    float vx = m.m[0] * x + m.m[4] * y + m.m[8] * z;
    float vy = m.m[1] * x + m.m[5] * y + m.m[9] * z;
    float vz = m.m[2] * x + m.m[6] * y + m.m[10] * z;
    float l = sqrtf(vx * vx + vy * vy + vz * vz);
    if (l < 0.00001f) l = 1.0f;
    *ox = vx / l; *oy = vy / l; *oz = vz / l;
}

static void camera_basis(const GameCamera *c, float *fx, float *fy, float *fz, float *rx, float *rz) {
    float x = c->target_x - c->eye_x, y = c->target_y - c->eye_y, z = c->target_z - c->eye_z;
    float l = sqrtf(x * x + y * y + z * z);
    if (l < 0.0001f) { x = 0; y = 0; z = 1; l = 1.0f; }
    *fx = x / l; *fy = y / l; *fz = z / l;
    *rx = -*fz; *rz = *fx;
    l = sqrtf(*rx * *rx + *rz * *rz);
    if (l < 0.0001f) { *rx = 1.0f; *rz = 0.0f; } else { *rx /= l; *rz /= l; }
}

static void set_3d_camera(const GameCamera *c) {
    MATRIX mv, proj;
    float *m = (float *)&mv;
    float fx, fy, fz, rx, rz, ux, uy, uz, l;
    camera_basis(c, &fx, &fy, &fz, &rx, &rz);
    ux = -rz * fy;
    uy = rz * fx - rx * fz;
    uz = rx * fy;
    l = sqrtf(ux * ux + uy * uy + uz * uz);
    if (l < 0.001f) { ux = 0; uy = 1; uz = 0; } else { ux /= l; uy /= l; uz /= l; }
    m[0] = rx; m[4] = 0.0f; m[8] = rz; m[12] = -(rx * c->eye_x + rz * c->eye_z);
    m[1] = ux; m[5] = uy; m[9] = uz; m[13] = -(ux * c->eye_x + uy * c->eye_y + uz * c->eye_z);
    m[2] = fx; m[6] = fy; m[10] = fz; m[14] = -(fx * c->eye_x + fy * c->eye_y + fz * c->eye_z);
    m[3] = 0.0f; m[7] = 0.0f; m[11] = 0.0f; m[15] = 1.0f;
    {
        float half_rad = c->fov * 0.00872664626f * 0.5f;
        float fscale = 540.0f / tanf(half_rad);
        memset(&proj, 0, sizeof(proj));
        proj.data[0][0] = fscale;
        proj.data[1][1] = -fscale;
        proj.data[2][2] = 1.0f;
        proj.data[2][3] = 1.0f;
    }
    g_view_fx = fx; g_view_fy = fy; g_view_fz = fz;
    g_view_ex = c->eye_x; g_view_ey = c->eye_y; g_view_ez = c->eye_z;
    tiny3d_Project3D();
    tiny3d_SetProjectionMatrix(&proj);
    tiny3d_SetMatrixModelView(&mv);
    tiny3d_SetLightsOff();
}

static int room_index_at(const World *w, float x, float z) {
    int i;
    for (i = 0; i < WORLD_ROOM_COUNT; ++i) {
        const WorldRoom *r = &w->rooms[i];
        if (x >= r->xmin && x <= r->xmax && z >= r->zmin && z <= r->zmax) return i;
    }
    return w->current_zone;
}

static float lamp_flicker(int index, int style) {
    float t = g_render_time, seed = (float)index * 2.37f;
    float wave = 0.78f + 0.22f * sinf(t * (4.3f + (float)(index % 3)) + seed);
    float buzz = sinf(t * 37.0f + seed * 3.0f) * sinf(t * 11.7f + seed);
    if (style == 0 && buzz > 0.52f) wave *= 0.2f;
    if (style == 4) wave = 0.55f + 0.45f * sinf(t * 6.5f + seed);
    return wave < 0.08f ? 0.08f : wave;
}

static void shade_color(const World *w, float wx, float wy, float wz, float nx, float ny, float nz,
                        int tex_id, float u, float v, float br, float bg, float bb,
                        float tr, float tg, float tb, float alpha, float emissive,
                        float *or, float *og, float *ob, float *oa) {
    static const float amb[5][3] = {
        {0.16f, 0.21f, 0.24f}, {0.11f, 0.18f, 0.19f}, {0.20f, 0.16f, 0.12f},
        {0.12f, 0.22f, 0.25f}, {0.15f, 0.13f, 0.14f}
    };
    static const float fogc[5][3] = {
        {0.018f, 0.034f, 0.040f}, {0.014f, 0.032f, 0.036f}, {0.034f, 0.028f, 0.020f},
        {0.014f, 0.036f, 0.044f}, {0.038f, 0.025f, 0.024f}
    };
    int ri = room_index_at(w, wx, wz), i;
    float r = amb[ri][0], g = amb[ri][1], b = amb[ri][2];

    if (w->flashlight) {
        float flx = w->px + sinf(w->yaw) * 0.18f, fly = 1.36f, flz = w->pz + cosf(w->yaw) * 0.18f;
        float lx = flx - wx, ly = fly - wy, lz = flz - wz;
        float d = sqrtf(lx * lx + ly * ly + lz * lz);
        if (d < 16.5f && d > 0.05f) {
            float dir_x = sinf(w->yaw), dir_y = -0.10f + (w->cam.target_y - w->cam.eye_y) * 0.03f * w->aim_blend, dir_z = cosf(w->yaw);
            float dl = sqrtf(dir_x * dir_x + dir_y * dir_y + dir_z * dir_z);
            float cone = -(lx / d * dir_x / dl + ly / d * dir_y / dl + lz / d * dir_z / dl);
            float outer = w->aim_blend > 0.6f ? 0.77f : 0.70f;
            if (cone > outer) {
                float cf = (cone - outer) / (0.95f - outer);
                float range_f = 1.0f, ndl, pxn, pyn, pzn, tx, tz, tl, snx, sny, snz, bump, atten;
                if (cf > 1.0f) cf = 1.0f;
                cf = cf * cf * (3.0f - 2.0f * cf);
                if (d > 10.5f) { range_f = (16.5f - d) / 6.0f; if (range_f < 0.0f) range_f = 0.0f; }
                assets_proc_sample_normal(tex_id, u, v, &snx, &sny, &snz);
                if (fabsf(ny) > 0.75f) { tx = 1.0f; tz = 0.0f; } else { tx = nz; tz = -nx; }
                tl = sqrtf(tx * tx + tz * tz); if (tl < 0.001f) { tx = 1.0f; tz = 0; tl = 1.0f; }
                tx /= tl; tz /= tl;
                pxn = nx + tx * snx * 0.28f; pzn = nz + tz * snx * 0.28f; pyn = ny + sny * 0.18f;
                bump = -(pxn * lx + pyn * ly + pzn * lz) / d;
                if (bump < 0.0f) bump = 0.0f;
                ndl = bump * 1.05f + 0.12f;
                atten = (1.0f / (1.0f + 0.11f * d + 0.035f * d * d)) * cf * range_f * ndl * 2.1f;
                r += atten * 1.08f; g += atten * 1.03f; b += atten * 0.92f;
            }
        }
    }

    for (i = 0; i < w->prop_count && i < WORLD_MAX_PROPS; ++i) {
        const WorldProp *p = &w->props[i];
        if (p->type == PROP_LAMP && fabsf(p->x - wx) < 11.0f && fabsf(p->z - wz) < 11.0f) {
            float lx = p->x - wx, ly = (p->y - 0.45f) - wy, lz = p->z - wz, d2 = lx * lx + ly * ly + lz * lz;
            if (d2 < 110.0f && d2 > 0.04f) {
                float d = sqrtf(d2), ndl = (nx * lx + ny * ly + nz * lz) / d;
                float fl = g_lamp_fl[i];
                if (ndl > 0.0f) {
                    float power = fl * ndl / (1.0f + 0.28f * d2) * 3.4f;
                    if (p->param == 3) { r += power * 0.55f; g += power * 0.95f; b += power * 1.1f; }
                    else if (p->param == 0) { r += power * 0.62f; g += power * 0.92f; b += power * 0.96f; }
                    else if (p->param == 4 && w->boss_awake && !w->boss_dead) { r += power * 1.35f; g += power * 0.22f; b += power * 0.18f; }
                    else { r += power * 1.15f; g += power * 0.72f; b += power * 0.34f; }
                }
            }
        }
    }

    if (w->muzzle_timer > 0.0f) {
        float lx = w->muzzle_x - wx, ly = w->muzzle_y - wy, lz = w->muzzle_z - wz, d2 = lx * lx + ly * ly + lz * lz;
        if (d2 < 90.0f) { float p = 9.0f / (1.0f + d2 * 0.7f); r += p * 1.2f; g += p * 0.85f; b += p * 0.42f; }
    }
    if (w->boss_awake && !w->boss_dead) r += (0.5f + 0.5f * sinf(g_render_time * 5.0f)) * 0.08f;

    {
        float camd = sqrtf((wx - w->cam.eye_x) * (wx - w->cam.eye_x) + (wy - w->cam.eye_y) * (wy - w->cam.eye_y) + (wz - w->cam.eye_z) * (wz - w->cam.eye_z));
        float fog = 1.0f - expf(-0.052f * camd), rr, gg, bl;
        if (fog > 0.94f) fog = 0.94f;
        if (fog < 0.0f) fog = 0.0f;
        rr = r * br * tr + emissive * tr;
        gg = g * bg * tg + emissive * tg;
        bl = b * bb * tb + emissive * tb;
        if (rr > 1.0f) rr = 1.0f;
        if (gg > 1.0f) gg = 1.0f;
        if (bl > 1.0f) bl = 1.0f;
        *or = rr + (fogc[ri][0] - rr) * fog;
        *og = gg + (fogc[ri][1] - gg) * fog;
        *ob = bl + (fogc[ri][2] - bl) * fog;
        *oa = alpha;
    }
}


typedef struct {
    float x, y, z, u, v, r, g, b, a, d;
} NearVert;

static float near_depth_of(float x, float y, float z) {
    return (x - g_view_ex) * g_view_fx + (y - g_view_ey) * g_view_fy + (z - g_view_ez) * g_view_fz;
}

static NearVert near_lerp(NearVert a, NearVert b, float t) {
    NearVert r;
    r.x = a.x + (b.x - a.x) * t; r.y = a.y + (b.y - a.y) * t; r.z = a.z + (b.z - a.z) * t;
    r.u = a.u + (b.u - a.u) * t; r.v = a.v + (b.v - a.v) * t;
    r.r = a.r + (b.r - a.r) * t; r.g = a.g + (b.g - a.g) * t; r.b = a.b + (b.b - a.b) * t; r.a = a.a + (b.a - a.a) * t;
    r.d = a.d + (b.d - a.d) * t;
    return r;
}

static void emit_near_vert(NearVert v) {
    tiny3d_VertexPos(v.x, v.y, v.z);
    tiny3d_VertexColor(assets_proc_rgba(v.r, v.g, v.b, v.a));
    tiny3d_VertexTexture(v.u, v.v);
}

static void emit_near_poly(NearVert *in, int n) {
    NearVert out[8];
    int i, m = 0;
    const float neard = 0.16f;
    for (i = 0; i < n; ++i) {
        NearVert cur = in[i], prv = in[(i + n - 1) % n];
        if (cur.d >= neard) {
            if (prv.d < neard && m < 8) out[m++] = near_lerp(prv, cur, (neard - prv.d) / (cur.d - prv.d));
            if (m < 8) out[m++] = cur;
        } else if (prv.d >= neard && m < 8) {
            out[m++] = near_lerp(prv, cur, (neard - prv.d) / (cur.d - prv.d));
        }
    }
    if (m >= 3) { emit_near_vert(out[0]); emit_near_vert(out[1]); emit_near_vert(out[2]); }
    if (m >= 4) { emit_near_vert(out[0]); emit_near_vert(out[2]); emit_near_vert(out[3]); }
}

static void draw_mesh_full(const World *w, const ProcMesh *m, Mat4 xf, int tex_override,
                           float tr, float tg, float tb, float alpha, float emissive,
                           int box_uv, float sx, float sy, float sz) {
    int i = 0;
    float cx, cy, cz;
    if (!m || !m->verts || m->count <= 0 || alpha <= 0.0f) return;
    mat_point(xf, 0.0f, 0.0f, 0.0f, &cx, &cy, &cz);
    if (cx - w->cam.eye_x > 44.0f || w->cam.eye_x - cx > 44.0f || cz - w->cam.eye_z > 44.0f || w->cam.eye_z - cz > 44.0f) return;

    while (i < m->count) {
        int tex = tex_override >= 0 ? tex_override : (int)m->verts[i].tex;
        int j = i + 3;
        if (tex_override < 0) {
            while (j < m->count && (int)m->verts[j].tex == tex) j += 3;
        } else j = m->count;
        assets_proc_bind_texture(tex);
        int k;
        tiny3d_SetPolygon(TINY3D_TRIANGLES);
        for (k = i; k + 2 < j; k += 3) {
            NearVert tri[3];
            int q;
            for (q = 0; q < 3; ++q) {
                const ProcVertex *v = &m->verts[k + q];
                float nx, ny, nz, u, vv, r, g, b, a;
                NearVert *tv = &tri[q];
                mat_point(xf, v->x, v->y, v->z, &tv->x, &tv->y, &tv->z);
                mat_dir(xf, v->nx, v->ny, v->nz, &nx, &ny, &nz);
                u = v->u; vv = v->v;
                if (box_uv) {
                    if (fabsf(ny) > 0.6f) { u *= sx * 0.28f; vv *= sz * 0.28f; }
                    else if (fabsf(nx) > 0.6f) { u *= sz * 0.28f; vv *= sy * 0.28f; }
                    else { u *= sx * 0.28f; vv *= sy * 0.28f; }
                }
                shade_color(w, tv->x, tv->y, tv->z, nx, ny, nz, tex, u, vv, v->r, v->g, v->b, tr, tg, tb, alpha, emissive, &r, &g, &b, &a);
                tv->u = u; tv->v = vv; tv->r = r; tv->g = g; tv->b = b; tv->a = a;
                tv->d = near_depth_of(tv->x, tv->y, tv->z);
            }
            emit_near_poly(tri, 3);
        }
        tiny3d_End();
    }
}

#define DMESH(w, m, xf, to, r, g, b) draw_mesh_full((w), (m), (xf), (to), (r), (g), (b), 1.0f, 0.0f, 0, 1, 1, 1)

static int box_near_view(const World *w, const WorldBox *b) {
    float dx = b->x - w->cam.eye_x, dy = b->y - w->cam.eye_y, dz = b->z - w->cam.eye_z;
    float fx, fy, fz, rx, rz, rad = 0.5f * sqrtf(b->sx * b->sx + b->sy * b->sy + b->sz * b->sz);
    float d = sqrtf(dx * dx + dy * dy + dz * dz);
    if (d > 36.0f + rad) return 0;
    camera_basis(&w->cam, &fx, &fy, &fz, &rx, &rz);
    if (d > rad + 0.5f && (dx * fx + dy * fy + dz * fz) / d < -0.35f) return 0;
    return 1;
}

static void draw_static_boxes(const World *w) {
    const ProcMesh *cube = assets_proc_mesh(PM_BOX);
    int tex, i;
    for (tex = 0; tex < PT_COUNT; ++tex) {
        int any = 0;
        for (i = 0; i < w->box_count && i < WORLD_MAX_BOXES; ++i) {
            const WorldBox *b = &w->boxes[i];
            if (b->visible && b->tex == tex && box_near_view(w, b)) { any = 1; break; }
        }
        if (!any) continue;
        assets_proc_bind_texture(tex);
        tiny3d_SetPolygon(TINY3D_TRIANGLES);
        for (i = 0; i < w->box_count && i < WORLD_MAX_BOXES; ++i) {
            const WorldBox *b = &w->boxes[i];
            int k;
            if (!b->visible || b->tex != tex || !box_near_view(w, b)) continue;
            for (k = 0; k + 2 < cube->count; k += 3) {
                NearVert tri[3];
                int q;
                for (q = 0; q < 3; ++q) {
                    const ProcVertex *v = &cube->verts[k + q];
                    float u = v->u, vv = v->v, r, g, bl, a;
                    NearVert *tv = &tri[q];
                    tv->x = b->x + v->x * b->sx; tv->y = b->y + v->y * b->sy; tv->z = b->z + v->z * b->sz;
                    if (fabsf(v->ny) > 0.6f) { u *= b->sx * 0.28f; vv *= b->sz * 0.28f; }
                    else if (fabsf(v->nx) > 0.6f) { u *= b->sz * 0.28f; vv *= b->sy * 0.28f; }
                    else { u *= b->sx * 0.28f; vv *= b->sy * 0.28f; }
                    shade_color(w, tv->x, tv->y, tv->z, v->nx, v->ny, v->nz, tex, u, vv, b->r * v->r, b->g * v->g, b->b * v->b,
                                1.0f, 1.0f, 1.0f, 1.0f, 0.0f, &r, &g, &bl, &a);
                    tv->u = u; tv->v = vv; tv->r = r; tv->g = g; tv->b = bl; tv->a = a;
                    tv->d = near_depth_of(tv->x, tv->y, tv->z);
                }
                emit_near_poly(tri, 3);
            }
        }
        tiny3d_End();
    }
}

static void draw_untextured_box(const World *w, float x, float y, float z, float sx, float sy, float sz, float r, float g, float b, float emissive) {
    draw_mesh_full(w, assets_proc_mesh(PM_BOX), trs(x, y, z, 0, 0, 0, sx, sy, sz), -1, r, g, b, 1.0f, emissive, 0, 1, 1, 1);
}

static void draw_props(const World *w, float t) {
    int i;
    for (i = 0; i < w->prop_count && i < WORLD_MAX_PROPS; ++i) {
        const WorldProp *p = &w->props[i];
        Mat4 m = trs(p->x, p->y, p->z, p->yaw, 0, 0, p->scale, p->scale, p->scale);
        switch (p->type) {
            case PROP_STATUE:
                DMESH(w, assets_proc_mesh(PM_STATUE), m, -1, 1, 1, 1);
                break;
            case PROP_TYPEWRITER:
                DMESH(w, assets_proc_mesh(PM_TYPEWRITER), m, -1, 1, 1, 1);
                break;
            case PROP_SHELF:
                DMESH(w, assets_proc_mesh(PM_SHELF), m, -1, 1, 1, 1);
                break;
            case PROP_LAB_TABLE:
                DMESH(w, assets_proc_mesh(PM_LAB_TABLE), m, -1, 1, 1, 1);
                break;
            case PROP_LAMP: {
                float fl = (i < 128 ? g_lamp_fl[i] : lamp_flicker(i, p->param));
                Mat4 lm = mat_mul(mat_t(p->x, p->y, p->z), mat_mul(mat_ry(p->yaw), mat_rx(PI_G)));
                lm = mat_mul(lm, mat_s(p->scale * 0.85f, p->scale * 0.75f, p->scale * 0.85f));
                DMESH(w, assets_proc_mesh(PM_LAMP), lm, -1, 0.9f, 0.9f, 0.9f);
                {
                    float lr = 1.2f, lg = 0.8f, lb = 0.42f;
                    if (p->param == 3) { lr = 0.55f; lg = 1.2f; lb = 1.25f; }
                    else if (p->param == 0) { lr = 0.75f; lg = 1.15f; lb = 1.2f; }
                    else if (p->param == 4 && w->boss_awake && !w->boss_dead) { lr = 1.4f; lg = 0.2f; lb = 0.18f; }
                    draw_mesh_full(w, assets_proc_mesh(PM_BOX),
                                   trs(p->x, p->y - 0.58f * p->scale * 0.75f, p->z, 0, 0, 0, 0.42f * p->scale, 0.05f, 0.42f * p->scale),
                                   PT_BRASS, lr * fl, lg * fl, lb * fl, 1.0f, 0.7f * fl, 0, 1, 1, 1);
                }
                break;
            }
            case PROP_WINDOW:
                DMESH(w, assets_proc_mesh(PM_WINDOW_BOARDED), m, -1, 1, 1, 1);
                break;
            case PROP_RACK:
                DMESH(w, assets_proc_mesh(PM_WEAPON_RACK), m, -1, 1, 1, 1);
                break;
            case PROP_PEDESTAL:
                DMESH(w, assets_proc_mesh(PM_PEDESTAL), m, -1, 1, 1, 1);
                break;
            case PROP_TERMINAL:
                DMESH(w, assets_proc_mesh(PM_TERMINAL), m, -1, 1, 1, 1);
                draw_mesh_full(w, assets_proc_mesh(PM_BOX),
                               mat_mul(m, trs(0, 1.38f, 0.168f, 0, 0, 0, 0.3f, 0.12f, 0.012f)),
                               PT_CLOTH, w->keycard_used || p->param != 1 ? 0.4f : 0.3f, 1.3f, 0.85f, 1.0f, 0.65f, 0, 1, 1, 1);
                break;
            case PROP_CONTAINMENT: {
                if (!w->boss_awake) {
                    DMESH(w, assets_proc_mesh(PM_BOSS_TORSO), trs(25.0f, 1.85f, -18.0f, sinf(t * 0.4f) * 0.2f, 0, 0, 1.2f, 1.2f, 1.2f), PT_FLESH, 0.6f, 0.7f, 0.65f);
                    DMESH(w, assets_proc_mesh(PM_ZOMBIE_HEAD), trs(25.0f, 2.75f, -18.0f, 0, 0.2f, 0, 1.6f, 1.6f, 1.6f), -1, 0.65f, 0.75f, 0.7f);
                }
                break;
            }
            case PROP_SOCKET: {
                int filled = w->sockets_filled[p->param];
                DMESH(w, assets_proc_mesh(PM_PEDESTAL), trs(p->x, p->y, p->z, p->yaw, 0, 0, p->scale * 0.88f, p->scale * 0.92f, p->scale * 0.88f), -1, 1, 1, 1);
                draw_mesh_full(w, assets_proc_mesh(PM_BOX),
                               mat_mul(m, trs(0, 1.02f, 0.22f, 0, 0, 0, 0.24f, 0.18f, 0.03f)),
                               PT_BRASS, filled ? 0.4f : 1.1f, filled ? 1.2f : 0.25f, 0.2f, 1.0f, 0.55f, 0, 1, 1, 1);
                if (filled) {
                    DMESH(w, assets_proc_mesh(PM_MEDALLION),
                          mat_mul(m, trs(0, 1.25f, 0.28f, 0, 0, 0, 1.0f, 1.0f, 1.0f)), -1, 1.2f, 1.15f, 1.0f);
                }
                break;
            }
            default:
                break;
        }
    }

    if (!w->boss_awake) {
        draw_mesh_full(w, assets_proc_mesh(PM_CONTAINMENT), trs(25.0f, 0, -18.0f, 0, 0, 0, 1.12f, 1.12f, 1.12f),
                       -1, 0.8f, 1.05f, 1.0f, 0.38f, 0.12f, 0, 1, 1, 1);
    } else {
        draw_untextured_box(w, 25.0f, 0.14f, -18.0f, 2.12f, 0.28f, 2.12f, 0.65f, 0.68f, 0.7f, 0);
        draw_untextured_box(w, 25.0f, 3.62f, -18.0f, 2.12f, 0.28f, 2.12f, 0.65f, 0.68f, 0.7f, 0);
    }
}

static void draw_doors_and_gate(const World *w) {
    int i;
    for (i = 0; i < WORLD_DOOR_COUNT; ++i) {
        const WorldDoor *d = &w->doors[i];
        float bx = d->along_x ? d->sign : 0.0f, bz = d->along_x ? 0.0f : d->sign;
        float a = d->open * 1.52f * d->open_dir, c = cosf(a), s = sinf(a);
        float ux = bx * c + bz * s, uz = -bx * s + bz * c;
        float yaw = atan2f(-uz, ux);
        Mat4 m = mat_mul(mat_t(d->hinge_x, 0.0f, d->hinge_z), mat_mul(mat_ry(yaw), mat_s(d->width, d->height, 1.0f)));
        draw_mesh_full(w, assets_proc_mesh(PM_DOOR), m, -1, 1, 1, 1, 1.0f, 0.0f, 0, 1, 1, 1);
    }
    {
        float shift = w->gate_open * 4.15f;
        draw_untextured_box(w, 38.0f, 2.4f, -20.0f - shift, 0.32f, 4.8f, 4.0f, 0.56f, 0.6f, 0.62f, 0);
        draw_untextured_box(w, 38.0f, 2.4f, -16.0f + shift, 0.32f, 4.8f, 4.0f, 0.56f, 0.6f, 0.62f, 0);
        draw_untextured_box(w, 37.8f, 2.4f, -20.0f - shift, 0.04f, 0.28f, 3.4f, 0.85f, 0.62f, 0.12f, 0.2f);
        draw_untextured_box(w, 37.8f, 2.4f, -16.0f + shift, 0.04f, 0.28f, 3.4f, 0.85f, 0.62f, 0.12f, 0.2f);
        if (w->gate_open > 0.2f) {
            draw_mesh_full(w, assets_proc_mesh(PM_BOX), trs(39.3f, 2.5f, -18.0f, 0, 0, 0, 0.1f, 5.0f, 7.5f),
                           PT_BRASS, 0.75f, 1.1f, 0.95f, 0.22f * w->gate_open, 0.65f, 0, 1, 1, 1);
        }
    }
}

static void draw_pickups(const World *w, float t) {
    int i;
    for (i = 0; i < WORLD_MAX_PICKUPS; ++i) {
        const WorldPickup *p = &w->pickups[i];
        ProcMeshId mesh_id = PM_AMMO_BOX;
        float scale = 1.0f, bob, tr = 1.1f, tg = 1.05f, tb = 0.85f;
        Mat4 m;
        if (!p->active) continue;
        switch (p->type) {
            case IT_HANDGUN: mesh_id = PM_HANDGUN; scale = 0.85f; break;
            case IT_SHOTGUN: mesh_id = PM_SHOTGUN; scale = 1.05f; break;
            case IT_KNIFE: mesh_id = PM_KNIFE; scale = 1.1f; break;
            case IT_SPRAY: mesh_id = PM_SPRAY; scale = 1.0f; break;
            case IT_HERB: case IT_HERB_MIX: mesh_id = PM_HERB; scale = 1.0f; tg = 1.35f; break;
            case IT_PISTOL_AMMO: mesh_id = PM_AMMO_BOX; scale = 1.0f; break;
            case IT_SHELLS: mesh_id = PM_AMMO_BOX; scale = 1.0f; tr = 1.2f; tg = 0.72f; tb = 0.5f; break;
            case IT_KEYCARD: mesh_id = PM_KEYCARD; scale = 1.0f; tg = 1.3f; tb = 1.4f; break;
            default: mesh_id = PM_MEDALLION; scale = 1.05f; tg = 1.15f; break;
        }
        bob = sinf(t * 2.4f + p->phase) * 0.035f;
        m = trs(p->x, p->y + bob, p->z, t * 0.7f + p->phase, 0, 0, scale, scale, scale);
        draw_mesh_full(w, assets_proc_mesh(mesh_id), m, -1, tr, tg, tb, 1.0f, 0.16f, 0, 1, 1, 1);
        /* Soft glint cross so pickups remain readable in dark corridors. */
        draw_mesh_full(w, assets_proc_mesh(PM_BOX),
                       trs(p->x, p->y + 0.14f + bob, p->z, 0, 0, 0, 0.015f, 0.42f, 0.015f),
                       PT_BRASS, 1.0f, 0.92f, 0.65f, 0.28f, 0.7f, 0, 1, 1, 1);
        draw_mesh_full(w, assets_proc_mesh(PM_BOX),
                       trs(p->x, p->y + 0.14f + bob, p->z, 0, 0, 0, 0.32f, 0.014f, 0.014f),
                       PT_BRASS, 1.0f, 0.92f, 0.65f, 0.22f, 0.7f, 0, 1, 1, 1);
    }
}

static void draw_hero(const World *w, float t) {
    Mat4 root, mtorso, mhead, mleg_l, mleg_r, marm_l, marm_r, mgun;
    float bob = fabsf(sinf(w->step_phase)) * 0.035f * w->walk_amount;
    {
        float swing = sinf(w->step_phase) * 0.5f * w->walk_amount;
        float aim = w->aim_blend;
        float lean = 0.05f * w->walk_amount + 0.06f * aim;
        float r_arm_pitch = -0.32f * (1.0f - aim) - 1.36f * aim + (w->knife_timer > 0.0f ? sinf(w->knife_timer * 32.0f) * 0.8f : 0.0f);
        float l_arm_pitch = -0.20f * (1.0f - aim) - 1.24f * aim;
        float rx = cosf(w->yaw), rz = -sinf(w->yaw);
        float lx, ly, lz, mp_x, mp_y, mp_z, local_z;

        root = trs(w->px, 0.0f, w->pz, w->yaw, 0, 0, 1, 1, 1);
        mtorso = mat_mul(root, mat_mul(mat_t(0, 1.17f + bob, 0), mat_mul(mat_rx(lean), mat_s(1, 1, 1))));
        DMESH(w, assets_proc_mesh(PM_HERO_TORSO), mtorso, -1, 1, 1, 1);
        mhead = mat_mul(root, mat_t(0, 1.49f + bob, 0.02f));
        DMESH(w, assets_proc_mesh(PM_HERO_HEAD), mhead, -1, 1, 1, 1);

        mleg_l = mat_mul(root, mat_mul(mat_t(-0.17f, 0.86f, 0), mat_mul(mat_rx(swing), mat_s(0.2f, 0.82f, 0.21f))));
        mleg_r = mat_mul(root, mat_mul(mat_t(0.17f, 0.86f, 0), mat_mul(mat_rx(-swing), mat_s(0.2f, 0.82f, 0.21f))));
        DMESH(w, assets_proc_mesh(PM_LIMB), mleg_l, PT_CLOTH, 0.62f, 0.68f, 0.78f);
        DMESH(w, assets_proc_mesh(PM_LIMB), mleg_r, PT_CLOTH, 0.62f, 0.68f, 0.78f);
        mat_point(mleg_l, 0, -1.0f, 0.12f, &lx, &ly, &lz);
        DMESH(w, assets_proc_mesh(PM_BOX), trs(lx, ly + 0.05f, lz, w->yaw, 0, 0, 0.2f, 0.11f, 0.29f), PT_LEATHER, 0.45f, 0.44f, 0.44f);
        mat_point(mleg_r, 0, -1.0f, 0.12f, &lx, &ly, &lz);
        DMESH(w, assets_proc_mesh(PM_BOX), trs(lx, ly + 0.05f, lz, w->yaw, 0, 0, 0.2f, 0.11f, 0.29f), PT_LEATHER, 0.45f, 0.44f, 0.44f);

        marm_r = mat_mul(root, mat_mul(mat_t(-0.36f, 1.43f + bob, 0), mat_mul(mat_ry(0.12f * aim), mat_mul(mat_rx(r_arm_pitch), mat_s(0.16f, 0.58f, 0.16f)))));
        marm_l = mat_mul(root, mat_mul(mat_t(0.36f, 1.43f + bob, 0), mat_mul(mat_ry(-0.28f * aim), mat_mul(mat_rx(l_arm_pitch), mat_s(0.16f, 0.58f, 0.16f)))));
        DMESH(w, assets_proc_mesh(PM_LIMB), marm_l, PT_LEATHER, 0.95f, 0.9f, 0.88f);
        DMESH(w, assets_proc_mesh(PM_LIMB), marm_r, PT_LEATHER, 0.95f, 0.9f, 0.88f);
        mat_point(marm_r, 0, -1.0f, 0, &lx, &ly, &lz);
        DMESH(w, assets_proc_mesh(PM_BOX), trs(lx, ly, lz, w->yaw, 0, 0, 0.11f, 0.12f, 0.11f), PT_SKIN, 1, 1, 1);
        mat_point(marm_l, 0, -1.0f, 0, &lx, &ly, &lz);
        DMESH(w, assets_proc_mesh(PM_BOX), trs(lx, ly, lz, w->yaw, 0, 0, 0.11f, 0.12f, 0.11f), PT_SKIN, 1, 1, 1);

        if (w->knife_timer > 0.0f) {
            Mat4 mk = trs(lx, ly, lz, w->yaw + sinf(w->knife_timer * 28.0f) * 0.6f, -0.8f, 0, 1, 1, 1);
            DMESH(w, assets_proc_mesh(PM_KNIFE), mk, -1, 1, 1, 1);
        } else if (w->weapon == 1 && w->has_shotgun) {
            mgun = trs(w->px + rx * 0.3f, 1.25f, w->pz + rz * 0.3f, w->yaw, -w->cam.pitch * aim, 0, 1, 1, 1);
            mat_point(mgun, 0, 0.04f, 0.76f, &mp_x, &mp_y, &mp_z);
            mgun.m[12] += w->muzzle_x - mp_x; mgun.m[13] += w->muzzle_y - mp_y; mgun.m[14] += w->muzzle_z - mp_z;
            DMESH(w, assets_proc_mesh(PM_SHOTGUN), mgun, -1, 1, 1, 1);
        } else {
            mgun = trs(w->px + rx * 0.3f, 1.28f, w->pz + rz * 0.3f, w->yaw, -w->cam.pitch * aim, 0, 1, 1, 1);
            local_z = 0.32f;
            mat_point(mgun, 0, 0.06f, local_z, &mp_x, &mp_y, &mp_z);
            mgun.m[12] += w->muzzle_x - mp_x; mgun.m[13] += w->muzzle_y - mp_y; mgun.m[14] += w->muzzle_z - mp_z;
            DMESH(w, assets_proc_mesh(PM_HANDGUN), mgun, -1, 1, 1, 1);
            if (w->muzzle_timer > 0.0f) {
                float fl = 0.9f + sinf(t * 180.0f) * 0.2f;
                Mat4 mf = trs(w->muzzle_x, w->muzzle_y, w->muzzle_z, w->yaw + sinf(t * 90.0f), -w->cam.pitch, 0, fl, fl, fl);
                draw_mesh_full(w, assets_proc_mesh(PM_MUZZLE_FLASH), mf, -1, 1.4f, 1.2f, 0.7f, 0.85f, 0.85f, 0, 1, 1, 1);
            }
        }
        if (w->weapon == 1 && w->has_shotgun && w->muzzle_timer > 0.0f) {
            Mat4 mf = trs(w->muzzle_x, w->muzzle_y, w->muzzle_z, w->yaw, -w->cam.pitch, 0, 1.45f, 1.45f, 1.45f);
            draw_mesh_full(w, assets_proc_mesh(PM_MUZZLE_FLASH), mf, -1, 1.4f, 1.15f, 0.6f, 0.85f, 0.85f, 0, 1, 1, 1);
        }
    }
}

static void draw_enemy(const World *w, const Enemy *e) {
    Mat4 root, mtorso, mhead, mleg_l, mleg_r, marm_l, marm_r;
    float s = e->scale, bob = 0.0f, swing = 0.0f, arm_pitch_l = -0.4f, arm_pitch_r = -0.45f, lean = 0.1f;
    float tr = 1.0f, tg = 1.0f, tb = 1.0f;
    int is_boss = (e->type == EN_BOSS);
    if (e->state == AI_DEAD) {
        float mx = e->x + sinf(e->yaw) * 0.9f, mz = e->z + cosf(e->yaw) * 0.9f;
        draw_untextured_box(w, mx, 0.015f, mz, 1.0f * s, 0.02f, 1.3f * s, 0.25f, 0.03f, 0.03f, 0);
        root = mat_mul(mat_t(e->x, 0.25f, e->z), mat_mul(mat_ry(e->yaw), mat_rx(PI_G * 0.5f)));
    } else {
        float limp = 1.0f - e->slow * 0.55f;
        swing = sinf(e->anim) * 0.46f * limp;
        bob = fabsf(sinf(e->anim)) * 0.035f;
        lean = (e->state == AI_CHASE ? 0.22f : 0.12f) + (e->state == AI_WINDUP ? -0.15f : 0.0f);
        if (e->state == AI_CHASE || e->state == AI_WINDUP) {
            arm_pitch_l = -1.25f + sinf(e->anim * 1.3f) * 0.22f;
            arm_pitch_r = -1.35f - sinf(e->anim * 1.3f) * 0.22f;
            if (e->state == AI_WINDUP) { arm_pitch_l = -1.85f; arm_pitch_r = -1.85f; }
        }
        if (e->state == AI_GRAB) { arm_pitch_l = -1.55f; arm_pitch_r = -1.55f; lean = 0.28f; }
        root = trs(e->x, 0.0f, e->z, e->yaw, 0, 0, 1, 1, 1);
    }
    if (e->flash_hit > 0.0f) { tr = 1.4f; tg = 0.65f; tb = 0.6f; }
    if (e->type == EN_RUNNER) { tr *= 1.08f; tg *= 0.88f; tb *= 0.85f; }
    if (e->type == EN_BRUTE) { tr *= 0.88f; tg *= 0.96f; tb *= 0.84f; }

    mtorso = mat_mul(root, mat_mul(mat_t(0, 1.15f * s + bob, 0), mat_mul(mat_rx(lean), mat_s(s, s, s))));
    DMESH(w, assets_proc_mesh(is_boss ? PM_BOSS_TORSO : PM_ZOMBIE_TORSO), mtorso, -1, tr, tg, tb);
    mhead = mat_mul(root, mat_mul(mat_t(0, 1.5f * s + bob, 0.04f), mat_mul(mat_rz(0.12f * sinf(e->anim * 0.7f)), mat_s(s, s, s))));
    DMESH(w, assets_proc_mesh(PM_ZOMBIE_HEAD), mhead, -1, tr, tg, tb);

    mleg_l = mat_mul(root, mat_mul(mat_t(-0.17f * s, 0.86f * s, 0), mat_mul(mat_rx(swing), mat_s(0.2f * s, 0.82f * s, 0.21f * s))));
    mleg_r = mat_mul(root, mat_mul(mat_t(0.17f * s, 0.86f * s, 0), mat_mul(mat_rx(-swing * (0.6f + e->slow)), mat_s(0.2f * s, 0.82f * s, 0.21f * s))));
    DMESH(w, assets_proc_mesh(PM_LIMB), mleg_l, PT_CLOTH, tr * 0.75f, tg * 0.82f, tb * 0.86f);
    DMESH(w, assets_proc_mesh(PM_LIMB), mleg_r, PT_CLOTH, tr * 0.75f, tg * 0.82f, tb * 0.86f);

    marm_l = mat_mul(root, mat_mul(mat_t(-0.37f * s, 1.4f * s + bob, 0), mat_mul(mat_rx(arm_pitch_l), mat_s(0.17f * s, 0.62f * s, 0.17f * s))));
    marm_r = mat_mul(root, mat_mul(mat_t(0.37f * s, 1.4f * s + bob, 0), mat_mul(mat_rx(arm_pitch_r), mat_s(0.17f * s, 0.62f * s, 0.17f * s))));
    DMESH(w, assets_proc_mesh(PM_LIMB), marm_l, PT_FLESH, tr * 0.72f, tg * 0.64f, tb * 0.62f);
    DMESH(w, assets_proc_mesh(PM_LIMB), marm_r, PT_FLESH, tr * 0.72f, tg * 0.64f, tb * 0.64f);
}

static void draw_laser_particles_and_dust(const World *w, GameScreen screen, float t) {
    float fx, fy, fz, rx, rz, ux, uy, uz;
    int i, n;
    camera_basis(&w->cam, &fx, &fy, &fz, &rx, &rz);
    ux = fy * rz; uy = fz * rx - fx * rz; uz = -fy * rx;

    tiny3d_BlendFunc(1, TINY3D_BLEND_FUNC_SRC_RGB_SRC_ALPHA | TINY3D_BLEND_FUNC_SRC_ALPHA_SRC_ALPHA,
                     TINY3D_BLEND_FUNC_DST_RGB_ONE_MINUS_SRC_ALPHA | TINY3D_BLEND_FUNC_DST_ALPHA_ZERO,
                     TINY3D_BLEND_RGB_FUNC_ADD | TINY3D_BLEND_ALPHA_FUNC_ADD);
    set_3d_camera(&w->cam);

    /* Camera-facing quads in world coordinates. */
    tiny3d_SetPolygon(TINY3D_QUADS);
    for (i = 0; i < WORLD_MAX_PARTICLES; ++i) {
        const WorldParticle *p = &w->particles[i];
        float a, s;
        if (p->life <= 0.0f || near_depth_of(p->x, p->y, p->z) < 0.3f) continue;
        a = (p->life / p->max_life) * p->a; s = p->size;
        tiny3d_VertexPos(p->x - rx * s - ux * s, p->y - uy * s, p->z - rz * s - uz * s); tiny3d_VertexColor(assets_proc_rgba(p->r, p->g, p->b, a));
        tiny3d_VertexPos(p->x + rx * s - ux * s, p->y - uy * s, p->z + rz * s - uz * s); tiny3d_VertexColor(assets_proc_rgba(p->r, p->g, p->b, a));
        tiny3d_VertexPos(p->x + rx * s + ux * s, p->y + uy * s, p->z + rz * s + uz * s); tiny3d_VertexColor(assets_proc_rgba(p->r, p->g, p->b, a));
        tiny3d_VertexPos(p->x - rx * s + ux * s, p->y + uy * s, p->z - rz * s + uz * s); tiny3d_VertexColor(assets_proc_rgba(p->r, p->g, p->b, a));
    }
    for (n = 0; n < 42; ++n) {
        float px = w->px + sinf((float)n * 12.71f + t * 0.13f) * 7.0f;
        float pz = w->pz + cosf((float)n * 7.91f + t * 0.11f) * 7.0f;
        float py = 0.35f + fmodf((float)n * 0.61f + t * 0.09f, 2.8f);
        float dx = px - (w->px + sinf(w->yaw) * 3.0f), dz = pz - (w->pz + cosf(w->yaw) * 3.0f);
        float glow = w->flashlight && (dx * dx + dz * dz < 22.0f) ? 0.22f : 0.06f;
        float s = 0.014f;
        tiny3d_VertexPos(px - rx * s, py - uy * s, pz - rz * s); tiny3d_VertexColor(assets_proc_rgba(0.75f, 0.85f, 0.8f, glow));
        tiny3d_VertexPos(px + rx * s, py - uy * s, pz + rz * s); tiny3d_VertexColor(assets_proc_rgba(0.75f, 0.85f, 0.8f, glow));
        tiny3d_VertexPos(px + rx * s + ux * s, py + uy * s, pz + rz * s + uz * s); tiny3d_VertexColor(assets_proc_rgba(0.75f, 0.85f, 0.8f, glow));
        tiny3d_VertexPos(px - rx * s + ux * s, py + uy * s, pz - rz * s + uz * s); tiny3d_VertexColor(assets_proc_rgba(0.75f, 0.85f, 0.8f, glow));
    }
    tiny3d_End();

    if (screen == SCREEN_PLAY && w->ui_mode == WORLD_UI_NONE && w->laser_valid && w->weapon != 1) {
        float sx = w->muzzle_x, sy = w->muzzle_y, sz = w->muzzle_z;
        float ex = w->laser_x - sx, ey = w->laser_y - sy, ez = w->laser_z - sz;
        float el = sqrtf(ex * ex + ey * ey + ez * ez), bx, by, bz, cx, cy, cz, side_x, side_y, side_z, sl, wdt;
        if (el > 0.1f) {
            bx = ex / el; by = ey / el; bz = ez / el;
            cx = bx * (w->cam.eye_z - sz) - bz * (w->cam.eye_x - sx);
            cy = 0.0f;
            cz = bz * (w->cam.eye_x - sx) - bx * (w->cam.eye_z - sz);
            side_x = cy * bz - cz * by;
            side_y = cz * bx - cx * bz;
            side_z = cx * by - cy * bx;
            sl = sqrtf(side_x * side_x + side_y * side_y + side_z * side_z);
            if (sl > 0.001f) { side_x /= sl; side_y /= sl; side_z /= sl; }
            else { side_x = 1; side_y = 0; side_z = 0; }
            wdt = 0.006f + (1.0f - w->aim_blend) * 0.004f;
            tiny3d_SetPolygon(TINY3D_QUADS);
            tiny3d_VertexPos(sx - side_x * wdt, sy - side_y * wdt, sz - side_z * wdt); tiny3d_VertexColor(assets_proc_rgba(1.0f, 0.05f, 0.04f, 0.7f));
            tiny3d_VertexPos(sx + side_x * wdt, sy + side_y * wdt, sz + side_z * wdt); tiny3d_VertexColor(assets_proc_rgba(1.0f, 0.05f, 0.04f, 0.7f));
            tiny3d_VertexPos(ex + side_x * wdt, ey + side_y * wdt, ez + side_z * wdt); tiny3d_VertexColor(assets_proc_rgba(1.0f, 0.05f, 0.04f, 0.18f));
            tiny3d_VertexPos(ex - side_x * wdt, ey - side_y * wdt, ez - side_z * wdt); tiny3d_VertexColor(assets_proc_rgba(1.0f, 0.05f, 0.04f, 0.18f));
            tiny3d_End();

            tiny3d_SetPolygon(TINY3D_QUADS);
            {
                float d = 0.032f, lx = w->laser_x, ly = w->laser_y, lz = w->laser_z;
                tiny3d_VertexPos(lx - rx * d - ux * d, ly - uy * d, lz - rz * d - uz * d); tiny3d_VertexColor(0xff1010ddu);
                tiny3d_VertexPos(lx + rx * d - ux * d, ly - uy * d, lz + rz * d - uz * d); tiny3d_VertexColor(0xff1010ddu);
                tiny3d_VertexPos(lx + rx * d + ux * d, ly + uy * d, lz + rz * d + uz * d); tiny3d_VertexColor(0xff1010ddu);
                tiny3d_VertexPos(lx - rx * d + ux * d, ly + uy * d, lz - rz * d + uz * d); tiny3d_VertexColor(0xff1010ddu);
            }
            tiny3d_End();
        }
    }
}

static void ui_begin(void) {
    MATRIX id = MatrixIdentity();
    tiny3d_Project2D();
    tiny3d_SetMatrixModelView(&id);
    tiny3d_SetLightsOff();
    tiny3d_BlendFunc(1, TINY3D_BLEND_FUNC_SRC_RGB_SRC_ALPHA | TINY3D_BLEND_FUNC_SRC_ALPHA_SRC_ALPHA,
                     TINY3D_BLEND_FUNC_DST_RGB_ONE_MINUS_SRC_ALPHA | TINY3D_BLEND_FUNC_DST_ALPHA_ZERO,
                     TINY3D_BLEND_RGB_FUNC_ADD | TINY3D_BLEND_ALPHA_FUNC_ADD);
}

static void draw_rect(float x, float y, float w, float h, float r, float g, float b, float a) {
    tiny3d_SetPolygon(TINY3D_QUADS);
    tiny3d_VertexPos(x, y, 0); tiny3d_VertexColor(assets_proc_rgba(r, g, b, a));
    tiny3d_VertexPos(x + w, y, 0); tiny3d_VertexColor(assets_proc_rgba(r, g, b, a));
    tiny3d_VertexPos(x + w, y + h, 0); tiny3d_VertexColor(assets_proc_rgba(r, g, b, a));
    tiny3d_VertexPos(x, y + h, 0); tiny3d_VertexColor(assets_proc_rgba(r, g, b, a));
    tiny3d_End();
}

static void draw_outline(float x, float y, float w, float h, float r, float g, float b, float a) {
    draw_rect(x, y, w, 1.5f, r, g, b, a); draw_rect(x, y + h - 1.5f, w, 1.5f, r, g, b, a);
    draw_rect(x, y, 1.5f, h, r, g, b, a); draw_rect(x + w - 1.5f, y, 1.5f, h, r, g, b, a);
}

static void draw_line(float x0, float y0, float x1, float y1, float r, float g, float b, float a) {
    tiny3d_SetPolygon(TINY3D_LINES);
    tiny3d_VertexPos(x0, y0, 0); tiny3d_VertexColor(assets_proc_rgba(r, g, b, a));
    tiny3d_VertexPos(x1, y1, 0); tiny3d_VertexColor(assets_proc_rgba(r, g, b, a));
    tiny3d_End();
}

static float text_advance(float size) { return size * 0.78f; }

static void draw_text(float x, float y, float size, const char *str, float r, float g, float b, float a) {
    float cx = x;
    if (!str) return;
    tiny3d_SetTextureWrap(0, g_font_offset, FONT_TEX_W, FONT_TEX_H, FONT_TEX_W * 4, TINY3D_TEX_FORMAT_A8R8G8B8,
                          TEXTWRAP_CLAMP, TEXTWRAP_CLAMP, 0);
    tiny3d_SetPolygon(TINY3D_QUADS);
    while (*str) {
        unsigned char ch = (unsigned char)*str++;
        if (ch >= 32 && ch <= 126 && ch != ' ') {
            int idx = ch - 32, col = idx % 16, row = idx / 16;
            float u0 = (float)(col * 8) / (float)FONT_TEX_W + 0.001f;
            float u1 = (float)(col * 8 + 8) / (float)FONT_TEX_W - 0.001f;
            float v0 = (float)(row * 8) / (float)FONT_TEX_H + 0.001f;
            float v1 = (float)(row * 8 + 8) / (float)FONT_TEX_H - 0.001f;
            u32 col_rgba = assets_proc_rgba(r, g, b, a);
            tiny3d_VertexPos(cx, y, 0); tiny3d_VertexColor(col_rgba); tiny3d_VertexTexture(u0, v0);
            tiny3d_VertexPos(cx + size, y, 0); tiny3d_VertexColor(col_rgba); tiny3d_VertexTexture(u1, v0);
            tiny3d_VertexPos(cx + size, y + size, 0); tiny3d_VertexColor(col_rgba); tiny3d_VertexTexture(u1, v1);
            tiny3d_VertexPos(cx, y + size, 0); tiny3d_VertexColor(col_rgba); tiny3d_VertexTexture(u0, v1);
        }
        cx += text_advance(size);
    }
    tiny3d_End();
}

static void draw_text_center(float cx, float y, float size, const char *str, float r, float g, float b, float a) {
    float width = (float)strlen(str) * text_advance(size);
    draw_text(cx - width * 0.5f, y, size, str, r, g, b, a);
}

static int init_font_atlas(void) {
    u32 *rsx = (u32 *)tiny3d_AllocTexture(FONT_TEX_W * FONT_TEX_H * 4 + 16);
    u32 addr, *pixels;
    int c, col, row, px, py;
    if (!rsx) return 0;
    addr = ((u32)(u64)rsx + 15u) & ~15u;
    pixels = (u32 *)(u64)addr;
    for (py = 0; py < FONT_TEX_H; ++py) {
        for (px = 0; px < FONT_TEX_W; ++px) pixels[py * FONT_TEX_W + px] = 0u;
    }
    for (c = 0; c < 95; ++c) {
        col = c % 16; row = c / 16;
        for (px = 0; px < 5; ++px) {
            unsigned char bits = g_font5x7[c][px];
            for (py = 0; py < 7; ++py) {
                if ((bits >> py) & 1u) pixels[(row * 8 + py) * FONT_TEX_W + col * 8 + px] = 0xffffffffu;
            }
        }
    }
    g_font_offset = tiny3d_TextureOffset((void *)(u64)addr);
    return 1;
}

static float ecg_value(float p) {
    p = p - floorf(p);
    if (p < 0.12f) return sinf(p / 0.12f * PI_G) * 0.16f;
    if (p >= 0.18f && p < 0.23f) return -(p - 0.18f) / 0.05f * 0.32f;
    if (p >= 0.23f && p < 0.28f) return -0.32f + (p - 0.23f) / 0.05f * 1.35f;
    if (p >= 0.28f && p < 0.34f) return 1.03f - (p - 0.28f) / 0.06f * 1.45f;
    if (p >= 0.34f && p < 0.40f) return -0.42f + (p - 0.34f) / 0.06f * 0.42f;
    if (p >= 0.55f && p < 0.75f) return sinf((p - 0.55f) / 0.2f * PI_G) * 0.24f;
    return 0.0f;
}

static int has_item_const(const World *w, int type) {
    int i;
    for (i = 0; i < w->inv_count; ++i) if (w->inv[i].type == type) return 1;
    return 0;
}

static void draw_ecg(const World *w, float t) {
    float cr = 0.25f, cg = 1.0f, cb = 0.45f;
    const char *st = "FINE";
    char hpbuf[16];
    int i;
    if (w->hp < 30.0f) { cr = 1.0f; cg = 0.2f; cb = 0.18f; st = "DANGER"; }
    else if (w->hp < 65.0f) { cr = 1.0f; cg = 0.72f; cb = 0.2f; st = "CAUTION"; }
    draw_rect(18, 434, 242, 62, 0.015f, 0.035f, 0.04f, 0.8f);
    draw_outline(18, 434, 242, 62, 0.18f, 0.36f, 0.36f, 0.65f);
    draw_text(28, 440, 12, "ECG", cr, cg, cb, 1.0f);
    draw_text(58, 440, 12, st, cr, cg, cb, 1.0f);
    snprintf(hpbuf, sizeof(hpbuf), "%d", (int)(w->hp + 0.5f));
    draw_text(214, 440, 13, hpbuf, cr, cg, cb, 1.0f);
    tiny3d_SetPolygon(TINY3D_LINES);
    for (i = 0; i < 68; ++i) {
        float x0 = 28.0f + (float)i * 3.1f, x1 = 28.0f + (float)(i + 1) * 3.1f;
        float rate = w->hp < 30.0f ? 2.2f : (w->hp < 65.0f ? 1.65f : 1.15f);
        float ph0 = t * rate - (68 - i) * 0.035f, ph1 = t * rate - (67 - i) * 0.035f;
        float y0 = 474.0f - ecg_value(ph0) * 19.0f, y1 = 474.0f - ecg_value(ph1) * 19.0f;
        u32 c = assets_proc_rgba(cr, cg, cb, w->hp > 0.0f ? 1.0f : 0.25f);
        tiny3d_VertexPos(x0, y0, 0); tiny3d_VertexColor(c);
        tiny3d_VertexPos(x1, y1, 0); tiny3d_VertexColor(c);
    }
    tiny3d_End();
}

static const char *objective_text(const World *w) {
    if (w->keycard_used) return "ESCAPE THROUGH THE OPEN GATE";
    if (w->boss_dead) return "USE KEYCARD AT EXIT TERMINAL";
    if (w->boss_awake) return "ELIMINATE THE MUTANT WARDEN";
    if (!w->statue_open) return "SOLVE THE MAIN HALL STATUE";
    if (w->sockets_filled[0] + w->sockets_filled[1] + w->sockets_filled[2] < 3) return "FIND MEDALLIONS + LAB KEYCARD";
    return "EXPLORE THE PRECINCT";
}

static void draw_crosshair(const World *w) {
    float cx = 424.0f, cy = 256.0f, gap = 4.0f + (1.0f - w->aim_blend) * 8.0f + w->recoil_kick * 95.0f;
    float r = w->crosshair_target >= 0 ? 1.0f : 0.85f, g = w->crosshair_target >= 0 ? 0.18f : 0.92f, b = 0.2f;
    float a = w->aim_blend > 0.2f ? 0.95f : 0.45f;
    draw_rect(cx - 1, cy - gap - 7, 2, 7, r, g, b, a);
    draw_rect(cx - 1, cy + gap, 2, 7, r, g, b, a);
    draw_rect(cx - gap - 7, cy - 1, 7, 2, r, g, b, a);
    draw_rect(cx + gap, cy - 1, 7, 2, r, g, b, a);
    if (w->hit_marker > 0.0f) {
        draw_line(cx - 10, cy - 10, cx - 4, cy - 4, 1, 0.25f, 0.2f, 1);
        draw_line(cx + 4, cy - 4, cx + 10, cy - 10, 1, 0.25f, 0.2f, 1);
        draw_line(cx - 10, cy + 10, cx - 4, cy + 4, 1, 0.25f, 0.2f, 1);
        draw_line(cx + 4, cy + 4, cx + 10, cy + 10, 1, 0.25f, 0.2f, 1);
    }
}

static void draw_atmosphere_overlay(const World *w, float t) {
    draw_rect(0, 0, 848, 512, 0.0f, 0.045f, 0.055f, 0.07f);
    draw_rect(0, 0, 848, 34, 0, 0.01f, 0.015f, 0.28f);
    draw_rect(0, 478, 848, 34, 0, 0.01f, 0.015f, 0.32f);
    draw_rect(0, 0, 28, 512, 0, 0.01f, 0.015f, 0.25f);
    draw_rect(820, 0, 28, 512, 0, 0.01f, 0.015f, 0.25f);
    {
        float hurt = w->damage_flash * 0.32f + (w->hp < 35.0f && w->hp > 0.0f ? (0.06f + 0.04f * sinf(t * 5.0f)) : 0.0f);
        if (hurt > 0.0f) {
            draw_rect(0, 0, 848, 60, 0.55f, 0.0f, 0.02f, hurt);
            draw_rect(0, 452, 848, 60, 0.55f, 0.0f, 0.02f, hurt);
            draw_rect(0, 0, 52, 512, 0.55f, 0.0f, 0.02f, hurt);
            draw_rect(796, 0, 52, 512, 0.55f, 0.0f, 0.02f, hurt);
        }
    }
}

static void draw_hud(const World *w, float t) {
    char buf[200];
    int placed = w->sockets_filled[0] + w->sockets_filled[1] + w->sockets_filled[2];
    draw_atmosphere_overlay(w, t);
    draw_rect(14, 12, 306, 58, 0.01f, 0.025f, 0.032f, 0.74f);
    draw_rect(14, 12, 3, 58, 0.75f, 0.52f, 0.22f, 0.95f);
    draw_text(25, 17, 14, w->rooms[w->current_zone].name, 0.88f, 0.78f, 0.52f, 1);
    draw_text(25, 38, 10, objective_text(w), 0.74f, 0.9f, 0.9f, 1);
    snprintf(buf, sizeof(buf), "SOCKETS %d/3   KEYCARD:%s", placed, has_item_const(w, IT_KEYCARD) ? "YES" : "NO");
    draw_text(25, 54, 9, buf, 0.58f, 0.72f, 0.7f, 1);

    draw_ecg(w, t);
    draw_rect(646, 432, 186, 64, 0.015f, 0.035f, 0.04f, 0.8f);
    draw_outline(646, 432, 186, 64, 0.18f, 0.36f, 0.36f, 0.65f);
    draw_text(658, 438, 11, (w->weapon == 1 && w->has_shotgun) ? "R870 SHOTGUN" : "P99 HANDGUN", 0.85f, 0.78f, 0.55f, 1);
    snprintf(buf, sizeof(buf), "%d / %d", w->weapon == 1 && w->has_shotgun ? w->shotgun_mag : w->pistol_mag,
             w->weapon == 1 && w->has_shotgun ? w->shotgun_reserve : w->pistol_reserve);
    draw_text(742, 454, 22, buf, 1.0f, 0.92f, 0.72f, 1);
    draw_text(658, 478, 9, w->flashlight ? "[UP] LIGHT:ON" : "[UP] LIGHT:OFF", w->flashlight ? 0.7f : 0.45f, 0.85f, 0.8f, 1);

    if (w->reload_timer > 0.0f && w->reload_total > 0.0f) {
        float f = 1.0f - w->reload_timer / w->reload_total;
        draw_rect(656, 470, 166, 4, 0.2f, 0.2f, 0.2f, 1);
        draw_rect(656, 470, 166 * f, 4, 0.95f, 0.72f, 0.25f, 1);
    }
    if (w->stamina < 97.0f) {
        draw_rect(282, 488, 284, 5, 0.1f, 0.15f, 0.15f, 0.8f);
        draw_rect(282, 488, 284 * (w->stamina / 100.0f), 5, 0.4f, 0.78f, 0.68f, 0.9f);
    }
    if (w->boss_awake && !w->boss_dead) {
        int i; float frac = 0.0f;
        for (i = 0; i < WORLD_MAX_ENEMIES; ++i) if (w->enemies[i].type == EN_BOSS && w->enemies[i].max_hp > 0) frac = w->enemies[i].hp / w->enemies[i].max_hp;
        if (frac < 0) frac = 0;
        draw_rect(264, 410, 320, 22, 0.04f, 0.015f, 0.02f, 0.85f);
        draw_rect(268, 424, 312 * frac, 5, 0.85f, 0.16f, 0.12f, 1);
        draw_text_center(424, 412, 10, "MUTANT WARDEN", 1.0f, 0.55f, 0.45f, 1);
    }
    if (w->ui_mode == WORLD_UI_NONE) {
        draw_crosshair(w);
        if (w->prompt[0]) {
            float tw = (float)strlen(w->prompt) * text_advance(11) + 28.0f;
            if (tw > 820) tw = 820;
            draw_rect(424 - tw * 0.5f, 364, tw, 26, 0.01f, 0.035f, 0.04f, 0.86f);
            draw_outline(424 - tw * 0.5f, 364, tw, 26, 0.55f, 0.48f, 0.25f, 0.85f);
            draw_text_center(424, 370, 11, w->prompt, 0.96f, 0.88f, 0.64f, 1);
        }
    }
    if (w->message_timer > 0.0f) {
        float ma = w->message_timer < 0.5f ? w->message_timer * 2.0f : 1.0f;
        float tw = (float)strlen(w->message) * text_advance(10) + 26.0f;
        if (tw > 820) tw = 820;
        draw_rect(424 - tw * 0.5f, 78, tw, 28, 0.02f, 0.04f, 0.045f, 0.86f * ma);
        draw_text_center(424, 85, 10, w->message, 0.88f, 0.95f, 0.92f, ma);
    }
    if (w->grabbed_enemy >= 0) {
        draw_rect(224, 188, 400, 92, 0.12f, 0.01f, 0.02f, 0.9f);
        draw_outline(224, 188, 400, 92, 1, 0.2f, 0.15f, 1);
        draw_text_center(424, 198, 18, "GRABBED!", 1, 0.3f, 0.2f, 1);
        draw_text_center(424, 226, 11, "MASH [CROSS] / [CIRCLE]  OR  [SQUARE] KNIFE", 1, 0.85f, 0.7f, 1);
        draw_rect(250, 254, 348, 12, 0.2f, 0.05f, 0.05f, 1);
        draw_rect(250, 254, 348 * (w->qte_progress > 1 ? 1 : (w->qte_progress > 0 ? w->qte_progress : 0)), 12, 0.2f, 1, 0.4f, 1);
    }
}

static void draw_modals(const World *w) {
    if (w->ui_mode == WORLD_UI_STATUE) {
        draw_rect(150, 104, 548, 300, 0.015f, 0.035f, 0.04f, 0.95f);
        draw_outline(150, 104, 548, 300, 0.78f, 0.62f, 0.3f, 1);
        draw_text_center(424, 120, 20, "THE THREE CRESTS", 0.95f, 0.8f, 0.45f, 1);
        draw_text_center(424, 158, 11, "INSCRIPTION: THE LION KNEELS, THE EAGLE SOARS,", 0.8f, 0.92f, 0.88f, 1);
        draw_text_center(424, 176, 11, "AND LAST OF ALL STANDS THE STAG.", 0.8f, 0.92f, 0.88f, 1);
        {
            int i;
            for (i = 0; i < 3; ++i) {
                float x = 180.0f + (float)i * 172.0f;
                int sel = (w->statue_sel == i);
                draw_rect(x, 214, 156, 104, sel ? 0.16f : 0.05f, sel ? 0.13f : 0.08f, 0.1f, 1);
                draw_outline(x, 214, 156, 104, sel ? 0.95f : 0.3f, sel ? 0.72f : 0.4f, 0.25f, 1);
                {
                    char num[32];
                    snprintf(num, sizeof(num), "DIAL %d", i + 1);
                    draw_text_center(x + 78, 226, 10, num, 0.7f, 0.8f, 0.8f, 1);
                }
                draw_text_center(x + 78, 260, 16, world_statue_symbol_name(w->statue_vals[i]), 1, 0.88f, 0.55f, 1);
            }
        }
        draw_text_center(424, 350, 10, "[LEFT/RIGHT] SELECT DIAL   [CROSS] ROTATE CREST   [CIRCLE] LEAVE", 0.78f, 0.9f, 0.88f, 1);
        draw_text_center(424, 374, 10, "KING = LION   SKY = EAGLE   HART = STAG", 0.6f, 0.72f, 0.7f, 1);
    } else if (w->ui_mode == WORLD_UI_SOCKET) {
        static const char *romans[3] = {"I", "II", "III"};
        static const char *med_names[3] = {"SUN MEDALLION", "WOLF MEDALLION", "EAGLE MEDALLION"};
        int types[3] = {IT_MED_SUN, IT_MED_WOLF, IT_MED_EAGLE}, i;
        char title[80];
        snprintf(title, sizeof(title), "MEDALLION SOCKET %s", romans[w->ui_socket]);
        draw_rect(164, 112, 520, 288, 0.015f, 0.035f, 0.04f, 0.95f);
        draw_outline(164, 112, 520, 288, 0.78f, 0.62f, 0.3f, 1);
        draw_text_center(424, 128, 19, title, 0.95f, 0.8f, 0.45f, 1);
        draw_text_center(424, 164, 11, "ENGRAVING ON WALL: DAWN = I, PACK = II, SKY = III", 0.78f, 0.92f, 0.88f, 1);
        for (i = 0; i < 3; ++i) {
            float y = 202.0f + (float)i * 40.0f;
            int sel = (w->socket_choice == i), own = has_item_const(w, types[i]);
            draw_rect(214, y, 420, 32, sel ? 0.15f : 0.04f, sel ? 0.12f : 0.07f, 0.09f, 1);
            draw_outline(214, y, 420, 32, sel ? 0.95f : 0.25f, sel ? 0.72f : 0.35f, 0.25f, 1);
            draw_text(230, y + 8, 13, med_names[i], 0.95f, 0.85f, 0.58f, 1);
            draw_text(510, y + 9, 11, own ? "OWNED" : "MISSING", own ? 0.4f : 1.0f, own ? 1.0f : 0.35f, 0.3f, 1);
        }
        draw_text_center(424, 354, 11, "[LEFT/RIGHT] CHOOSE   [CROSS] INSERT   [CIRCLE] BACK", 0.8f, 0.9f, 0.88f, 1);
    }
}

static void draw_transition(const World *w) {
    if (w->transition_timer > 0.0f) {
        float p = w->transition_timer / 1.15f;
        float fade = sinf(p * PI_G);
        if (fade < 0.0f) fade = 0.0f;
        draw_rect(0, 0, 848, 512, 0, 0.015f, 0.02f, fade * 0.86f);
        draw_rect(0, 0, 848, 52, 0, 0, 0, 0.85f);
        draw_rect(0, 460, 848, 52, 0, 0, 0, 0.85f);
        if (fade > 0.35f) {
            draw_text_center(424, 230, 13, "LOADING - SECTOR TRANSITION", 0.62f, 0.8f, 0.78f, fade);
            draw_text_center(424, 258, 24, w->rooms[w->current_zone].name, 0.98f, 0.86f, 0.58f, fade);
            draw_rect(324, 300, 200 * (1.0f - p), 3, 0.9f, 0.7f, 0.3f, fade);
        }
    }
}

static void draw_wrapped_center(float cx, float y, int max_chars, float size, const char *str, float r, float g, float b, float a) {
    char line[80];
    int len = (int)strlen(str), pos = 0, rown = 0;
    while (pos < len && rown < 4) {
        int remain = len - pos, take = remain < max_chars ? remain : max_chars, j;
        if (take < remain) {
            j = take;
            while (j > 16 && str[pos + j] != ' ') j--;
            if (j > 16) take = j;
        }
        if (take > (int)sizeof(line) - 1) take = sizeof(line) - 1;
        memcpy(line, str + pos, (size_t)take); line[take] = '\0';
        draw_text_center(cx, y + (float)rown * (size + 5.0f), size, line, r, g, b, a);
        pos += take;
        while (str[pos] == ' ') pos++;
        rown++;
    }
}

static void draw_item_icon(int type, float x, float y, float w, float h) {
    float cx = x + w * 0.5f, cy = y + h * 0.5f, u = w * 0.12f;
    switch (type) {
        case IT_HANDGUN: case IT_SHOTGUN:
            draw_rect(x + w * 0.18f, cy - u * 0.55f, w * 0.6f, u * 0.8f, 0.65f, 0.72f, 0.75f, 1);
            draw_rect(x + w * 0.25f, cy, u * 1.2f, u * 2.4f, 0.45f, 0.48f, 0.5f, 1);
            break;
        case IT_KNIFE:
            draw_line(cx - w * 0.22f, cy + h * 0.22f, cx + w * 0.2f, cy - h * 0.22f, 0.8f, 0.88f, 0.9f, 1);
            draw_line(cx - w * 0.2f, cy + h * 0.05f, cx - w * 0.05f, cy + h * 0.2f, 0.5f, 0.42f, 0.3f, 1);
            break;
        case IT_SPRAY:
            draw_rect(cx - u, cy - u * 1.8f, u * 2, u * 3.6f, 0.75f, 1, 0.8f, 1);
            draw_rect(cx - u * 0.25f, cy - u * 0.8f, u * 0.5f, u * 1.6f, 0.2f, 0.55f, 0.25f, 1);
            draw_rect(cx - u * 0.8f, cy - u * 0.25f, u * 1.6f, u * 0.5f, 0.2f, 0.55f, 0.25f, 1);
            break;
        case IT_HERB: case IT_HERB_MIX:
            draw_line(cx, cy + h * 0.25f, cx - w * 0.2f, cy - h * 0.2f, 0.45f, 1, 0.45f, 1);
            draw_line(cx, cy + h * 0.25f, cx + w * 0.22f, cy - h * 0.24f, 0.55f, 1, 0.55f, 1);
            draw_rect(cx - 2, cy - 3, 4, 6, 0.7f, 1, 0.5f, 1);
            break;
        case IT_PISTOL_AMMO: case IT_SHELLS:
            draw_rect(x + w * 0.2f, cy + h * 0.05f, w * 0.6f, h * 0.2f, 0.78f, 0.6f, 0.25f, 1);
            draw_rect(x + w * 0.22f, cy - h * 0.15f, w * 0.12f, h * 0.2f, 0.95f, 0.78f, 0.35f, 1);
            draw_rect(x + w * 0.42f, cy - h * 0.15f, w * 0.12f, h * 0.2f, 0.95f, 0.78f, 0.35f, 1);
            draw_rect(x + w * 0.62f, cy - h * 0.15f, w * 0.12f, h * 0.2f, 0.95f, 0.78f, 0.35f, 1);
            break;
        case IT_KEYCARD:
            draw_outline(x + w * 0.22f, cy - h * 0.2f, w * 0.56f, h * 0.4f, 0.55f, 0.95f, 1, 1);
            draw_rect(x + w * 0.25f, cy - h * 0.1f, w * 0.5f, 3, 0.9f, 0.72f, 0.25f, 1);
            break;
        default:
            draw_line(cx, cy - h * 0.24f, cx + w * 0.2f, cy, 1, 0.82f, 0.35f, 1);
            draw_line(cx + w * 0.2f, cy, cx, cy + h * 0.24f, 1, 0.82f, 0.35f, 1);
            draw_line(cx, cy + h * 0.24f, cx - w * 0.2f, cy, 1, 0.82f, 0.35f, 1);
            draw_line(cx - w * 0.2f, cy, cx, cy - h * 0.24f, 1, 0.82f, 0.35f, 1);
            break;
    }
}

static ProcMeshId item_model_mesh(int type) {
    switch (type) {
        case IT_HANDGUN: return PM_HANDGUN;
        case IT_SHOTGUN: return PM_SHOTGUN;
        case IT_KNIFE: return PM_KNIFE;
        case IT_SPRAY: return PM_SPRAY;
        case IT_HERB: case IT_HERB_MIX: return PM_HERB;
        case IT_KEYCARD: return PM_KEYCARD;
        case IT_MED_SUN: case IT_MED_WOLF: case IT_MED_EAGLE: return PM_MEDALLION;
        default: return PM_AMMO_BOX;
    }
}

static void render_inspect_model(const World *w, int full_screen) {
    GameCamera icam = w->cam;
    float fx, fy, fz, rx, rz, ux, uy, uz, px, py, pz, s = 1.6f, oz = 0.0f;
    int type = w->inv_count > 0 && w->inv_sel >= 0 && w->inv_sel < w->inv_count ? w->inv[w->inv_sel].type : IT_HANDGUN;
    icam.fov = 44.0f;
    camera_basis(&icam, &fx, &fy, &fz, &rx, &rz);
    ux = fy * rz; uy = fz * rx - fx * rz; uz = -fy * rx;
    {
        float l = sqrtf(ux * ux + uy * uy + uz * uz);
        if (l > 0.001f) { ux /= l; uy /= l; uz /= l; } else { ux = 0; uy = 1; uz = 0; }
    }
    if (full_screen) {
        px = icam.eye_x + fx * 2.75f; py = icam.eye_y + fy * 2.75f + 0.05f; pz = icam.eye_z + fz * 2.75f;
    } else {
        px = icam.eye_x + fx * 2.75f + rx * 1.05f; py = icam.eye_y + fy * 2.75f - 0.04f; pz = icam.eye_z + fz * 2.75f + rz * 1.05f;
    }
    switch (type) {
        case IT_HANDGUN: s = 1.75f; oz = -0.1f; break;
        case IT_SHOTGUN: s = full_screen ? 1.45f : 1.1f; oz = -0.2f; break;
        case IT_KNIFE: s = 2.0f; oz = -0.15f; break;
        case IT_SPRAY: s = 2.4f; break;
        case IT_HERB: case IT_HERB_MIX: s = 2.4f; break;
        case IT_PISTOL_AMMO: case IT_SHELLS: s = 2.1f; break;
        case IT_KEYCARD: s = 2.7f; break;
        default: s = 2.6f; break;
    }
    if (full_screen) s *= 1.15f;
    {
        Mat4 m = trs(px, py, pz, w->inv_rot, 0.22f + sinf(w->inv_rot * 0.7f) * 0.12f, 0, s, s, s);
        m = mat_mul(m, mat_t(0, 0, oz));
        tiny3d_Clear(0x00000000u, TINY3D_CLEAR_ZBUFFER);
        set_3d_camera(&icam);
        draw_mesh_full(w, assets_proc_mesh(item_model_mesh(type)), m, -1, 1.15f, 1.18f, 1.15f, 1.0f, 0.38f, 0, 1, 1, 1);
    }
    ui_begin();
}

static void draw_inventory(const World *w, float t) {
    const float ox = 32.0f, oy = 92.0f, cell = 50.0f;
    char buf[128];
    int i, c, r;
    draw_rect(20, 14, 808, 484, 0.02f, 0.04f, 0.045f, 0.52f);
    draw_outline(20, 14, 808, 484, 0.55f, 0.44f, 0.24f, 0.9f);
    draw_text(36, 24, 20, "ATTACHE CASE / INVENTORY", 0.95f, 0.84f, 0.56f, 1);
    draw_text(36, 52, 10, "TACTICAL EQUIPMENT & KEY ITEMS - RIGHT STICK ROTATES 3D VIEW", 0.55f, 0.75f, 0.75f, 1);

    draw_rect(ox - 8, oy - 8, INV_COLS * cell + 16, INV_ROWS * cell + 16, 0.025f, 0.035f, 0.038f, 1);
    draw_outline(ox - 8, oy - 8, INV_COLS * cell + 16, INV_ROWS * cell + 16, 0.58f, 0.46f, 0.24f, 1);
    for (r = 0; r < INV_ROWS; ++r) {
        for (c = 0; c < INV_COLS; ++c) {
            draw_outline(ox + c * cell + 1, oy + r * cell + 1, cell - 2, cell - 2, 0.14f, 0.24f, 0.24f, 0.85f);
        }
    }
    for (i = 0; i < w->inv_count; ++i) {
        const InvItem *it = &w->inv[i];
        float x = ox + it->col * cell, y = oy + it->row * cell, iw = it->w * cell - 4, ih = it->h * cell - 4;
        float cr, cg, cb;
        int selected = (i == w->inv_sel), src = (i == w->inv_combine);
        world_item_color(it->type, &cr, &cg, &cb);
        draw_rect(x + 2, y + 2, iw, ih, cr, cg, cb, selected ? 0.95f : 0.8f);
        draw_outline(x + 2, y + 2, iw, ih, src ? 0.3f : (selected ? 1.0f : 0.4f), src ? 1.0f : (selected ? 0.82f : 0.45f), src ? 1.0f : 0.3f, 1);
        draw_item_icon(it->type, x + 2, y + 2, iw, ih);
        if (it->qty > 1) {
            snprintf(buf, sizeof(buf), "%d", it->qty);
            draw_text(x + iw - (float)strlen(buf) * 7.0f - 4, y + ih - 14, 11, buf, 1, 0.95f, 0.65f, 1);
        }
        if (selected) draw_text(x + 5, y + 4, 10, ">", 1, 0.9f, 0.4f, 1);
    }

    if (w->inv_count > 0 && w->inv_sel >= 0 && w->inv_sel < w->inv_count) {
        int type = w->inv[w->inv_sel].type;
        const char *desc = world_item_desc(type);
        draw_text(384, 290, 15, world_item_name(type), 0.98f, 0.86f, 0.56f, 1);
        {
            /* Wrap description manually into three short lines by character budget. */
            char line[64]; int len = (int)strlen(desc), pos = 0, rown = 0;
            while (pos < len && rown < 3) {
                int take = len - pos < 56 ? len - pos : 56, j;
                if (take < len - pos) {
                    j = take;
                    while (j > 20 && desc[pos + j] != ' ') j--;
                    take = j > 20 ? j : take;
                }
                memcpy(line, desc + pos, (size_t)take); line[take] = '\0';
                draw_text(384, 314 + rown * 15, 10, line, 0.78f, 0.88f, 0.88f, 1);
                pos += take;
                while (desc[pos] == ' ') pos++;
                rown++;
            }
        }
        if (type == IT_HANDGUN) { snprintf(buf, sizeof(buf), "MAG %d/12  RESERVE %d", w->pistol_mag, w->pistol_reserve); draw_text(384, 366, 10, buf, 0.9f, 0.8f, 0.5f, 1); }
        if (type == IT_SHOTGUN) { snprintf(buf, sizeof(buf), "SHELLS %d/6  RESERVE %d", w->shotgun_mag, w->shotgun_reserve); draw_text(384, 366, 10, buf, 0.9f, 0.8f, 0.5f, 1); }
    }

    draw_rect(30, 318, 326, 66, 0.01f, 0.025f, 0.03f, 0.85f);
    snprintf(buf, sizeof(buf), "9mm: %d res    12g: %d res", w->pistol_reserve, w->shotgun_reserve);
    draw_text(40, 326, 10, buf, 0.8f, 0.88f, 0.82f, 1);
    draw_text(40, 346, 10, w->inv_combine >= 0 ? "COMBINE MODE: SELECT TARGET + CROSS" : "CROSS: USE/EQUIP   SQUARE: COMBINE", w->inv_combine >= 0 ? 0.35f : 0.88f, w->inv_combine >= 0 ? 1.0f : 0.8f, 0.6f, 1);
    draw_text(40, 366, 10, "R3: INSPECT 3D   TRIANGLE/CIRCLE: CLOSE", 0.62f, 0.8f, 0.8f, 1);
    draw_outline(370, 74, 446, 204, 0.32f, 0.48f, 0.48f, 0.7f);
    draw_text(388, 82, 9, "3D ITEM INSPECTION", 0.55f, 0.82f, 0.78f, 1);
    if (w->message_timer > 0.0f) {
        draw_rect(34, 404, 780, 26, 0.01f, 0.03f, 0.035f, 0.9f);
        draw_text_center(424, 411, 10, w->message, 0.9f, 0.96f, 0.9f, 1);
    }
    (void)t;
}

static void draw_title(const World *w, int title_sel, float t) {
    int i;
    for (i = 0; i < 10; ++i) draw_rect(0, 200 + i * 32, 848, 34, 0.0f, 0.015f, 0.02f, 0.08f + (float)i * 0.06f);
    draw_rect(0, 0, 848, 512, 0, 0.02f, 0.03f, 0.24f);
    draw_text(72, 68, 44, "NIGHTFALL", 0.86f, 0.92f, 0.88f, 1);
    draw_text(76, 122, 28, "P R E C I N C T", 0.86f, 0.62f, 0.3f, 1);
    draw_text(76, 164, 11, "PROCEDURAL SURVIVAL HORROR  /  PSL1GHT + TINY3D", 0.5f, 0.76f, 0.76f, 1);
    draw_rect(72, 188, 320, 2, 0.75f, 0.48f, 0.2f, 0.8f);

    draw_rect(58, 232, 360, 122, 0.01f, 0.025f, 0.03f, 0.78f);
    draw_rect(64, 242 + title_sel * 44, 4, 34, 0.95f, 0.68f, 0.25f, 1);
    draw_text(82, 248, 20, "NEW GAME", title_sel == 0 ? 1.0f : 0.65f, title_sel == 0 ? 0.88f : 0.72f, 0.55f, 1);
    {
        float gr = world_checkpoint_valid() ? 1.0f : 0.45f;
        draw_text(82, 292, 20, "CONTINUE", title_sel == 1 ? gr : gr * 0.65f, title_sel == 1 ? gr * 0.88f : gr * 0.7f, 0.55f, 1);
    }
    draw_text(82, 334, 10, "[CROSS] SELECT   [UP/DOWN] CHOOSE", 0.62f, 0.82f, 0.8f, 1);

    draw_rect(52, 378, 744, 112, 0.01f, 0.025f, 0.03f, 0.78f);
    draw_text(66, 388, 10, "CONTROLS:  L-STICK MOVE   R-STICK CAMERA/AIM   L1/L2 OVER-SHOULDER AIM   R1/R2 SHOOT", 0.78f, 0.9f, 0.86f, 1);
    draw_text(66, 408, 10, "SQUARE KNIFE   CIRCLE/L3 SPRINT   R3 RELOAD   X INTERACT   BACK+X/CIRCLE 180 TURN", 0.78f, 0.9f, 0.86f, 1);
    draw_text(66, 428, 10, "TRIANGLE/SELECT INVENTORY   D-PAD LEFT/RIGHT WEAPON   D-PAD UP FLASHLIGHT", 0.78f, 0.9f, 0.86f, 1);
    draw_text(66, 454, 9, "FLASHLIGHT ON ATTRACTS INFECTED. HEADSHOTS STUN. LEG SHOTS SLOW.", (0.6f + 0.4f * sinf(t * 2.0f)), 0.75f, 0.62f, 1);
}

static void draw_end_screen(const World *w, GameScreen screen) {
    char buf[120];
    draw_rect(0, 0, 848, 512, screen == SCREEN_DEAD ? 0.12f : 0.01f, 0.015f, screen == SCREEN_DEAD ? 0.02f : 0.03f, 0.86f);
    if (screen == SCREEN_DEAD) {
        draw_text_center(424, 132, 44, "YOU DIED", 0.88f, 0.14f, 0.12f, 1);
        draw_line(260, 196, 590, 196, 0.75f, 0.15f, 0.1f, 1);
        draw_text_center(424, 222, 13, world_checkpoint_valid() ? "[CROSS] LOAD CHECKPOINT   /   [CIRCLE] TITLE" : "[CROSS] TRY AGAIN   /   [CIRCLE] TITLE", 0.9f, 0.8f, 0.65f, 1);
    } else {
        int mins = (int)(w->time_played / 60.0f), secs = (int)(w->time_played) % 60;
        char rank = (w->time_played < 900.0f && w->hp > 50.0f) ? 'S' : (w->time_played < 1500.0f ? 'A' : 'B');
        draw_text_center(424, 86, 32, "PRECINCT ESCAPED", 0.95f, 0.84f, 0.52f, 1);
        draw_text_center(424, 132, 12, "THE SURVIVOR LIVES TO SEE ANOTHER DAWN", 0.68f, 0.88f, 0.84f, 1);
        draw_rect(224, 176, 400, 196, 0.02f, 0.045f, 0.05f, 0.92f);
        draw_outline(224, 176, 400, 196, 0.65f, 0.5f, 0.25f, 1);
        snprintf(buf, sizeof(buf), "CLEAR TIME:  %02d:%02d", mins, secs); draw_text(254, 196, 15, buf, 0.9f, 0.95f, 0.9f, 1);
        snprintf(buf, sizeof(buf), "INFECTED NEUTRALIZED:  %d", w->kills); draw_text(254, 228, 15, buf, 0.9f, 0.95f, 0.9f, 1);
        snprintf(buf, sizeof(buf), "CRITICAL HEADSHOTS:  %d", w->headshots); draw_text(254, 260, 15, buf, 0.9f, 0.95f, 0.9f, 1);
        snprintf(buf, sizeof(buf), "SHOTS FIRED:  %d", w->shots_fired); draw_text(254, 292, 15, buf, 0.9f, 0.95f, 0.9f, 1);
        snprintf(buf, sizeof(buf), "RANK: %c", rank); draw_text_center(424, 334, 22, buf, 1, 0.8f, 0.35f, 1);
        draw_text_center(424, 408, 12, "[CROSS] PLAY AGAIN   /   [CIRCLE] TITLE", 0.85f, 0.94f, 0.88f, 1);
    }
}

int graphics_init(void) {
    if (g_graphics_ready) return 1;
    if (tiny3d_Init(6 * 1024 * 1024) != TINY3D_OK) return 0;
    if (!assets_proc_init()) return 0;
    if (!init_font_atlas()) return 0;
    g_graphics_ready = 1;
    return 1;
}

void graphics_shutdown(void) {
    if (!g_graphics_ready) return;
    tiny3d_Flip();
    tiny3d_Exit();
    assets_proc_shutdown();
    g_graphics_ready = 0;
}

void graphics_render(const World *w, GameScreen screen, float global_time, int title_sel) {
    int i;
    if (!g_graphics_ready) return;
    g_render_time = global_time;
    {
        int li;
        for (li = 0; li < 128; ++li) {
            float fl = 1.0f;
            if (li < w->prop_count && li < WORLD_MAX_PROPS && w->props[li].type == PROP_LAMP) fl = lamp_flicker(li, w->props[li].param);
            g_lamp_fl[li] = fl;
        }
    }

    tiny3d_Clear(0xff050a0eu, TINY3D_CLEAR_ALL);
    tiny3d_BlendFunc(1, TINY3D_BLEND_FUNC_SRC_RGB_SRC_ALPHA | TINY3D_BLEND_FUNC_SRC_ALPHA_SRC_ALPHA,
                     TINY3D_BLEND_FUNC_DST_RGB_ONE_MINUS_SRC_ALPHA | TINY3D_BLEND_FUNC_DST_ALPHA_ZERO,
                     TINY3D_BLEND_RGB_FUNC_ADD | TINY3D_BLEND_ALPHA_FUNC_ADD);
    tiny3d_AlphaTest(0, 0x10, TINY3D_ALPHA_FUNC_GEQUAL);

    set_3d_camera(&w->cam);
    draw_static_boxes(w);
    for (i = 0; i < WORLD_MAX_ENEMIES; ++i) {
        const Enemy *e = &w->enemies[i];
        if (e->active && e->state == AI_DEAD) draw_enemy(w, e);
    }
    draw_props(w, global_time);
    draw_doors_and_gate(w);
    draw_pickups(w, global_time);
    for (i = 0; i < WORLD_MAX_ENEMIES; ++i) {
        const Enemy *e = &w->enemies[i];
        if (e->active && e->state != AI_DEAD) draw_enemy(w, e);
    }
    draw_hero(w, global_time);
    draw_laser_particles_and_dust(w, screen, global_time);

    if (screen == SCREEN_INVENTORY) {
        if (w->inv_inspect) {
            ui_begin();
            draw_rect(0, 0, 848, 512, 0.005f, 0.015f, 0.02f, 0.94f);
            render_inspect_model(w, 1);
            draw_text_center(424, 74, 22, w->inv_count > 0 ? world_item_name(w->inv[w->inv_sel].type) : "EMPTY", 0.96f, 0.84f, 0.55f, 1);
            draw_rect(160, 352, 528, 88, 0.01f, 0.03f, 0.035f, 0.9f);
            if (w->inv_count > 0) draw_wrapped_center(424, 360, 62, 10, world_item_desc(w->inv[w->inv_sel].type), 0.8f, 0.92f, 0.9f, 1);
            draw_text_center(424, 404, 10, "[RIGHT STICK / LEFT-RIGHT] ROTATE   [R3 / CIRCLE] BACK", 0.65f, 0.88f, 0.82f, 1);
        } else {
            ui_begin();
            draw_rect(0, 0, 848, 512, 0.01f, 0.025f, 0.03f, 0.9f);
            render_inspect_model(w, 0);
            draw_inventory(w, global_time);
        }
    } else {
        ui_begin();
        if (screen == SCREEN_PLAY) {
            draw_hud(w, global_time);
            draw_modals(w);
            draw_transition(w);
        } else if (screen == SCREEN_TITLE) {
            draw_title(w, title_sel, global_time);
        } else if (screen == SCREEN_DEAD || screen == SCREEN_VICTORY) {
            draw_end_screen(w, screen);
        }
    }
    tiny3d_Flip();
}
