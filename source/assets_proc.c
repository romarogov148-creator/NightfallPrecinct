#include "assets_proc.h"

#include <audio/audio.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PAI 3.14159265358979323846f
#define AUDIO_SRATE 48000.0f
#define AUDIO_BLOCKS 8
#define MAX_VOICES 20
#define DELAY_LEN 18000

static ProcTexture g_textures[PT_COUNT];
static ProcMesh g_meshes[PM_COUNT];
static int g_proc_ready = 0;

static u32 s_noise_seed = 0x51f15e37u;

static u32 next_rand_u32(void) {
    s_noise_seed = s_noise_seed * 1664525u + 1013904223u;
    return s_noise_seed;
}

static float frand01(void) {
    return (float)(next_rand_u32() & 0x00ffffffu) / 16777216.0f;
}

static float hash2i(int x, int y, int seed) {
    u32 h = (u32)x * 374761393u + (u32)y * 668265263u + (u32)seed * 2147483647u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= h >> 16;
    return (float)(h & 0x00ffffffu) / 16777216.0f;
}

static float fade5(float t) {
    return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f);
}

static float lerp1(float a, float b, float t) {
    return a + (b - a) * t;
}

static float grad2(int hash, float x, float y) {
    switch (hash & 7) {
        case 0: return x + y;
        case 1: return -x + y;
        case 2: return x - y;
        case 3: return -x - y;
        case 4: return x;
        case 5: return -x;
        case 6: return y;
        default: return -y;
    }
}

static float noise2_periodic(float u, float v, int freq, int seed) {
    int xi = (int)floorf(u * (float)freq);
    int yi = (int)floorf(v * (float)freq);
    float xf = u * (float)freq - (float)xi;
    float yf = v * (float)freq - (float)yi;
    int x0 = ((xi % freq) + freq) % freq;
    int y0 = ((yi % freq) + freq) % freq;
    int x1 = (x0 + 1) % freq;
    int y1 = (y0 + 1) % freq;
    float u2 = fade5(xf);
    float v2 = fade5(yf);
    float n00 = grad2((int)(hash2i(x0, y0, seed) * 256.0f), xf, yf);
    float n10 = grad2((int)(hash2i(x1, y0, seed) * 256.0f), xf - 1.0f, yf);
    float n01 = grad2((int)(hash2i(x0, y1, seed) * 256.0f), xf, yf - 1.0f);
    float n11 = grad2((int)(hash2i(x1, y1, seed) * 256.0f), xf - 1.0f, yf - 1.0f);
    float nx0 = lerp1(n00, n10, u2);
    float nx1 = lerp1(n01, n11, u2);
    return lerp1(nx0, nx1, v2) * 0.7071f;
}

static float fbm(float u, float v, int base_freq, int octaves, int seed) {
    float sum = 0.0f, amp = 0.5f, norm = 0.0f;
    int f = base_freq;
    int i;
    for (i = 0; i < octaves; ++i) {
        sum += noise2_periodic(u, v, f, seed + i * 19) * amp;
        norm += amp;
        amp *= 0.5f;
        f *= 2;
    }
    return sum / norm;
}

static void clamp3(float *r, float *g, float *b) {
    if (*r < 0.0f) *r = 0.0f; else if (*r > 1.0f) *r = 1.0f;
    if (*g < 0.0f) *g = 0.0f; else if (*g > 1.0f) *g = 1.0f;
    if (*b < 0.0f) *b = 0.0f; else if (*b > 1.0f) *b = 1.0f;
}

u32 assets_proc_rgba(float r, float g, float b, float a) {
    int ri = (int)(r * 255.0f + 0.5f);
    int gi = (int)(g * 255.0f + 0.5f);
    int bi = (int)(b * 255.0f + 0.5f);
    int ai = (int)(a * 255.0f + 0.5f);
    if (ri < 0) ri = 0; else if (ri > 255) ri = 255;
    if (gi < 0) gi = 0; else if (gi > 255) gi = 255;
    if (bi < 0) bi = 0; else if (bi > 255) bi = 255;
    if (ai < 0) ai = 0; else if (ai > 255) ai = 255;
    return ((u32)ri << 24) | ((u32)gi << 16) | ((u32)bi << 8) | (u32)ai;
}

static void material_texel(int tex, int x, int y, float *r, float *g, float *b, float *h) {
    float u = (float)x / (float)PROC_TEX_SIZE;
    float v = (float)y / (float)PROC_TEX_SIZE;
    float n1 = fbm(u, v, 4, 4, tex * 31 + 7);
    float n2 = fbm(u, v, 16, 3, tex * 17 + 3);
    float n3 = noise2_periodic(u, v, 64, tex + 101);
    float rr = 0.5f, gg = 0.5f, bb = 0.5f, hh = 0.5f;

    switch (tex) {
        case PT_WET_TILE: {
            int tx = x % 32, ty = y % 32;
            int edge = (tx < 2 || ty < 2);
            float tile_var = hash2i(x / 32, y / 32, 12) * 0.16f;
            float puddle = fbm(u, v, 3, 3, 91);
            rr = 0.19f + tile_var + n2 * 0.08f;
            gg = 0.25f + tile_var + n2 * 0.08f;
            bb = 0.26f + tile_var + n2 * 0.07f;
            hh = edge ? 0.18f : 0.62f + n3 * 0.04f;
            if (edge) { rr *= 0.42f; gg *= 0.45f; bb *= 0.45f; }
            if (puddle > 0.16f && !edge) {
                float w = (puddle - 0.16f) * 2.4f;
                rr = lerp1(rr, 0.08f, w); gg = lerp1(gg, 0.13f, w); bb = lerp1(bb, 0.14f, w);
                hh -= w * 0.08f;
            }
            break;
        }
        case PT_PLASTER: {
            float peel = fbm(u, v, 6, 4, 44);
            float stain = fbm(u, v, 3, 3, 58);
            if (peel > 0.08f) {
                rr = 0.36f + n2 * 0.08f; gg = 0.31f + n2 * 0.07f; bb = 0.25f + n2 * 0.06f;
                hh = 0.32f + n2 * 0.06f;
                if (peel < 0.105f) { rr *= 0.55f; gg *= 0.55f; bb *= 0.55f; }
            } else {
                rr = 0.55f + n1 * 0.14f + n3 * 0.05f;
                gg = 0.56f + n1 * 0.14f + n3 * 0.05f;
                bb = 0.50f + n1 * 0.12f + n3 * 0.05f;
                hh = 0.65f + n2 * 0.06f;
            }
            if (stain < -0.15f) { float s = (-stain - 0.15f) * 2.5f; rr *= 1.0f - s * 0.45f; gg *= 1.0f - s * 0.35f; bb *= 1.0f - s * 0.5f; }
            break;
        }
        case PT_DARK_WOOD: {
            int plank = y / 32;
            float py = (float)(y % 32);
            float seam = (py < 1.6f) ? 1.0f : 0.0f;
            float grain = sinf((u * 38.0f + n1 * 5.0f + (float)plank * 1.7f) * PAI) * 0.5f + 0.5f;
            float tone = hash2i(0, plank, 71) * 0.08f;
            rr = 0.19f + grain * 0.09f + tone + n2 * 0.03f;
            gg = 0.11f + grain * 0.05f + tone * 0.6f + n2 * 0.02f;
            bb = 0.065f + grain * 0.03f + tone * 0.4f;
            hh = 0.55f + grain * 0.12f - seam * 0.4f;
            if (seam > 0.5f) { rr *= 0.3f; gg *= 0.3f; bb *= 0.3f; }
            break;
        }
        case PT_RUST_METAL: {
            float rust = fbm(u, v, 5, 5, 131);
            float scratch = noise2_periodic(u, v, 128, 9) * noise2_periodic(u * 0.02f, v, 32, 10);
            rr = 0.24f + n3 * 0.04f + scratch * 0.08f;
            gg = 0.26f + n3 * 0.04f + scratch * 0.08f;
            bb = 0.27f + n3 * 0.04f + scratch * 0.08f;
            hh = 0.58f + n3 * 0.04f;
            if (rust > -0.04f) {
                float t = (rust + 0.04f) * 3.2f;
                if (t > 1.0f) t = 1.0f;
                rr = lerp1(rr, 0.46f + n2 * 0.1f, t);
                gg = lerp1(gg, 0.19f + n2 * 0.05f, t);
                bb = lerp1(bb, 0.08f, t);
                hh -= t * (0.18f + n3 * 0.08f);
            }
            if ((x % 32) > 14 && (x % 32) < 18 && (y % 32) > 14 && (y % 32) < 18) {
                float dx = (float)(x % 32) - 16.0f, dy = (float)(y % 32) - 16.0f;
                if (dx * dx + dy * dy < 4.0f) { hh += 0.25f; rr += 0.06f; gg += 0.06f; bb += 0.06f; }
            }
            break;
        }
        case PT_BRICK: {
            int row = y / 16;
            int bx = (x + (row & 1) * 16) % 32;
            int by = y % 16;
            int mortar = (bx < 2 || by < 2);
            float bv = hash2i((x + (row & 1) * 16) / 32, row, 88) * 0.16f;
            if (mortar) {
                rr = 0.26f + n3 * 0.05f; gg = 0.25f + n3 * 0.05f; bb = 0.23f + n3 * 0.05f;
                hh = 0.2f + n3 * 0.03f;
            } else {
                rr = 0.38f + bv + n2 * 0.07f;
                gg = 0.17f + bv * 0.45f + n2 * 0.04f;
                bb = 0.12f + bv * 0.3f + n2 * 0.03f;
                hh = 0.68f + n2 * 0.06f;
                float soot = fbm(u, v, 3, 3, 202);
                if (soot > 0.08f) { float s = (soot - 0.08f) * 2.0f; rr *= 1.0f - s * 0.5f; gg *= 1.0f - s * 0.5f; bb *= 1.0f - s * 0.5f; }
            }
            break;
        }
        case PT_LEATHER: {
            float crease = 1.0f - fabsf(noise2_periodic(u, v, 24, 303)) * 4.0f;
            if (crease < 0.0f) crease = 0.0f;
            float grain = noise2_periodic(u, v, 96, 311);
            rr = 0.19f + grain * 0.025f - crease * 0.05f + n1 * 0.03f;
            gg = 0.125f + grain * 0.018f - crease * 0.035f + n1 * 0.02f;
            bb = 0.085f + grain * 0.014f - crease * 0.025f;
            hh = 0.56f + grain * 0.06f - crease * 0.2f;
            if (x % 64 < 2 || y % 64 < 2) { hh += 0.1f; rr += 0.035f; gg += 0.025f; bb += 0.015f; }
            break;
        }
        case PT_FLESH: {
            float rot = fbm(u, v, 5, 4, 401);
            float vein = fabsf(noise2_periodic(u, v, 12, 419));
            rr = 0.42f + n1 * 0.18f - n2 * 0.06f;
            gg = 0.18f + rot * 0.16f;
            bb = 0.17f + rot * 0.12f;
            if (rot > 0.12f) { float t = (rot - 0.12f) * 3.0f; if (t > 1.0f) t = 1.0f; rr = lerp1(rr, 0.28f, t); gg = lerp1(gg, 0.33f, t); bb = lerp1(bb, 0.24f, t); }
            if (vein < 0.035f) { rr *= 0.42f; gg *= 0.35f; bb *= 0.35f; }
            hh = 0.55f + n1 * 0.22f - (vein < 0.035f ? 0.2f : 0.0f);
            break;
        }
        case PT_STONE: {
            float vein = fabsf(noise2_periodic(u, v, 8, 501));
            rr = 0.38f + n1 * 0.12f + n3 * 0.07f;
            gg = 0.40f + n1 * 0.12f + n3 * 0.07f;
            bb = 0.40f + n1 * 0.11f + n3 * 0.07f;
            hh = 0.55f + n2 * 0.1f;
            if (vein < 0.025f) { rr *= 0.55f; gg *= 0.55f; bb *= 0.55f; hh -= 0.2f; }
            break;
        }
        case PT_SKIN: {
            rr = 0.58f + n1 * 0.08f + n3 * 0.018f;
            gg = 0.41f + n1 * 0.06f + n3 * 0.015f;
            bb = 0.32f + n1 * 0.05f + n3 * 0.012f;
            hh = 0.55f + n3 * 0.025f;
            break;
        }
        case PT_CLOTH: {
            float weave = (((x & 3) < 2) ^ ((y & 3) < 2)) ? 0.018f : -0.018f;
            rr = 0.14f + n1 * 0.05f + weave;
            gg = 0.18f + n1 * 0.05f + weave;
            bb = 0.22f + n1 * 0.06f + weave;
            hh = 0.55f + weave * 3.0f + n2 * 0.05f;
            break;
        }
        case PT_GUNMETAL: {
            float brush = noise2_periodic(u, v, 64, 601) * 0.03f;
            rr = 0.19f + brush + n3 * 0.015f;
            gg = 0.21f + brush + n3 * 0.015f;
            bb = 0.23f + brush + n3 * 0.015f;
            hh = 0.55f + brush * 2.0f;
            break;
        }
        case PT_BRASS: {
            float patina = fbm(u, v, 8, 3, 701);
            rr = 0.62f + n2 * 0.09f - (patina > 0.12f ? 0.15f : 0.0f);
            gg = 0.47f + n2 * 0.07f - (patina > 0.12f ? 0.08f : 0.0f);
            bb = 0.17f + n2 * 0.04f;
            hh = 0.6f + n3 * 0.03f;
            break;
        }
        default:
            break;
    }
    *r = rr; *g = gg; *b = bb; *h = hh;
    clamp3(r, g, b);
}

