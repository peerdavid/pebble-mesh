#include "disconnect.h"
#include "icons.h"

static void disconnect_icon_layer_update_proc(Layer *layer, GContext *ctx) {
  draw_disconnect_icon(ctx, layer_get_bounds(layer));
}

void load_disconnect_icon() {
  // Drawn in code (icons.c), nothing to load
}

void draw_disconnect_info(InfoLayer* info_layer) {
  Layer* layer = info_layer->layer;
  GRect bounds = layer_get_bounds(layer);
  int y_pos = bounds.size.h / 2 - DISCONNECT_ICON_SIZE / 2;
  int x_pos = (bounds.size.w / 2) - DISCONNECT_ICON_SIZE / 2;

  info_layer->custom_layer = layer_create(GRect(x_pos, y_pos, DISCONNECT_ICON_SIZE, DISCONNECT_ICON_SIZE));
  layer_set_update_proc(info_layer->custom_layer, disconnect_icon_layer_update_proc);

  layer_add_child(layer, info_layer->custom_layer);
}
