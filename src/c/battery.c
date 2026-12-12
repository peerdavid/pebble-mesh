#include "battery.h"
#include "icons.h"

char s_battery_buffer[5];
int battery_level = 100;

static void battery_icon_layer_update_proc(Layer *layer, GContext *ctx) {
  draw_battery_icon(ctx, layer_get_bounds(layer), battery_level);
}

void load_battery_icon() {
  // Drawn in code (icons.c), nothing to load
}

// Draw battery percentage in the specified info layer
void draw_battery_info(InfoLayer* info_layer) {
  GRect bounds = info_layer->bounds;
  Layer* layer = info_layer->layer;

  int x_pos = bounds.size.w / 2 - BATTERY_ICON_SIZE / 2;
  int y_pos = bounds.size.h / 2 - BATTERY_ICON_SIZE / 2;
  // Centers icon + text in the corner (measured in the emulators)
  int y_offset = -1;
  
#if defined(PBL_LARGE_DISPLAY)
  y_offset = 1;
#endif

  // Battery icon incl. level (drawn in code, see icons.c)
  GRect icon_frame = GRect(x_pos, y_pos - 8 - y_offset, BATTERY_ICON_SIZE, BATTERY_ICON_SIZE);
  info_layer->custom_layer = layer_create(icon_frame);
  layer_set_update_proc(info_layer->custom_layer, battery_icon_layer_update_proc);

  // Battery percentage text
#if defined(PBL_LARGE_DISPLAY)
  GRect text_frame = GRect(0, y_pos + 18, bounds.size.w, 28);
#else
  GRect text_frame = GRect(0, y_pos + 13, bounds.size.w, 24);
#endif
  info_layer->text_layer1 = text_layer_create(text_frame);
  text_layer_set_background_color(info_layer->text_layer1, GColorClear);
  text_layer_set_text_color(info_layer->text_layer1, get_text_color());
  text_layer_set_text(info_layer->text_layer1, s_battery_buffer);
#if defined(PBL_LARGE_DISPLAY)
  text_layer_set_font(info_layer->text_layer1, fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD));
#else
  text_layer_set_font(info_layer->text_layer1, fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD));
#endif
  text_layer_set_text_alignment(info_layer->text_layer1, GTextAlignmentCenter);

  // Add to the info layer
  layer_add_child(layer, text_layer_get_layer(info_layer->text_layer1));
  layer_add_child(layer, info_layer->custom_layer);
}