static int build_texture(int id) {
    const int W = PROC_TEX_SIZE, H = PROC_TEX_SIZE;
    float heights[W * H];
    float cols[W * H * 3];
    u32 *pixels = (u32 *)malloc(sizeof(u32) * W * H);
    u8 *normals = (u8 *)malloc((size_t)W * H * 4);
    u32 *rsx = NULL;
    u32 addr;
    int x, y;
    if (!pixels || !normals) { free(pixels); free(normals); return 0; }

    for (y = 0; y < H; ++y) {
        for (x = 0; x < W; ++x) {
            float r, g, b, h;
            material_texel(id, x, y, &r, &g, &b, &h);
            heights[y * W + x] = h;
            cols[(y * W + x) * 3 + 0] = r;
            cols[(y * W + x) * 3 + 1] = g;
            cols[(y * W + x) * 3 + 2] = b;
        }
    }

    rsx = (u32 *)tiny3d_AllocTexture(W * H * 4 + 16);
    if (!rsx) { free(pixels); free(normals); return 0; }
    addr = ((u32)(u64)rsx + 15u) & ~15u;
    rsx = (u32 *)(u64)addr;

    for (y = 0; y < H; ++y) {
        for (x = 0; x < W; ++x) {
            int xl = (x + W - 1) % W, xr = (x + 1) % W;
            int yu = (y + H - 1) % H, yd = (y + 1) % H;
            float dx = (heights[y * W + xr] - heights[y * W + xl]) * 3.8f;
            float dy = (heights[yd * W + x] - heights[yu * W + x]) * 3.8f;
            float nx = -dx, ny = dy, nz = 1.0f;
            float len = sqrtf(nx * nx + ny * ny + nz * nz);
            float shade, rel;
            nx /= len; ny /= len; nz /= len;
            shade = nx * -0.42f + ny * 0.45f + nz * 0.79f;
            if (shade < 0.35f) shade = 0.35f;
            rel = 0.78f + shade * 0.28f;
            cols[(y * W + x) * 3 + 0] *= rel;
            cols[(y * W + x) * 3 + 1] *= rel;
            cols[(y * W + x) * 3 + 2] *= rel;
            clamp3(&cols[(y * W + x) * 3 + 0], &cols[(y * W + x) * 3 + 1], &cols[(y * W + x) * 3 + 2]);
            {
                u32 r8 = (u32)(cols[(y * W + x) * 3 + 0] * 255.0f);
                u32 g8 = (u32)(cols[(y * W + x) * 3 + 1] * 255.0f);
                u32 b8 = (u32)(cols[(y * W + x) * 3 + 2] * 255.0f);
                if (r8 > 255) r8 = 255;
                if (g8 > 255) g8 = 255;
                if (b8 > 255) b8 = 255;
                pixels[y * W + x] = 0xff000000u | (r8 << 16) | (g8 << 8) | b8;
            }
            normals[(y * W + x) * 4 + 0] = (u8)((nx * 0.5f + 0.5f) * 255.0f);
            normals[(y * W + x) * 4 + 1] = (u8)((ny * 0.5f + 0.5f) * 255.0f);
            normals[(y * W + x) * 4 + 2] = (u8)((nz * 0.5f + 0.5f) * 255.0f);
            normals[(y * W + x) * 4 + 3] = 255;
        }
    }
    memcpy(rsx, pixels, (size_t)W * H * 4);
    g_textures[id].offset = tiny3d_TextureOffset(rsx);
    g_textures[id].width = W;
    g_textures[id].height = H;
    g_textures[id].stride = W * 4;
    g_textures[id].pixels = pixels;
    g_textures[id].normals = normals;
    g_textures[id].rsx_memory = rsx;
    return 1;
}

void assets_proc_sample_normal(int tex_id, float u, float v, float *nx, float *ny, float *nz) {
    const ProcTexture *t;
    float fu, fv;
    int x, y, idx;
    if (tex_id < 0 || tex_id >= PT_COUNT || !g_textures[tex_id].normals) {
        *nx = 0.0f; *ny = 0.0f; *nz = 1.0f; return;
    }
    t = &g_textures[tex_id];
    fu = u - floorf(u);
    fv = v - floorf(v);
    x = (int)(fu * (float)t->width);
    y = (int)(fv * (float)t->height);
    if (x >= (int)t->width) x = (int)t->width - 1;
    if (y >= (int)t->height) y = (int)t->height - 1;
    idx = (y * (int)t->width + x) * 4;
    *nx = ((float)t->normals[idx] / 255.0f) * 2.0f - 1.0f;
    *ny = ((float)t->normals[idx + 1] / 255.0f) * 2.0f - 1.0f;
    *nz = ((float)t->normals[idx + 2] / 255.0f) * 2.0f - 1.0f;
}

const ProcTexture *assets_proc_texture(int tex_id) {
    if (tex_id < 0 || tex_id >= PT_COUNT) tex_id = PT_STONE;
    return &g_textures[tex_id];
}

void assets_proc_bind_texture(int tex_id) {
    const ProcTexture *t = assets_proc_texture(tex_id);
    tiny3d_SetTextureWrap(0, t->offset, t->width, t->height, t->stride,
                          TINY3D_TEX_FORMAT_A8R8G8B8,
                          TEXTWRAP_REPEAT, TEXTWRAP_REPEAT, TEXTURE_LINEAR);
}

typedef struct {
    ProcVertex *v;
    int n, cap;
} MeshBuf;

static void mb_push(MeshBuf *b, float x, float y, float z, float nx, float ny, float nz,
                    float u, float v, int tex, float r, float g, float bl) {
    ProcVertex *p;
    float len;
    if (b->n == b->cap) {
        b->cap = b->cap ? b->cap * 2 : 512;
        b->v = (ProcVertex *)realloc(b->v, (size_t)b->cap * sizeof(ProcVertex));
        if (!b->v) exit(1);
    }
    len = sqrtf(nx * nx + ny * ny + nz * nz);
    if (len < 0.0001f) { nx = 0.0f; ny = 1.0f; nz = 0.0f; len = 1.0f; }
    p = &b->v[b->n++];
    p->x = x; p->y = y; p->z = z;
    p->nx = nx / len; p->ny = ny / len; p->nz = nz / len;
    p->u = u; p->v = v; p->tex = (u16)tex; p->reserved = 0;
    p->r = r; p->g = g; p->b = bl;
}

static void mb_tri(MeshBuf *b,
                   float ax, float ay, float az, float bx, float by, float bz, float cx, float cy, float cz,
                   float nx, float ny, float nz, int tex, float r, float g, float bl) {
    mb_push(b, ax, ay, az, nx, ny, nz, 0.0f, 0.0f, tex, r, g, bl);
    mb_push(b, bx, by, bz, nx, ny, nz, 1.0f, 0.0f, tex, r, g, bl);
    mb_push(b, cx, cy, cz, nx, ny, nz, 0.5f, 1.0f, tex, r, g, bl);
}

static void mb_quad(MeshBuf *b,
                    float x0, float y0, float z0, float x1, float y1, float z1,
                    float x2, float y2, float z2, float x3, float y3, float z3,
                    float nx, float ny, float nz, int tex, float r, float g, float bl,
                    float u_scale, float v_scale) {
    mb_push(b, x0, y0, z0, nx, ny, nz, 0.0f, v_scale, tex, r, g, bl);
    mb_push(b, x1, y1, z1, nx, ny, nz, u_scale, v_scale, tex, r, g, bl);
    mb_push(b, x2, y2, z2, nx, ny, nz, u_scale, 0.0f, tex, r, g, bl);
    mb_push(b, x0, y0, z0, nx, ny, nz, 0.0f, v_scale, tex, r, g, bl);
    mb_push(b, x2, y2, z2, nx, ny, nz, u_scale, 0.0f, tex, r, g, bl);
    mb_push(b, x3, y3, z3, nx, ny, nz, 0.0f, 0.0f, tex, r, g, bl);
}

static void mb_box(MeshBuf *b, float cx, float cy, float cz, float sx, float sy, float sz,
                   int tex, float r, float g, float bl, float uv) {
    float x0 = cx - sx * 0.5f, x1 = cx + sx * 0.5f;
    float y0 = cy - sy * 0.5f, y1 = cy + sy * 0.5f;
    float z0 = cz - sz * 0.5f, z1 = cz + sz * 0.5f;
    float us = sx * uv, vs = sy * uv, ds = sz * uv;
    mb_quad(b, x0, y0, z1, x1, y0, z1, x1, y1, z1, x0, y1, z1, 0, 0, 1, tex, r, g, bl, us, vs);
    mb_quad(b, x1, y0, z0, x0, y0, z0, x0, y1, z0, x1, y1, z0, 0, 0, -1, tex, r, g, bl, us, vs);
    mb_quad(b, x1, y0, z1, x1, y0, z0, x1, y1, z0, x1, y1, z1, 1, 0, 0, tex, r, g, bl, ds, vs);
    mb_quad(b, x0, y0, z0, x0, y0, z1, x0, y1, z1, x0, y1, z0, -1, 0, 0, tex, r, g, bl, ds, vs);
    mb_quad(b, x0, y1, z1, x1, y1, z1, x1, y1, z0, x0, y1, z0, 0, 1, 0, tex, r, g, bl, us, ds);
    mb_quad(b, x0, y0, z0, x1, y0, z0, x1, y0, z1, x0, y0, z1, 0, -1, 0, tex, r, g, bl, us, ds);
}

