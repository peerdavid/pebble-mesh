#ifndef DISCONNECT_H
#define DISCONNECT_H

#include <pebble.h>
#include "config.h"

#if defined(PBL_LARGE_DISPLAY)
  #define DISCONNECT_ICON_SIZE 44
#else
  #define DISCONNECT_ICON_SIZE 32
#endif

void draw_disconnect_info(InfoLayer* info_layer);
void load_disconnect_icon();

#endif // DISCONNECT_H
