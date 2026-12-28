#ifndef NIGHTFALL_GRAPHICS_H
#define NIGHTFALL_GRAPHICS_H

#include "game_world.h"

#ifdef __cplusplus
extern "C" {
#endif

int graphics_init(void);
void graphics_shutdown(void);
void graphics_render(const World *w, GameScreen screen, float global_time, int title_sel);

#ifdef __cplusplus
}
#endif

#endif