static void mb_cyl(MeshBuf *b, float cx, float y0, float y1, float cz, float r0, float r1,
                   int seg, int tex, float r, float g, float bl) {
    int i;
    for (i = 0; i < seg; ++i) {
        float a0 = (float)i / (float)seg * PAI * 2.0f;
        float a1 = (float)(i + 1) / (float)seg * PAI * 2.0f;
        float c0 = cosf(a0), s0 = sinf(a0), c1 = cosf(a1), s1 = sinf(a1);
        float u0 = (float)i / (float)seg, u1 = (float)(i + 1) / (float)seg;
        mb_push(b, cx + c0 * r0, y0, cz + s0 * r0, c0, 0, s0, u0, 1, tex, r, g, bl);
        mb_push(b, cx + c1 * r0, y0, cz + s1 * r0, c1, 0, s1, u1, 1, tex, r, g, bl);
        mb_push(b, cx + c1 * r1, y1, cz + s1 * r1, c1, 0, s1, u1, 0, tex, r, g, bl);
        mb_push(b, cx + c0 * r0, y0, cz + s0 * r0, c0, 0, s0, u0, 1, tex, r, g, bl);
        mb_push(b, cx + c1 * r1, y1, cz + s1 * r1, c1, 0, s1, u1, 0, tex, r, g, bl);
        mb_push(b, cx + c0 * r1, y1, cz + s0 * r1, c0, 0, s0, u0, 0, tex, r, g, bl);
        if (r1 > 0.0005f) mb_tri(b, cx, y1, cz, cx + c1 * r1, y1, cz + s1 * r1, cx + c0 * r1, y1, cz + s0 * r1, 0, 1, 0, tex, r, g, bl);
        if (r0 > 0.0005f) mb_tri(b, cx, y0, cz, cx + c0 * r0, y0, cz + s0 * r0, cx + c1 * r0, y0, cz + s1 * r0, 0, -1, 0, tex, r, g, bl);
    }
}

static void mb_sphere(MeshBuf *b, float cx, float cy, float cz, float rx, float ry, float rz,
                      int rings, int seg, int tex, float r, float g, float bl, float rough) {
    int i, j;
    for (i = 0; i < rings; ++i) {
        float v0 = (float)i / (float)rings, v1 = (float)(i + 1) / (float)rings;
        float p0 = (v0 - 0.5f) * PAI, p1 = (v1 - 0.5f) * PAI;
        for (j = 0; j < seg; ++j) {
            float u0 = (float)j / (float)seg, u1 = (float)(j + 1) / (float)seg;
            float a0 = u0 * PAI * 2.0f, a1 = u1 * PAI * 2.0f;
            float c0 = cosf(p0), c1 = cosf(p1), s0 = sinf(p0), s1 = sinf(p1);
            float j0 = 1.0f + rough * (hash2i(i, j, 700) - 0.5f);
            float j1 = 1.0f + rough * (hash2i(i, j + 1, 700) - 0.5f);
            float j2 = 1.0f + rough * (hash2i(i + 1, j + 1, 700) - 0.5f);
            float j3 = 1.0f + rough * (hash2i(i + 1, j, 700) - 0.5f);
            float x00 = cosf(a0) * c0, z00 = sinf(a0) * c0, y00 = s0;
            float x10 = cosf(a1) * c0, z10 = sinf(a1) * c0, y10 = s0;
            float x11 = cosf(a1) * c1, z11 = sinf(a1) * c1, y11 = s1;
            float x01 = cosf(a0) * c1, z01 = sinf(a0) * c1, y01 = s1;
            mb_push(b, cx + x00 * rx * j0, cy + y00 * ry * j0, cz + z00 * rz * j0, x00, y00, z00, u0, v0, tex, r, g, bl);
            mb_push(b, cx + x10 * rx * j1, cy + y10 * ry * j1, cz + z10 * rz * j1, x10, y10, z10, u1, v0, tex, r, g, bl);
            mb_push(b, cx + x11 * rx * j2, cy + y11 * ry * j2, cz + z11 * rz * j2, x11, y11, z11, u1, v1, tex, r, g, bl);
            mb_push(b, cx + x00 * rx * j0, cy + y00 * ry * j0, cz + z00 * rz * j0, x00, y00, z00, u0, v0, tex, r, g, bl);
            mb_push(b, cx + x11 * rx * j2, cy + y11 * ry * j2, cz + z11 * rz * j2, x11, y11, z11, u1, v1, tex, r, g, bl);
            mb_push(b, cx + x01 * rx * j3, cy + y01 * ry * j3, cz + z01 * rz * j3, x01, y01, z01, u0, v1, tex, r, g, bl);
        }
    }
}

static void mb_spike(MeshBuf *b, float x0, float y0, float z0, float x1, float y1, float z1,
                     float rad, int seg, int tex, float r, float g, float bl) {
    float ax = x1 - x0, ay = y1 - y0, az = z1 - z0;
    float len = sqrtf(ax * ax + ay * ay + az * az);
    float ux, uy, uz, vx, vy, vz;
    int i;
    ax /= len; ay /= len; az /= len;
    if (fabsf(ay) < 0.9f) { ux = 0; uy = 1; uz = 0; } else { ux = 1; uy = 0; uz = 0; }
    vx = ay * uz - az * uy; vy = az * ux - ax * uz; vz = ax * uy - ay * ux;
    len = sqrtf(vx * vx + vy * vy + vz * vz); vx /= len; vy /= len; vz /= len;
    ux = vy * az - vz * ay; uy = vz * ax - vx * az; uz = vx * ay - vy * ax;
    for (i = 0; i < seg; ++i) {
        float a0 = (float)i / (float)seg * PAI * 2.0f, a1 = (float)(i + 1) / (float)seg * PAI * 2.0f;
        float c0 = cosf(a0), s0 = sinf(a0), c1 = cosf(a1), s1 = sinf(a1);
        float n0x = ux * c0 + vx * s0, n0y = uy * c0 + vy * s0, n0z = uz * c0 + vz * s0;
        float n1x = ux * c1 + vx * s1, n1y = uy * c1 + vy * s1, n1z = uz * c1 + vz * s1;
        mb_push(b, x0 + n0x * rad, y0 + n0y * rad, z0 + n0z * rad, n0x, n0y, n0z, 0, 1, tex, r, g, bl);
        mb_push(b, x0 + n1x * rad, y0 + n1y * rad, z0 + n1z * rad, n1x, n1y, n1z, 1, 1, tex, r, g, bl);
        mb_push(b, x1, y1, z1, n1x, n1y, n1z, 1, 0, tex, r, g, bl);
        mb_push(b, x0 + n0x * rad, y0 + n0y * rad, z0 + n0z * rad, n0x, n0y, n0z, 0, 1, tex, r, g, bl);
        mb_push(b, x1, y1, z1, n1x, n1y, n1z, 1, 0, tex, r, g, bl);
        mb_push(b, x1, y1, z1, n0x, n0y, n0z, 0, 0, tex, r, g, bl);
    }
}

static void mb_finish(MeshBuf *b, ProcMesh *out) {
    int counts[PT_COUNT] = {0}, offsets[PT_COUNT] = {0}, cursor[PT_COUNT];
    int i, t;
    ProcVertex *tmp;
    for (i = 0; i < b->n; i += 3) {
        int tex = b->v[i].tex;
        if (tex >= 0 && tex < PT_COUNT) counts[tex]++;
    }
    offsets[0] = 0;
    for (t = 1; t < PT_COUNT; ++t) offsets[t] = offsets[t - 1] + counts[t - 1];
    for (t = 0; t < PT_COUNT; ++t) cursor[t] = offsets[t];
    tmp = (ProcVertex *)malloc((size_t)b->n * sizeof(ProcVertex));
    if (!tmp) exit(1);
    for (i = 0; i < b->n; i += 3) {
        int tex = b->v[i].tex;
        int dst;
        if (tex < 0 || tex >= PT_COUNT) tex = PT_STONE;
        dst = cursor[tex];
        tmp[dst] = b->v[i]; tmp[dst + 1] = b->v[i + 1]; tmp[dst + 2] = b->v[i + 2];
        cursor[tex] += 3;
    }
    out->verts = tmp;
    out->count = b->n;
    free(b->v);
    b->v = NULL; b->n = 0; b->cap = 0;
}

static void mb_box_rz(MeshBuf *b, float cx, float cy, float cz, float sx, float sy, float sz,
                      float angle, int tex, float r, float g, float bl) {
    MeshBuf tmp = {0};
    float c = cosf(angle), s = sinf(angle);
    int i;
    mb_box(&tmp, 0, 0, 0, sx, sy, sz, tex, r, g, bl, 1.0f);
    for (i = 0; i < tmp.n; ++i) {
        float x = tmp.v[i].x, y = tmp.v[i].y, nx = tmp.v[i].nx, ny = tmp.v[i].ny;
        tmp.v[i].x = cx + x * c - y * s;
        tmp.v[i].y = cy + x * s + y * c;
        tmp.v[i].z += cz;
        tmp.v[i].nx = nx * c - ny * s;
        tmp.v[i].ny = nx * s + ny * c;
        mb_push(b, tmp.v[i].x, tmp.v[i].y, tmp.v[i].z, tmp.v[i].nx, tmp.v[i].ny, tmp.v[i].nz,
                tmp.v[i].u, tmp.v[i].v, tmp.v[i].tex, tmp.v[i].r, tmp.v[i].g, tmp.v[i].b);
    }
    free(tmp.v);
}

static void mb_disc_z(MeshBuf *b, float cx, float cy, float cz, float r, float half_t,
                      int seg, int tex, float cr, float cg, float cb) {
    int i;
    for (i = 0; i < seg; ++i) {
        float a0 = (float)i / (float)seg * PAI * 2.0f;
        float a1 = (float)(i + 1) / (float)seg * PAI * 2.0f;
        float c0 = cosf(a0), s0 = sinf(a0), c1 = cosf(a1), s1 = sinf(a1);
        float z0 = cz + half_t, z1 = cz - half_t;
        mb_push(b, cx + c0 * r, cy + s0 * r, z0, c0, s0, 0, i / (float)seg, 1, tex, cr, cg, cb);
        mb_push(b, cx + c1 * r, cy + s1 * r, z0, c1, s1, 0, (i + 1) / (float)seg, 1, tex, cr, cg, cb);
        mb_push(b, cx + c1 * r, cy + s1 * r, z1, c1, s1, 0, (i + 1) / (float)seg, 0, tex, cr, cg, cb);
        mb_push(b, cx + c0 * r, cy + s0 * r, z0, c0, s0, 0, i / (float)seg, 1, tex, cr, cg, cb);
        mb_push(b, cx + c1 * r, cy + s1 * r, z1, c1, s1, 0, (i + 1) / (float)seg, 0, tex, cr, cg, cb);
        mb_push(b, cx + c0 * r, cy + s0 * r, z1, c0, s0, 0, i / (float)seg, 0, tex, cr, cg, cb);
        mb_tri(b, cx, cy, z0, cx + c0 * r, cy + s0 * r, z0, cx + c1 * r, cy + s1 * r, z0, 0, 0, 1, tex, cr, cg, cb);
        mb_tri(b, cx, cy, z1, cx + c1 * r, cy + s1 * r, z1, cx + c0 * r, cy + s0 * r, z1, 0, 0, -1, tex, cr, cg, cb);
    }
}

