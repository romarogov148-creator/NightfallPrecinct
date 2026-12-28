#ifndef NIGHTFALL_ASSETS_PROC_H
#define NIGHTFALL_ASSETS_PROC_H

#include <ppu-types.h>
#include <tiny3d.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PROC_TEX_SIZE 128
#define PROC_TEXTURE_MAX_PX (PROC_TEX_SIZE * PROC_TEX_SIZE)

typedef enum {
    PT_WET_TILE = 0,
    PT_PLASTER,
    PT_DARK_WOOD,
    PT_RUST_METAL,
    PT_BRICK,
    PT_LEATHER,
    PT_FLESH,
    PT_STONE,
    PT_SKIN,
    PT_CLOTH,
    PT_GUNMETAL,
    PT_BRASS,
    PT_COUNT
} ProcTexId;

typedef enum {
    PM_BOX = 0,
    PM_HERO_TORSO,
    PM_HERO_HEAD,
    PM_LIMB,
    PM_HAIR,
    PM_ZOMBIE_TORSO,
    PM_ZOMBIE_HEAD,
    PM_BOSS_TORSO,
    PM_HANDGUN,
    PM_SHOTGUN,
    PM_KNIFE,
    PM_MUZZLE_FLASH,
    PM_DOOR,
    PM_STATUE,
    PM_TYPEWRITER,
    PM_SHELF,
    PM_LAB_TABLE,
    PM_LAMP,
    PM_WINDOW_BOARDED,
    PM_WEAPON_RACK,
    PM_PEDESTAL,
    PM_MEDALLION,
    PM_KEYCARD,
    PM_AMMO_BOX,
    PM_SPRAY,
    PM_HERB,
    PM_TERMINAL,
    PM_PILLAR,
    PM_CONTAINMENT,
    PM_COUNT
} ProcMeshId;

typedef struct {
    float x, y, z;
    float nx, ny, nz;
    float u, v;
    float r, g, b;
    u16 tex;
    u16 reserved;
} ProcVertex;

typedef struct {
    ProcVertex *verts;
    int count;
} ProcMesh;

typedef struct {
    u32 offset;
    u32 width;
    u32 height;
    u32 stride;
    u32 *pixels;
    u8 *normals;
    void *rsx_memory;
} ProcTexture;

typedef enum {
    SFX_STEP = 0,
    SFX_PISTOL,
    SFX_SHOTGUN,
    SFX_DRYFIRE,
    SFX_RELOAD,
    SFX_ZOMBIE,
    SFX_PICKUP,
    SFX_DOOR,
    SFX_KNIFE,
    SFX_PUZZLE,
    SFX_HURT,
    SFX_BOSS,
    SFX_UI,
    SFX_COUNT
} ProcSoundId;

int assets_proc_init(void);
void assets_proc_shutdown(void);
const ProcMesh *assets_proc_mesh(ProcMeshId id);
const ProcTexture *assets_proc_texture(int tex_id);
void assets_proc_bind_texture(int tex_id);
u32 assets_proc_rgba(float r, float g, float b, float a);
void assets_proc_sample_normal(int tex_id, float u, float v,
                               float *nx, float *ny, float *nz);

int assets_audio_init(void);
void assets_audio_update(void);
void assets_audio_play(int sound_id, float volume, float pan);
void assets_audio_set_ambience(float level);
void assets_audio_shutdown(void);
int assets_audio_ready(void);

#ifdef __cplusplus
}
#endif

#endif
