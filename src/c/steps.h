#ifndef STEPS_H
#define STEPS_H

#include <pebble.h>
#include "config.h"

#if defined(PBL_LARGE_DISPLAY)
  #define STEP_ICON_SIZE 44
#else
  #define STEP_ICON_SIZE 32
#endif

extern char s_step_buffer[20];
extern int step_count;

/*
 * Function Declarations
 */
void draw_steps_info(InfoLayer* info_layer);
void update_step_count();
// Share of the step goal the ring shows in percent, -1 = plain border
int step_ring_percent();
void draw_step_ring(GContext *ctx, GRect screen);
void load_step_icon();

#endif // STEPS_H