static void build_all_meshes(void) {
    MeshBuf b;
    int i, j;

    memset(&b, 0, sizeof(b));
    mb_box(&b, 0, 0, 0, 1, 1, 1, PT_STONE, 0.92f, 0.92f, 0.92f, 1.0f);
    mb_finish(&b, &g_meshes[PM_BOX]);

    memset(&b, 0, sizeof(b));
    mb_box(&b, 0, 0, 0, 0.62f, 0.66f, 0.34f, PT_LEATHER, 0.95f, 0.9f, 0.88f, 1.6f);
    mb_box(&b, 0, 0.0f, 0.176f, 0.045f, 0.58f, 0.018f, PT_GUNMETAL, 0.45f, 0.45f, 0.45f, 2.0f);
    mb_box(&b, -0.19f, 0.08f, 0.18f, 0.18f, 0.16f, 0.035f, PT_LEATHER, 0.78f, 0.74f, 0.72f, 2.0f);
    mb_box(&b, 0.19f, 0.08f, 0.18f, 0.18f, 0.16f, 0.035f, PT_LEATHER, 0.78f, 0.74f, 0.72f, 2.0f);
    mb_box(&b, -0.18f, 0.21f, 0.19f, 0.09f, 0.11f, 0.02f, PT_BRASS, 0.95f, 0.88f, 0.7f, 2.0f);
    mb_box(&b, 0, 0.31f, 0.03f, 0.28f, 0.09f, 0.31f, PT_CLOTH, 0.55f, 0.62f, 0.66f, 2.0f);
    mb_box(&b, -0.13f, 0.33f, 0.17f, 0.14f, 0.12f, 0.04f, PT_LEATHER, 0.72f, 0.68f, 0.66f, 2.0f);
    mb_box(&b, 0.13f, 0.33f, 0.17f, 0.14f, 0.12f, 0.04f, PT_LEATHER, 0.72f, 0.68f, 0.66f, 2.0f);
    mb_box(&b, -0.35f, 0.23f, 0, 0.14f, 0.18f, 0.36f, PT_LEATHER, 0.86f, 0.82f, 0.8f, 2.0f);
    mb_box(&b, 0.35f, 0.23f, 0, 0.14f, 0.18f, 0.36f, PT_LEATHER, 0.86f, 0.82f, 0.8f, 2.0f);
    mb_box(&b, 0, -0.29f, 0, 0.64f, 0.08f, 0.36f, PT_CLOTH, 0.28f, 0.26f, 0.25f, 2.0f);
    mb_box(&b, 0, -0.29f, 0.19f, 0.11f, 0.07f, 0.03f, PT_BRASS, 0.8f, 0.75f, 0.6f, 2.0f);
    mb_box(&b, 0.25f, -0.34f, 0.14f, 0.13f, 0.2f, 0.1f, PT_LEATHER, 0.5f, 0.46f, 0.44f, 2.0f);
    mb_finish(&b, &g_meshes[PM_HERO_TORSO]);

    memset(&b, 0, sizeof(b));
    mb_cyl(&b, 0, -0.07f, 0.05f, 0, 0.075f, 0.075f, 12, PT_SKIN, 0.95f, 0.9f, 0.88f);
    mb_sphere(&b, 0, 0.16f, 0, 0.155f, 0.19f, 0.16f, 14, 18, PT_SKIN, 1.0f, 0.97f, 0.95f, 0.03f);
    mb_box(&b, 0, 0.14f, 0.162f, 0.035f, 0.065f, 0.04f, PT_SKIN, 0.98f, 0.92f, 0.9f, 2.0f);
    mb_sphere(&b, -0.153f, 0.16f, 0, 0.028f, 0.045f, 0.03f, 8, 10, PT_SKIN, 0.95f, 0.9f, 0.88f, 0);
    mb_sphere(&b, 0.153f, 0.16f, 0, 0.028f, 0.045f, 0.03f, 8, 10, PT_SKIN, 0.95f, 0.9f, 0.88f, 0);
    mb_sphere(&b, 0, 0.245f, -0.028f, 0.163f, 0.125f, 0.16f, 10, 18, PT_CLOTH, 0.32f, 0.25f, 0.19f, 0.06f);
    mb_box(&b, -0.058f, 0.19f, 0.151f, 0.034f, 0.016f, 0.015f, PT_CLOTH, 0.22f, 0.2f, 0.18f, 2);
    mb_box(&b, 0.058f, 0.19f, 0.151f, 0.034f, 0.016f, 0.015f, PT_CLOTH, 0.22f, 0.2f, 0.18f, 2);
    mb_finish(&b, &g_meshes[PM_HERO_HEAD]);

    memset(&b, 0, sizeof(b));
    mb_cyl(&b, 0, -1.0f, 0.0f, 0, 0.44f, 0.5f, 12, PT_CLOTH, 0.95f, 0.95f, 0.98f);
    mb_sphere(&b, 0, -0.02f, 0, 0.49f, 0.12f, 0.49f, 6, 12, PT_CLOTH, 0.95f, 0.95f, 0.98f, 0);
    mb_finish(&b, &g_meshes[PM_LIMB]);

    memset(&b, 0, sizeof(b));
    mb_sphere(&b, 0, 0.05f, -0.015f, 0.175f, 0.15f, 0.175f, 10, 16, PT_CLOTH, 0.3f, 0.24f, 0.18f, 0.05f);
    mb_box(&b, 0, -0.01f, 0.08f, 0.34f, 0.08f, 0.16f, PT_CLOTH, 0.28f, 0.22f, 0.17f, 2);
    mb_finish(&b, &g_meshes[PM_HAIR]);

    memset(&b, 0, sizeof(b));
    mb_box(&b, 0, 0, 0, 0.64f, 0.68f, 0.35f, PT_CLOTH, 0.55f, 0.64f, 0.67f, 1.5f);
    mb_box(&b, -0.12f, 0.12f, 0.182f, 0.16f, 0.2f, 0.025f, PT_FLESH, 0.55f, 0.3f, 0.28f, 2.5f);
    mb_box(&b, 0.19f, -0.06f, 0.182f, 0.14f, 0.17f, 0.028f, PT_FLESH, 0.42f, 0.18f, 0.18f, 2.5f);
    mb_sphere(&b, 0.03f, -0.02f, 0.18f, 0.11f, 0.12f, 0.055f, 8, 12, PT_FLESH, 0.55f, 0.25f, 0.22f, 0.2f);
    mb_box(&b, 0, -0.29f, 0, 0.66f, 0.07f, 0.37f, PT_LEATHER, 0.42f, 0.4f, 0.38f, 2);
    mb_box(&b, -0.18f, 0.2f, 0.185f, 0.1f, 0.09f, 0.02f, PT_BRASS, 0.55f, 0.53f, 0.4f, 2);
    mb_box(&b, 0.34f, 0.23f, 0, 0.13f, 0.19f, 0.35f, PT_CLOTH, 0.5f, 0.58f, 0.6f, 2);
    mb_box(&b, -0.34f, 0.21f, 0, 0.13f, 0.19f, 0.35f, PT_CLOTH, 0.5f, 0.58f, 0.6f, 2);
    mb_finish(&b, &g_meshes[PM_ZOMBIE_TORSO]);

    memset(&b, 0, sizeof(b));
    mb_sphere(&b, 0, 0.17f, 0, 0.155f, 0.19f, 0.16f, 12, 16, PT_FLESH, 0.78f, 0.72f, 0.68f, 0.18f);
    mb_box(&b, 0, 0.035f, 0.105f, 0.15f, 0.08f, 0.11f, PT_FLESH, 0.7f, 0.56f, 0.52f, 2);
    mb_box(&b, 0, 0.068f, 0.154f, 0.11f, 0.045f, 0.02f, PT_CLOTH, 0.15f, 0.08f, 0.08f, 2);
    mb_sphere(&b, -0.057f, 0.19f, 0.143f, 0.026f, 0.023f, 0.018f, 6, 8, PT_BRASS, 1.2f, 1.1f, 0.85f, 0);
    mb_sphere(&b, 0.057f, 0.19f, 0.143f, 0.026f, 0.023f, 0.018f, 6, 8, PT_BRASS, 1.1f, 1.0f, 0.8f, 0);
    mb_box(&b, -0.06f, 0.215f, 0.148f, 0.07f, 0.02f, 0.02f, PT_FLESH, 0.45f, 0.28f, 0.25f, 2);
    mb_box(&b, 0.06f, 0.215f, 0.148f, 0.07f, 0.02f, 0.02f, PT_FLESH, 0.45f, 0.28f, 0.25f, 2);
    mb_finish(&b, &g_meshes[PM_ZOMBIE_HEAD]);

    memset(&b, 0, sizeof(b));
    mb_sphere(&b, 0, 0.02f, 0, 0.5f, 0.48f, 0.32f, 12, 18, PT_FLESH, 0.72f, 0.52f, 0.48f, 0.16f);
    mb_box(&b, 0, -0.26f, 0, 0.92f, 0.34f, 0.5f, PT_CLOTH, 0.25f, 0.29f, 0.3f, 1.4f);
    mb_sphere(&b, -0.45f, 0.26f, -0.02f, 0.28f, 0.24f, 0.28f, 10, 14, PT_FLESH, 0.85f, 0.45f, 0.4f, 0.2f);
    mb_sphere(&b, 0.46f, 0.2f, 0, 0.25f, 0.23f, 0.25f, 10, 14, PT_FLESH, 0.78f, 0.4f, 0.36f, 0.2f);
    mb_spike(&b, -0.46f, 0.4f, 0, -0.65f, 0.88f, -0.06f, 0.085f, 8, PT_BRASS, 0.78f, 0.74f, 0.62f);
    mb_spike(&b, -0.32f, 0.42f, -0.12f, -0.38f, 0.78f, -0.32f, 0.065f, 8, PT_BRASS, 0.72f, 0.68f, 0.56f);
    mb_spike(&b, 0.45f, 0.38f, 0.05f, 0.58f, 0.72f, 0.12f, 0.065f, 8, PT_BRASS, 0.7f, 0.65f, 0.55f);
    for (i = 0; i < 7; ++i) {
        float a = (float)i * 0.9f;
        mb_sphere(&b, cosf(a) * 0.28f, 0.12f + sinf(a * 1.3f) * 0.2f, 0.28f, 0.07f, 0.07f, 0.06f,
                  8, 10, PT_FLESH, 1.15f, 0.4f, 0.35f, 0.12f);
    }
    mb_finish(&b, &g_meshes[PM_BOSS_TORSO]);

    memset(&b, 0, sizeof(b));
    mb_box(&b, 0, 0.06f, 0.11f, 0.065f, 0.075f, 0.42f, PT_GUNMETAL, 1.0f, 1.0f, 1.0f, 4.0f);
    mb_box(&b, 0, 0.012f, 0.1f, 0.058f, 0.035f, 0.36f, PT_GUNMETAL, 0.75f, 0.8f, 0.85f, 4.0f);
    mb_box_rz(&b, 0, -0.095f, -0.03f, 0.056f, 0.22f, 0.082f, -0.2f, PT_CLOTH, 0.38f, 0.36f, 0.34f);
    mb_box(&b, 0, -0.06f, 0.035f, 0.045f, 0.07f, 0.02f, PT_GUNMETAL, 0.8f, 0.8f, 0.8f, 4);
    mb_box(&b, 0, -0.09f, 0.025f, 0.045f, 0.018f, 0.08f, PT_GUNMETAL, 0.8f, 0.8f, 0.8f, 4);
    mb_box(&b, 0, 0.105f, -0.075f, 0.045f, 0.018f, 0.025f, PT_GUNMETAL, 0.5f, 0.55f, 0.55f, 4);
    mb_box(&b, 0, 0.102f, 0.3f, 0.018f, 0.018f, 0.02f, PT_BRASS, 1.0f, 0.9f, 0.6f, 4);
    mb_box(&b, 0, -0.02f, 0.2f, 0.045f, 0.032f, 0.11f, PT_GUNMETAL, 0.45f, 0.5f, 0.52f, 4);
    mb_box(&b, 0, -0.012f, 0.258f, 0.018f, 0.012f, 0.012f, PT_BRASS, 1.2f, 0.35f, 0.3f, 4);
    mb_finish(&b, &g_meshes[PM_HANDGUN]);

    memset(&b, 0, sizeof(b));
    mb_box(&b, 0, 0.02f, 0.08f, 0.085f, 0.11f, 0.34f, PT_GUNMETAL, 0.95f, 0.97f, 1.0f, 4);
    mb_spike(&b, 0, -0.03f, 0.2f, 0, -0.03f, 0.72f, 0.022f, 10, PT_GUNMETAL, 0.9f, 0.95f, 1.0f);
    mb_spike(&b, 0, 0.04f, 0.2f, 0, 0.04f, 0.76f, 0.019f, 10, PT_GUNMETAL, 1.0f, 1.05f, 1.1f);
    mb_box(&b, 0, -0.03f, 0.48f, 0.075f, 0.07f, 0.28f, PT_DARK_WOOD, 0.75f, 0.68f, 0.62f, 3);
    mb_box(&b, 0, -0.035f, -0.25f, 0.075f, 0.14f, 0.34f, PT_DARK_WOOD, 0.72f, 0.65f, 0.58f, 3);
    mb_box(&b, 0, -0.11f, -0.04f, 0.05f, 0.16f, 0.075f, PT_DARK_WOOD, 0.65f, 0.6f, 0.55f, 3);
    mb_box(&b, 0, 0.082f, 0.76f, 0.014f, 0.025f, 0.02f, PT_BRASS, 1, 0.85f, 0.5f, 4);
    mb_finish(&b, &g_meshes[PM_SHOTGUN]);

    memset(&b, 0, sizeof(b));
    mb_box(&b, 0, 0, 0, 0.035f, 0.042f, 0.2f, PT_LEATHER, 0.65f, 0.62f, 0.6f, 6);
    mb_box(&b, 0, 0, 0.11f, 0.11f, 0.02f, 0.025f, PT_GUNMETAL, 0.9f, 0.9f, 0.9f, 6);
    mb_tri(&b, -0.024f, 0, 0.12f, 0.024f, 0, 0.12f, 0.018f, 0, 0.42f, 0, 1, 0, PT_GUNMETAL, 1.1f, 1.12f, 1.15f);
    mb_tri(&b, -0.024f, 0, 0.12f, 0.018f, 0, 0.42f, -0.018f, 0, 0.32f, 0, 1, 0, PT_GUNMETAL, 1.05f, 1.08f, 1.1f);
    mb_quad(&b, -0.022f, 0.012f, 0.12f, 0.022f, 0.012f, 0.12f, 0.014f, 0.008f, 0.4f, 0, 0.008f, 0.43f,
            0, 1, 0.15f, PT_GUNMETAL, 1.15f, 1.17f, 1.2f, 1, 1);
    mb_quad(&b, 0.022f, -0.012f, 0.12f, -0.022f, -0.012f, 0.12f, -0.014f, -0.008f, 0.4f, 0, -0.008f, 0.43f,
            0, -1, 0.15f, PT_GUNMETAL, 0.95f, 0.97f, 1.0f, 1, 1);
    mb_finish(&b, &g_meshes[PM_KNIFE]);

    memset(&b, 0, sizeof(b));
    mb_spike(&b, 0, 0, 0.0f, 0, 0, 0.46f, 0.12f, 10, PT_BRASS, 1.4f, 1.15f, 0.55f);
    mb_spike(&b, -0.09f, 0, 0.03f, 0.12f, 0, 0.26f, 0.06f, 6, PT_BRASS, 1.3f, 0.85f, 0.35f);
    mb_spike(&b, 0.09f, 0, 0.03f, -0.12f, 0, 0.26f, 0.06f, 6, PT_BRASS, 1.3f, 0.85f, 0.35f);
    mb_sphere(&b, 0, 0, 0.03f, 0.085f, 0.085f, 0.09f, 8, 10, PT_BRASS, 1.5f, 1.4f, 1.0f, 0);
    mb_finish(&b, &g_meshes[PM_MUZZLE_FLASH]);

    memset(&b, 0, sizeof(b));
    mb_box(&b, 0.5f, 0.5f, 0, 1.0f, 1.0f, 0.16f, PT_DARK_WOOD, 0.88f, 0.82f, 0.78f, 1.4f);
    mb_box(&b, 0.5f, 0.73f, 0.085f, 0.68f, 0.32f, 0.02f, PT_DARK_WOOD, 0.7f, 0.64f, 0.6f, 2);
    mb_box(&b, 0.5f, 0.28f, 0.085f, 0.68f, 0.3f, 0.02f, PT_DARK_WOOD, 0.7f, 0.64f, 0.6f, 2);
    mb_box(&b, 0.5f, 0.73f, -0.085f, 0.68f, 0.32f, 0.02f, PT_DARK_WOOD, 0.7f, 0.64f, 0.6f, 2);
    mb_box(&b, 0.5f, 0.28f, -0.085f, 0.68f, 0.3f, 0.02f, PT_DARK_WOOD, 0.7f, 0.64f, 0.6f, 2);
    mb_box(&b, 0.5f, 0.51f, 0.088f, 0.86f, 0.055f, 0.012f, PT_BRASS, 0.65f, 0.58f, 0.45f, 3);
    mb_box(&b, 0.84f, 0.49f, 0.115f, 0.06f, 0.16f, 0.03f, PT_BRASS, 0.85f, 0.78f, 0.6f, 4);
    mb_box(&b, 0.8f, 0.5f, 0.14f, 0.16f, 0.04f, 0.04f, PT_BRASS, 0.9f, 0.82f, 0.65f, 4);
    mb_box(&b, 0.84f, 0.49f, -0.115f, 0.06f, 0.16f, 0.03f, PT_BRASS, 0.85f, 0.78f, 0.6f, 4);
    mb_box(&b, 0.8f, 0.5f, -0.14f, 0.16f, 0.04f, 0.04f, PT_BRASS, 0.9f, 0.82f, 0.65f, 4);
    mb_finish(&b, &g_meshes[PM_DOOR]);

    memset(&b, 0, sizeof(b));
    mb_box(&b, 0, 0.55f, 0, 1.9f, 1.1f, 1.9f, PT_STONE, 0.75f, 0.77f, 0.76f, 0.7f);
    mb_box(&b, 0, 1.14f, 0, 2.05f, 0.1f, 2.05f, PT_STONE, 0.85f, 0.86f, 0.84f, 0.7f);
    mb_cyl(&b, 0, 1.2f, 2.15f, 0, 0.42f, 0.3f, 14, PT_STONE, 0.78f, 0.8f, 0.78f);
    mb_box(&b, 0, 2.48f, 0, 0.66f, 0.82f, 0.44f, PT_STONE, 0.76f, 0.78f, 0.76f, 1.0f);
    mb_sphere(&b, 0, 3.08f, 0.02f, 0.22f, 0.27f, 0.22f, 12, 16, PT_STONE, 0.82f, 0.82f, 0.8f, 0.04f);
    mb_box(&b, 0, 3.34f, -0.02f, 0.42f, 0.09f, 0.4f, PT_STONE, 0.68f, 0.7f, 0.68f, 1.0f);
    mb_spike(&b, -0.34f, 2.75f, 0, -0.56f, 2.25f, 0.3f, 0.11f, 10, PT_STONE, 0.75f, 0.76f, 0.74f);
    mb_spike(&b, 0.34f, 2.75f, 0, 0.58f, 3.15f, 0.34f, 0.11f, 10, PT_STONE, 0.75f, 0.76f, 0.74f);
    mb_disc_z(&b, 0.62f, 3.24f, 0.38f, 0.24f, 0.035f, 20, PT_BRASS, 0.92f, 0.82f, 0.52f);
    for (i = 0; i < 8; ++i) {
        float a = (float)i * PAI * 0.25f;
        mb_spike(&b, 0.62f + cosf(a) * 0.06f, 3.24f + sinf(a) * 0.06f, 0.42f,
                 0.62f + cosf(a) * 0.2f, 3.24f + sinf(a) * 0.2f, 0.42f, 0.016f, 5, PT_BRASS, 1, 0.9f, 0.55f);
    }
    mb_finish(&b, &g_meshes[PM_STATUE]);

    memset(&b, 0, sizeof(b));
    mb_box(&b, 0, 0.8f, 0, 1.7f, 0.09f, 0.95f, PT_DARK_WOOD, 0.85f, 0.8f, 0.76f, 1.2f);
    mb_box(&b, -0.72f, 0.4f, -0.38f, 0.09f, 0.8f, 0.09f, PT_DARK_WOOD, 0.72f, 0.68f, 0.65f, 2);
    mb_box(&b, 0.72f, 0.4f, -0.38f, 0.09f, 0.8f, 0.09f, PT_DARK_WOOD, 0.72f, 0.68f, 0.65f, 2);
    mb_box(&b, -0.72f, 0.4f, 0.38f, 0.09f, 0.8f, 0.09f, PT_DARK_WOOD, 0.72f, 0.68f, 0.65f, 2);
    mb_box(&b, 0.72f, 0.4f, 0.38f, 0.09f, 0.8f, 0.09f, PT_DARK_WOOD, 0.72f, 0.68f, 0.65f, 2);
    mb_box(&b, 0.55f, 0.5f, 0, 0.32f, 0.58f, 0.8f, PT_DARK_WOOD, 0.65f, 0.62f, 0.58f, 1.5f);
    mb_box(&b, 0, 0.93f, -0.03f, 0.72f, 0.16f, 0.48f, PT_GUNMETAL, 0.7f, 0.72f, 0.74f, 2.5f);
    mb_box(&b, 0, 1.06f, -0.12f, 0.82f, 0.14f, 0.2f, PT_GUNMETAL, 0.55f, 0.58f, 0.62f, 2.5f);
    mb_spike(&b, -0.47f, 1.12f, -0.14f, 0.47f, 1.12f, -0.14f, 0.055f, 12, PT_CLOTH, 0.35f, 0.35f, 0.36f);
    mb_box_rz(&b, 0, 1.31f, -0.2f, 0.48f, 0.38f, 0.012f, -0.24f, PT_STONE, 1.08f, 1.05f, 0.96f);
    for (i = 0; i < 3; ++i) {
        for (j = 0; j < 9; ++j) {
            mb_box(&b, -0.28f + (float)j * 0.07f, 1.025f, 0.08f + (float)i * 0.065f,
                   0.046f, 0.025f, 0.044f, PT_BRASS, 0.85f, 0.82f, 0.72f, 4);
        }
    }
    mb_finish(&b, &g_meshes[PM_TYPEWRITER]);

    memset(&b, 0, sizeof(b));
    mb_box(&b, -0.95f, 1.15f, 0, 0.08f, 2.3f, 0.65f, PT_RUST_METAL, 0.72f, 0.75f, 0.76f, 1.2f);
    mb_box(&b, 0.95f, 1.15f, 0, 0.08f, 2.3f, 0.65f, PT_RUST_METAL, 0.72f, 0.75f, 0.76f, 1.2f);
    for (i = 0; i < 5; ++i) {
        float y = 0.18f + (float)i * 0.52f;
        mb_box(&b, 0, y, 0, 2.0f, 0.05f, 0.66f, PT_RUST_METAL, 0.78f, 0.8f, 0.8f, 1.2f);
        if (i < 4) {
            for (j = 0; j < 3; ++j) {
                float bx = -0.58f + (float)j * 0.58f + (hash2i(i, j, 81) - 0.5f) * 0.12f;
                if ((i + j) & 1) {
                    mb_box(&b, bx, y + 0.18f, 0.02f, 0.38f, 0.31f, 0.48f, PT_DARK_WOOD, 0.62f, 0.58f, 0.5f, 1.5f);
                } else {
                    mb_cyl(&b, bx, y + 0.03f, y + 0.36f, 0, 0.1f, 0.1f, 10, PT_CLOTH, 0.65f, 0.85f, 0.78f);
                }
            }
        }
    }
    mb_finish(&b, &g_meshes[PM_SHELF]);

    memset(&b, 0, sizeof(b));
    mb_box(&b, 0, 0.88f, 0, 2.3f, 0.08f, 1.05f, PT_GUNMETAL, 1.05f, 1.1f, 1.12f, 1.2f);
    mb_box(&b, -0.98f, 0.43f, -0.42f, 0.07f, 0.86f, 0.07f, PT_GUNMETAL, 0.9f, 0.92f, 0.95f, 2);
    mb_box(&b, 0.98f, 0.43f, -0.42f, 0.07f, 0.86f, 0.07f, PT_GUNMETAL, 0.9f, 0.92f, 0.95f, 2);
    mb_box(&b, -0.98f, 0.43f, 0.42f, 0.07f, 0.86f, 0.07f, PT_GUNMETAL, 0.9f, 0.92f, 0.95f, 2);
    mb_box(&b, 0.98f, 0.43f, 0.42f, 0.07f, 0.86f, 0.07f, PT_GUNMETAL, 0.9f, 0.92f, 0.95f, 2);
    mb_box(&b, -0.55f, 1.2f, -0.2f, 0.62f, 0.46f, 0.42f, PT_PLASTER, 0.62f, 0.68f, 0.68f, 2);
    mb_box(&b, -0.55f, 1.2f, 0.015f, 0.52f, 0.35f, 0.015f, PT_CLOTH, 0.45f, 1.15f, 1.05f, 2);
    for (i = 0; i < 4; ++i) {
        float cx = 0.2f + (float)i * 0.23f;
        mb_cyl(&b, cx, 0.92f, 1.28f, -0.05f, 0.07f, 0.07f, 12, PT_CLOTH, 0.65f + i * 0.05f, 1.15f, 0.85f);
        mb_cyl(&b, cx, 1.28f, 1.33f, -0.05f, 0.075f, 0.075f, 10, PT_BRASS, 0.9f, 0.88f, 0.7f);
    }
    mb_box(&b, 0.3f, 0.94f, 0.32f, 0.48f, 0.03f, 0.24f, PT_STONE, 1.1f, 1.08f, 1.0f, 2);
    mb_finish(&b, &g_meshes[PM_LAB_TABLE]);

    memset(&b, 0, sizeof(b));
    mb_box(&b, 0, 0.12f, 0, 0.28f, 0.24f, 0.28f, PT_RUST_METAL, 0.5f, 0.52f, 0.54f, 2);
    mb_cyl(&b, 0, 0.24f, 0.72f, 0, 0.035f, 0.035f, 8, PT_RUST_METAL, 0.65f, 0.66f, 0.68f);
    mb_cyl(&b, 0, 0.72f, 0.8f, 0, 0.38f, 0.2f, 16, PT_RUST_METAL, 0.8f, 0.8f, 0.78f);
    mb_sphere(&b, 0, 0.69f, 0, 0.23f, 0.08f, 0.23f, 6, 14, PT_BRASS, 1.35f, 1.12f, 0.72f, 0);
    mb_finish(&b, &g_meshes[PM_LAMP]);

    memset(&b, 0, sizeof(b));
    mb_box(&b, 0, 1.2f, 0, 1.85f, 2.15f, 0.12f, PT_RUST_METAL, 0.6f, 0.62f, 0.62f, 1.2f);
    mb_box(&b, 0, 1.2f, 0.07f, 1.58f, 1.88f, 0.04f, PT_CLOTH, 0.28f, 0.4f, 0.44f, 1.2f);
    mb_box(&b, 0, 1.2f, 0.095f, 0.05f, 1.85f, 0.03f, PT_RUST_METAL, 0.45f, 0.45f, 0.46f, 2);
    mb_box(&b, 0, 1.2f, 0.095f, 1.55f, 0.05f, 0.03f, PT_RUST_METAL, 0.45f, 0.45f, 0.46f, 2);
    mb_box_rz(&b, 0, 0.75f, 0.16f, 1.95f, 0.22f, 0.06f, 0.12f, PT_DARK_WOOD, 0.9f, 0.84f, 0.76f);
    mb_box_rz(&b, 0.04f, 1.15f, 0.18f, 2.0f, 0.22f, 0.06f, -0.08f, PT_DARK_WOOD, 0.82f, 0.78f, 0.7f);
    mb_box_rz(&b, -0.03f, 1.52f, 0.16f, 1.95f, 0.22f, 0.06f, 0.18f, PT_DARK_WOOD, 0.9f, 0.85f, 0.78f);
    mb_box_rz(&b, 0, 1.2f, 0.22f, 2.05f, 0.2f, 0.06f, 0.62f, PT_DARK_WOOD, 0.78f, 0.72f, 0.65f);
    mb_finish(&b, &g_meshes[PM_WINDOW_BOARDED]);

    memset(&b, 0, sizeof(b));
    mb_box(&b, 0, 1.25f, -0.06f, 2.1f, 2.2f, 0.08f, PT_DARK_WOOD, 0.62f, 0.58f, 0.55f, 1.2f);
    mb_box(&b, -0.92f, 1.2f, 0.05f, 0.08f, 2.3f, 0.16f, PT_RUST_METAL, 0.7f, 0.72f, 0.74f, 2);
    mb_box(&b, 0.92f, 1.2f, 0.05f, 0.08f, 2.3f, 0.16f, PT_RUST_METAL, 0.7f, 0.72f, 0.74f, 2);
    for (i = 0; i < 4; ++i) {
        float x = -0.62f + (float)i * 0.42f;
        mb_spike(&b, x, 0.45f, 0.12f, x + 0.12f, 1.92f, 0.12f, 0.025f, 8, PT_GUNMETAL, 0.85f, 0.88f, 0.9f);
        mb_box_rz(&b, x + 0.02f, 0.82f, 0.12f, 0.11f, 0.42f, 0.07f, -0.08f, PT_DARK_WOOD, 0.8f, 0.7f, 0.6f);
        mb_box(&b, x, 1.35f, 0.16f, 0.18f, 0.035f, 0.06f, PT_RUST_METAL, 0.7f, 0.7f, 0.7f, 4);
        mb_box(&b, x, 0.55f, 0.16f, 0.18f, 0.035f, 0.06f, PT_RUST_METAL, 0.7f, 0.7f, 0.7f, 4);
    }
    mb_finish(&b, &g_meshes[PM_WEAPON_RACK]);

    memset(&b, 0, sizeof(b));
    mb_box(&b, 0, 0.08f, 0, 0.86f, 0.16f, 0.86f, PT_STONE, 0.72f, 0.74f, 0.74f, 1);
    mb_cyl(&b, 0, 0.16f, 0.92f, 0, 0.32f, 0.28f, 8, PT_STONE, 0.82f, 0.84f, 0.84f);
    mb_box(&b, 0, 0.96f, 0, 0.76f, 0.09f, 0.76f, PT_STONE, 0.88f, 0.88f, 0.85f, 1);
    mb_box(&b, 0, 0.62f, 0.305f, 0.24f, 0.2f, 0.02f, PT_BRASS, 0.85f, 0.78f, 0.5f, 2);
    mb_finish(&b, &g_meshes[PM_PEDESTAL]);

    memset(&b, 0, sizeof(b));
    mb_disc_z(&b, 0, 0, 0, 0.2f, 0.025f, 28, PT_BRASS, 1.05f, 0.92f, 0.58f);
    mb_disc_z(&b, 0, 0, 0.026f, 0.14f, 0.008f, 24, PT_BRASS, 0.82f, 0.72f, 0.42f);
    for (i = 0; i < 6; ++i) {
        float a = (float)i * PAI / 3.0f;
        mb_spike(&b, 0, 0, 0.036f, cosf(a) * 0.14f, sinf(a) * 0.14f, 0.036f, 0.012f, 5, PT_BRASS, 1.2f, 1.05f, 0.6f);
    }
    mb_sphere(&b, 0, 0, 0.038f, 0.045f, 0.045f, 0.015f, 6, 10, PT_BRASS, 1.25f, 1.1f, 0.7f, 0);
    mb_finish(&b, &g_meshes[PM_MEDALLION]);

    memset(&b, 0, sizeof(b));
    mb_box(&b, 0, 0, 0, 0.32f, 0.2f, 0.025f, PT_PLASTER, 0.82f, 1.05f, 1.08f, 2);
    mb_box(&b, -0.09f, 0.02f, 0.015f, 0.09f, 0.1f, 0.01f, PT_CLOTH, 0.4f, 0.8f, 0.85f, 3);
    mb_box(&b, 0.055f, 0.05f, 0.015f, 0.12f, 0.018f, 0.01f, PT_GUNMETAL, 0.4f, 0.45f, 0.5f, 4);
    mb_box(&b, 0.055f, 0.01f, 0.015f, 0.12f, 0.018f, 0.01f, PT_GUNMETAL, 0.4f, 0.45f, 0.5f, 4);
    mb_box(&b, 0.055f, -0.03f, 0.015f, 0.09f, 0.018f, 0.01f, PT_BRASS, 1.1f, 0.85f, 0.3f, 4);
    mb_finish(&b, &g_meshes[PM_KEYCARD]);

    memset(&b, 0, sizeof(b));
    mb_box(&b, 0, 0.07f, 0, 0.32f, 0.14f, 0.22f, PT_CLOTH, 0.5f, 0.68f, 0.45f, 3);
    mb_box(&b, 0, 0.075f, 0.112f, 0.2f, 0.07f, 0.01f, PT_BRASS, 1.0f, 0.85f, 0.45f, 4);
    for (i = 0; i < 5; ++i) {
        mb_cyl(&b, -0.1f + (float)i * 0.05f, 0.14f, 0.25f, 0.04f, 0.016f, 0.016f, 8, PT_BRASS, 1.2f, 1.0f, 0.5f);
    }
    mb_finish(&b, &g_meshes[PM_AMMO_BOX]);

    memset(&b, 0, sizeof(b));
    mb_cyl(&b, 0, 0.0f, 0.3f, 0, 0.075f, 0.075f, 14, PT_PLASTER, 0.95f, 1.05f, 0.95f);
    mb_cyl(&b, 0, 0.3f, 0.37f, 0, 0.055f, 0.045f, 12, PT_PLASTER, 0.85f, 0.9f, 0.9f);
    mb_box(&b, 0.035f, 0.39f, 0, 0.08f, 0.03f, 0.03f, PT_GUNMETAL, 0.7f, 0.72f, 0.74f, 4);
    mb_box(&b, 0, 0.15f, 0.077f, 0.11f, 0.11f, 0.01f, PT_CLOTH, 0.4f, 1.2f, 0.55f, 4);
    mb_box(&b, 0, 0.15f, 0.083f, 0.03f, 0.09f, 0.008f, PT_PLASTER, 1.2f, 1.2f, 1.2f, 4);
    mb_box(&b, 0, 0.15f, 0.083f, 0.09f, 0.03f, 0.008f, PT_PLASTER, 1.2f, 1.2f, 1.2f, 4);
    mb_finish(&b, &g_meshes[PM_SPRAY]);

    memset(&b, 0, sizeof(b));
    for (i = 0; i < 7; ++i) {
        float a = (float)i * PAI * 2.0f / 7.0f;
        float ex = cosf(a) * 0.24f, ez = sinf(a) * 0.24f;
        mb_spike(&b, 0, 0.04f, 0, ex, 0.16f + (i & 1) * 0.06f, ez, 0.045f, 6, PT_CLOTH, 0.45f, 1.25f, 0.48f);
    }
    mb_cyl(&b, 0, 0, 0.16f, 0, 0.03f, 0.02f, 8, PT_CLOTH, 0.4f, 0.85f, 0.35f);
    mb_finish(&b, &g_meshes[PM_HERB]);

    memset(&b, 0, sizeof(b));
    mb_box(&b, 0, 0.62f, 0, 0.16f, 1.24f, 0.16f, PT_GUNMETAL, 0.75f, 0.78f, 0.8f, 2);
    mb_box(&b, 0, 1.32f, 0.06f, 0.42f, 0.34f, 0.2f, PT_GUNMETAL, 0.85f, 0.88f, 0.9f, 3);
    mb_box(&b, 0, 1.38f, 0.165f, 0.32f, 0.14f, 0.015f, PT_CLOTH, 0.5f, 1.3f, 1.0f, 4);
    for (i = 0; i < 3; ++i) {
        for (j = 0; j < 3; ++j) {
            mb_box(&b, -0.09f + (float)j * 0.09f, 1.25f + (float)i * 0.04f, 0.164f,
                   0.04f, 0.025f, 0.01f, PT_BRASS, 0.9f, 0.82f, 0.55f, 4);
        }
    }
    mb_finish(&b, &g_meshes[PM_TERMINAL]);

    memset(&b, 0, sizeof(b));
    mb_box(&b, 0, 0.15f, 0, 1.1f, 0.3f, 1.1f, PT_STONE, 0.72f, 0.74f, 0.74f, 1);
    mb_box(&b, 0, 2.3f, 0, 0.78f, 4.2f, 0.78f, PT_PLASTER, 0.82f, 0.84f, 0.83f, 0.7f);
    mb_box(&b, 0, 4.48f, 0, 1.12f, 0.25f, 1.12f, PT_STONE, 0.78f, 0.8f, 0.8f, 1);
    mb_box(&b, 0, 1.1f, 0, 0.88f, 0.16f, 0.88f, PT_DARK_WOOD, 0.72f, 0.68f, 0.62f, 1.5f);
    mb_box(&b, 0, 3.4f, 0, 0.88f, 0.14f, 0.88f, PT_DARK_WOOD, 0.72f, 0.68f, 0.62f, 1.5f);
    mb_finish(&b, &g_meshes[PM_PILLAR]);

    memset(&b, 0, sizeof(b));
    mb_cyl(&b, 0, 0, 0.25f, 0, 0.95f, 0.95f, 20, PT_RUST_METAL, 0.7f, 0.72f, 0.74f);
    mb_cyl(&b, 0, 0.25f, 3.05f, 0, 0.78f, 0.78f, 20, PT_CLOTH, 0.45f, 0.95f, 0.88f);
    for (i = 0; i < 8; ++i) {
        float a = (float)i * PAI * 0.25f;
        float x = cosf(a) * 0.82f, z = sinf(a) * 0.82f;
        mb_cyl(&b, x, 0.25f, 3.15f, z, 0.035f, 0.035f, 6, PT_GUNMETAL, 0.8f, 0.85f, 0.86f);
    }
    mb_cyl(&b, 0, 3.05f, 3.3f, 0, 0.95f, 0.95f, 20, PT_RUST_METAL, 0.7f, 0.72f, 0.74f);
    mb_finish(&b, &g_meshes[PM_CONTAINMENT]);
}

