#ifndef CALENDAR_H
#define CALENDAR_H

#include <pebble.h>
#include "config.h"

#if defined(PBL_LARGE_DISPLAY)
  #define CAL_ICON_SIZE 44
#else
  #define CAL_ICON_SIZE 32
#endif

extern char s_day_buffer[3];

void draw_calendar_info(InfoLayer* info_layer);
void load_calendar_icon();
void update_day();

#endif // CALENDAR_H
