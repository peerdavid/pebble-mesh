#include "steps.h"
#include "icons.h"

/*
 * Global Variables
 */
char s_step_buffer[20];
int step_count = 0;

/*
 * Function Implementations
 */

int step_ring_percent() {
  // The dark theme can hide its border, the light theme has none to hide
  bool visible = PBL_IF_ROUND_ELSE(true, false) && s_step_ring && (is_light_theme() || s_dark_show_border);
  if (!visible || s_step_goal <= 0) {
    return -1;
  }
  return step_count >= s_step_goal ? 100 : (int)(((int64_t)step_count * 100) / s_step_goal);
}

// Fills clockwise from the top over a thin dim ring, all green at the goal
void draw_step_ring(GContext *ctx, GRect screen) {
#if defined(PBL_ROUND)
  int percent = step_ring_percent();
  int32_t end = TRIG_MAX_ANGLE * percent / 100;
  GRect ring = grect_inset(screen, GEdgeInsets(1));
  if (percent < 100) {
    graphics_context_set_fill_color(ctx, is_light_theme() ? GColorLightGray : GColorDarkGray);
    graphics_fill_radial(ctx, grect_inset(ring, GEdgeInsets(1)), GOvalScaleModeFitCircle, 2, end, TRIG_MAX_ANGLE);
  }
  if (percent > 0) {
    // Bright green hardly shows on white
    GColor goal_color = is_light_theme() ? GColorIslamicGreen : GColorGreen;
    graphics_context_set_fill_color(ctx, percent < 100 ? get_text_color() : goal_color);
    graphics_fill_radial(ctx, ring, GOvalScaleModeFitCircle, 5, 0, end);
  }
#endif
}

static void step_icon_layer_update_proc(Layer *layer, GContext *ctx) {
  if (step_ring_percent() >= 0) {
    draw_shoe_icon(ctx, layer_get_bounds(layer), 0); // the ring shows the progress
    return;
  }
  int permille = s_step_goal > 0 ? (int)(((int64_t)step_count * 1000) / s_step_goal) : 0;
  draw_shoe_icon(ctx, layer_get_bounds(layer), permille);
}

void load_step_icon() {
  // Drawn in code (icons.c), nothing to load
}

void update_step_count() {
  step_count = (int)health_service_sum_today(HealthMetricStepCount);
  if (step_count < 1000) {
    snprintf(s_step_buffer, sizeof(s_step_buffer), "%d", step_count);
  } else {
    snprintf(s_step_buffer, sizeof(s_step_buffer), "%d.%01dk", step_count / 1000, (step_count % 1000) / 100);
  }
}

void draw_steps_info(InfoLayer* info_layer) {
  GRect bounds = info_layer->bounds;
  Layer* layer = info_layer->layer;
  
  GRect icon_frame;
  GRect text_frame;

  // Centers icon + text in the corner (measured in the emulators)
#if defined(PBL_LARGE_DISPLAY)
  int y_pos = bounds.size.h / 4 + 4;
#else
  int y_pos = bounds.size.h / 4 + 2;
#endif
  int x_pos = bounds.size.w / 2 - STEP_ICON_SIZE / 2;
  icon_frame = GRect(x_pos, y_pos-STEP_ICON_SIZE / 2 + 1, STEP_ICON_SIZE, STEP_ICON_SIZE);
#if defined(PBL_LARGE_DISPLAY)
  text_frame = GRect(0, y_pos+7, bounds.size.w, 32);  // same gap as the battery
#else
  text_frame = GRect(0, y_pos+6, bounds.size.w, 28);
#endif
  
  // Step icon layer (drawn in code, see icons.c)
  info_layer->custom_layer = layer_create(icon_frame);
  layer_set_update_proc(info_layer->custom_layer, step_icon_layer_update_proc);
  
  info_layer->text_layer1 = text_layer_create(text_frame);
  text_layer_set_background_color(info_layer->text_layer1, GColorClear);
  text_layer_set_text_color(info_layer->text_layer1, get_text_color());
  text_layer_set_text(info_layer->text_layer1, s_step_buffer);
#if defined(PBL_LARGE_DISPLAY)
  text_layer_set_font(info_layer->text_layer1, fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD));
#else
  text_layer_set_font(info_layer->text_layer1, fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD));
#endif
  text_layer_set_text_alignment(info_layer->text_layer1, GTextAlignmentCenter);
  
  layer_add_child(layer, text_layer_get_layer(info_layer->text_layer1));
  layer_add_child(layer, info_layer->custom_layer);
}