int assets_proc_init(void) {
    int i;
    if (g_proc_ready) return 1;
    for (i = 0; i < PT_COUNT; ++i) {
        if (!build_texture(i)) return 0;
    }
    build_all_meshes();
    g_proc_ready = 1;
    return 1;
}

void assets_proc_shutdown(void) {
    int i;
    for (i = 0; i < PT_COUNT; ++i) {
        free(g_textures[i].pixels);
        free(g_textures[i].normals);
        g_textures[i].pixels = NULL;
        g_textures[i].normals = NULL;
    }
    for (i = 0; i < PM_COUNT; ++i) {
        free(g_meshes[i].verts);
        g_meshes[i].verts = NULL;
        g_meshes[i].count = 0;
    }
    g_proc_ready = 0;
}

const ProcMesh *assets_proc_mesh(ProcMeshId id) {
    if (id < 0 || id >= PM_COUNT) id = PM_BOX;
    return &g_meshes[id];
}

/* PCM synthesis and sysAudio circular-buffer mixer. */
typedef struct {
    float *samples;
    u32 count;
} SfxBuffer;

typedef struct {
    int active;
    int sound;
    u32 pos;
    float volume;
    float pan;
} AudioVoice;

static SfxBuffer g_sfx[SFX_COUNT];
static AudioVoice g_voices[MAX_VOICES];
static float g_delay[DELAY_LEN * 2];
static int g_delay_pos = 0;
static float g_ambience = 0.24f;
static float g_noise_lp = 0.0f, g_noise_lp2 = 0.0f;
static float g_phase_a = 0.0f, g_phase_b = 0.0f, g_phase_c = 0.0f, g_lfo = 0.0f;
static int g_audio_ready = 0;
static u32 g_audio_port = 0;
static audioPortConfig g_audio_cfg;
static u64 g_audio_seq = 0;

static float srand_f(void) {
    return frand01() * 2.0f - 1.0f;
}

static void synth_sounds(void) {
    u32 i, n;
    float t, x, env, freq, lp, prev;
    s_noise_seed = 0x9284ab13u;

    n = (u32)(AUDIO_SRATE * 0.12f);
    g_sfx[SFX_STEP].samples = (float *)malloc(n * sizeof(float)); g_sfx[SFX_STEP].count = n;
    lp = 0;
    for (i = 0; i < n; ++i) {
        t = (float)i / AUDIO_SRATE;
        lp = lp * 0.86f + srand_f() * 0.14f;
        g_sfx[SFX_STEP].samples[i] = (lp * 2.2f * expf(-t * 32.0f) + sinf(t * 92.0f * 6.283185f) * expf(-t * 45.0f) * 0.55f);
    }

    n = (u32)(AUDIO_SRATE * 0.42f);
    g_sfx[SFX_PISTOL].samples = (float *)malloc(n * sizeof(float)); g_sfx[SFX_PISTOL].count = n;
    prev = 0;
    for (i = 0; i < n; ++i) {
        t = (float)i / AUDIO_SRATE;
        x = srand_f();
        prev = prev * 0.55f + x * 0.45f;
        env = expf(-t * 17.0f);
        freq = 150.0f * expf(-t * 12.0f) + 48.0f;
        g_sfx[SFX_PISTOL].samples[i] = (x * 0.55f + prev * 0.9f) * env + sinf(t * freq * 6.283185f) * expf(-t * 22.0f) * 0.85f;
    }

    n = (u32)(AUDIO_SRATE * 0.85f);
    g_sfx[SFX_SHOTGUN].samples = (float *)malloc(n * sizeof(float)); g_sfx[SFX_SHOTGUN].count = n;
    lp = 0; prev = 0;
    for (i = 0; i < n; ++i) {
        t = (float)i / AUDIO_SRATE;
        x = srand_f();
        lp = lp * 0.92f + x * 0.08f;
        prev = prev * 0.72f + x * 0.28f;
        freq = 105.0f * expf(-t * 5.0f) + 28.0f;
        g_sfx[SFX_SHOTGUN].samples[i] = (prev * 0.8f + lp * 2.6f) * expf(-t * 6.5f) + sinf(t * freq * 6.283185f) * expf(-t * 9.0f) * 0.95f;
    }

    n = (u32)(AUDIO_SRATE * 0.09f);
    g_sfx[SFX_DRYFIRE].samples = (float *)malloc(n * sizeof(float)); g_sfx[SFX_DRYFIRE].count = n;
    for (i = 0; i < n; ++i) {
        t = (float)i / AUDIO_SRATE;
        g_sfx[SFX_DRYFIRE].samples[i] = (sinf(t * 2400.0f * 6.283185f) * 0.6f + srand_f() * 0.4f) * expf(-t * 85.0f);
    }

    n = (u32)(AUDIO_SRATE * 0.75f);
    g_sfx[SFX_RELOAD].samples = (float *)malloc(n * sizeof(float)); g_sfx[SFX_RELOAD].count = n;
    memset(g_sfx[SFX_RELOAD].samples, 0, n * sizeof(float));
    {
        const float times[3] = {0.02f, 0.28f, 0.56f};
        int k;
        for (k = 0; k < 3; ++k) {
            u32 start = (u32)(times[k] * AUDIO_SRATE);
            for (i = 0; i < 2600 && start + i < n; ++i) {
                t = (float)i / AUDIO_SRATE;
                g_sfx[SFX_RELOAD].samples[start + i] += (sinf(t * (1750.0f + k * 210.0f) * 6.283185f) * 0.55f + srand_f() * 0.35f) * expf(-t * 95.0f);
            }
        }
    }

    n = (u32)(AUDIO_SRATE * 1.3f);
    g_sfx[SFX_ZOMBIE].samples = (float *)malloc(n * sizeof(float)); g_sfx[SFX_ZOMBIE].count = n;
    lp = 0; freq = 0;
    for (i = 0; i < n; ++i) {
        t = (float)i / AUDIO_SRATE;
        freq += (72.0f + sinf(t * 19.0f) * 16.0f + sinf(t * 47.0f) * 6.0f - freq) * 0.01f;
        lp += (srand_f() - lp) * 0.07f;
        env = sinf((t / 1.3f) * PAI) * (0.75f + 0.25f * sinf(t * 31.0f));
        x = sinf(t * freq * 6.283185f + sinf(t * 19.0f) * 2.0f) * 0.55f + sinf(t * freq * 2.02f * 6.283185f) * 0.28f + lp * 1.1f;
        g_sfx[SFX_ZOMBIE].samples[i] = x * env * 0.62f;
    }

    n = (u32)(AUDIO_SRATE * 0.45f);
    g_sfx[SFX_PICKUP].samples = (float *)malloc(n * sizeof(float)); g_sfx[SFX_PICKUP].count = n;
    for (i = 0; i < n; ++i) {
        t = (float)i / AUDIO_SRATE;
        x = sinf(t * 587.33f * 6.283185f) * expf(-t * 14.0f) * 0.5f;
        if (t > 0.09f) x += sinf((t - 0.09f) * 880.0f * 6.283185f) * expf(-(t - 0.09f) * 11.0f) * 0.55f;
        g_sfx[SFX_PICKUP].samples[i] = x;
    }

    n = (u32)(AUDIO_SRATE * 1.5f);
    g_sfx[SFX_DOOR].samples = (float *)malloc(n * sizeof(float)); g_sfx[SFX_DOOR].count = n;
    lp = 0; prev = 0;
    for (i = 0; i < n; ++i) {
        t = (float)i / AUDIO_SRATE;
        lp = lp * 0.94f + srand_f() * 0.06f;
        prev = prev * 0.995f + lp * 0.005f;
        env = sinf((t / 1.5f) * PAI);
        x = sinf(t * (82.0f + sinf(t * 9.0f) * 26.0f) * 6.283185f) * 0.4f + sinf(t * (210.0f + sinf(t * 13.0f) * 80.0f) * 6.283185f) * 0.18f;
        g_sfx[SFX_DOOR].samples[i] = (x + lp * 2.5f) * env;
    }

    n = (u32)(AUDIO_SRATE * 0.28f);
    g_sfx[SFX_KNIFE].samples = (float *)malloc(n * sizeof(float)); g_sfx[SFX_KNIFE].count = n;
    lp = 0;
    for (i = 0; i < n; ++i) {
        t = (float)i / AUDIO_SRATE;
        lp = lp * (0.55f + t) + srand_f() * (0.45f - t);
        g_sfx[SFX_KNIFE].samples[i] = (lp * 2.4f * sinf((t / 0.28f) * PAI) + sinf(t * 1250.0f * 6.283185f) * expf(-t * 35.0f) * 0.22f);
    }

    n = (u32)(AUDIO_SRATE * 1.4f);
    g_sfx[SFX_PUZZLE].samples = (float *)malloc(n * sizeof(float)); g_sfx[SFX_PUZZLE].count = n;
    lp = 0;
    for (i = 0; i < n; ++i) {
        t = (float)i / AUDIO_SRATE;
        lp = lp * 0.8f + srand_f() * 0.2f;
        x = lp * expf(-t * 4.0f) * 1.4f;
        if (t > 0.62f) {
            float bt = t - 0.62f;
            x += (sinf(bt * 220.0f * 6.283185f) + sinf(bt * 329.63f * 6.283185f) * 0.6f + sinf(bt * 440.0f * 6.283185f) * 0.35f) * expf(-bt * 3.5f) * 0.36f;
        }
        g_sfx[SFX_PUZZLE].samples[i] = x;
    }

    n = (u32)(AUDIO_SRATE * 0.5f);
    g_sfx[SFX_HURT].samples = (float *)malloc(n * sizeof(float)); g_sfx[SFX_HURT].count = n;
    lp = 0;
    for (i = 0; i < n; ++i) {
        t = (float)i / AUDIO_SRATE;
        lp = lp * 0.7f + srand_f() * 0.3f;
        g_sfx[SFX_HURT].samples[i] = (sinf(t * (120.0f - t * 90.0f) * 6.283185f) * 0.8f + lp * 1.2f) * expf(-t * 8.0f);
    }

    n = (u32)(AUDIO_SRATE * 2.3f);
    g_sfx[SFX_BOSS].samples = (float *)malloc(n * sizeof(float)); g_sfx[SFX_BOSS].count = n;
    lp = 0;
    for (i = 0; i < n; ++i) {
        t = (float)i / AUDIO_SRATE;
        lp = lp * 0.86f + srand_f() * 0.14f;
        freq = 52.0f + sinf(t * 4.0f) * 14.0f + sinf(t * 13.0f) * 4.0f;
        env = sinf((t / 2.3f) * PAI);
        g_sfx[SFX_BOSS].samples[i] = (sinf(t * freq * 6.283185f + sinf(t * 29.0f) * 2.6f) * 0.6f + sinf(t * freq * 2.5f * 6.283185f) * 0.3f + lp * 2.1f) * env * 0.75f;
    }

    n = (u32)(AUDIO_SRATE * 0.1f);
    g_sfx[SFX_UI].samples = (float *)malloc(n * sizeof(float)); g_sfx[SFX_UI].count = n;
    for (i = 0; i < n; ++i) {
        t = (float)i / AUDIO_SRATE;
        g_sfx[SFX_UI].samples[i] = sinf(t * 740.0f * 6.283185f) * expf(-t * 38.0f) * 0.4f;
    }
}

int assets_audio_init(void) {
    audioPortParam params;
    s32 ret;
    if (g_audio_ready) return 1;
    synth_sounds();
    memset(&params, 0, sizeof(params));
    params.numChannels = AUDIO_PORT_2CH;
    params.numBlocks = AUDIO_BLOCK_8;
    params.attrib = AUDIO_PORT_INITLEVEL;
    params.level = 1.0f;
    ret = audioInit();
    if (ret < 0) return 0;
    ret = audioPortOpen(&params, &g_audio_port);
    if (ret < 0) { audioQuit(); return 0; }
    ret = audioGetPortConfig(g_audio_port, &g_audio_cfg);
    if (ret < 0) { audioPortClose(g_audio_port); audioQuit(); return 0; }
    g_audio_ready = 1;
    g_audio_seq = AUDIO_BLOCKS;
    assets_audio_set_ambience(g_ambience);
    {
        u32 b;
        for (b = 0; b < AUDIO_BLOCKS; ++b) {
            float *dst = (float *)((u64)g_audio_cfg.audioDataStart) + (u64)b * 2u * AUDIO_BLOCK_SAMPLES;
            u32 i;
            for (i = 0; i < AUDIO_BLOCK_SAMPLES; ++i) { dst[i * 2] = 0.0f; dst[i * 2 + 1] = 0.0f; }
        }
    }
    ret = audioPortStart(g_audio_port);
    if (ret < 0) {
        audioPortClose(g_audio_port);
        audioQuit();
        g_audio_ready = 0;
        return 0;
    }
    return 1;
}

int assets_audio_ready(void) {
    return g_audio_ready;
}

void assets_audio_set_ambience(float level) {
    if (level < 0.0f) level = 0.0f;
    if (level > 1.0f) level = 1.0f;
    g_ambience = level;
}

void assets_audio_play(int sound_id, float volume, float pan) {
    int i, slot = -1;
    if (sound_id < 0 || sound_id >= SFX_COUNT || !g_sfx[sound_id].samples) return;
    for (i = 0; i < MAX_VOICES; ++i) {
        if (!g_voices[i].active) { slot = i; break; }
    }
    if (slot < 0) {
        int oldest = 0;
        u32 maxp = 0;
        for (i = 0; i < MAX_VOICES; ++i) {
            if (g_voices[i].pos > maxp) { maxp = g_voices[i].pos; oldest = i; }
        }
        slot = oldest;
    }
    if (volume > 1.2f) volume = 1.2f;
    if (pan < -1.0f) pan = -1.0f;
    if (pan > 1.0f) pan = 1.0f;
    g_voices[slot].active = 1;
    g_voices[slot].sound = sound_id;
    g_voices[slot].pos = 0;
    g_voices[slot].volume = volume;
    g_voices[slot].pan = pan;
}

static void mix_audio_block(float *dst) {
    u32 s;
    const float step = 1.0f / AUDIO_SRATE;
    for (s = 0; s < AUDIO_BLOCK_SAMPLES; ++s) {
        float left = 0.0f, right = 0.0f, mono = 0.0f;
        float lfo_mod, n;
        int i;
        g_lfo += step * 0.09f;
        lfo_mod = sinf(g_lfo * 6.283185f) * 0.5f + 0.5f;
        g_phase_a += step * (46.25f + lfo_mod * 0.6f); if (g_phase_a > 1.0f) g_phase_a -= 1.0f;
        g_phase_b += step * 54.73f; if (g_phase_b > 1.0f) g_phase_b -= 1.0f;
        g_phase_c += step * 92.5f; if (g_phase_c > 1.0f) g_phase_c -= 1.0f;
        n = srand_f();
        g_noise_lp = g_noise_lp * 0.992f + n * 0.008f;
        g_noise_lp2 = g_noise_lp2 * 0.965f + g_noise_lp * 0.035f;
        mono = (sinf(g_phase_a * 6.283185f) * 0.32f + sinf(g_phase_b * 6.283185f) * 0.24f + sinf(g_phase_c * 6.283185f) * 0.12f) * g_ambience;
        mono += g_noise_lp2 * g_ambience * 5.0f;
        left += mono * (0.92f + lfo_mod * 0.12f);
        right += mono * (1.02f - lfo_mod * 0.12f);

        for (i = 0; i < MAX_VOICES; ++i) {
            AudioVoice *v = &g_voices[i];
            if (v->active) {
                const SfxBuffer *sb = &g_sfx[v->sound];
                if (v->pos < sb->count) {
                    float smp = sb->samples[v->pos++] * v->volume;
                    float gl = (1.0f - v->pan) * 0.7071f;
                    float gr = (1.0f + v->pan) * 0.7071f;
                    left += smp * gl;
                    right += smp * gr;
                } else {
                    v->active = 0;
                }
            }
        }
        {
            float dl = g_delay[g_delay_pos * 2];
            float dr = g_delay[g_delay_pos * 2 + 1];
            left += dl * 0.26f;
            right += dr * 0.26f;
            g_delay[g_delay_pos * 2] = left * 0.62f;
            g_delay[g_delay_pos * 2 + 1] = right * 0.62f;
            g_delay_pos = (g_delay_pos + 1) % DELAY_LEN;
        }
        if (left > 0.96f) left = 0.96f; else if (left < -0.96f) left = -0.96f;
        if (right > 0.96f) right = 0.96f; else if (right < -0.96f) right = -0.96f;
        dst[s * 2] = left;
        dst[s * 2 + 1] = right;
    }
}

void assets_audio_update(void) {
    u64 hw;
    float *base;
    if (!g_audio_ready) return;
    hw = *(volatile u64 *)((u64)g_audio_cfg.readIndex);
    if (g_audio_seq < hw + 1u) g_audio_seq = hw + 1u;
    base = (float *)((u64)g_audio_cfg.audioDataStart);
    while (g_audio_seq < hw + 4u) {
        u32 block = (u32)(g_audio_seq % (u64)AUDIO_BLOCKS);
        float *dst = base + (u64)block * 2u * AUDIO_BLOCK_SAMPLES;
        mix_audio_block(dst);
        ++g_audio_seq;
    }
}

void assets_audio_shutdown(void) {
    int i;
    if (g_audio_ready) {
        audioPortStop(g_audio_port);
        audioPortClose(g_audio_port);
        audioQuit();
        g_audio_ready = 0;
    }
    for (i = 0; i < SFX_COUNT; ++i) {
        free(g_sfx[i].samples);
        g_sfx[i].samples = NULL;
        g_sfx[i].count = 0;
    }
}
