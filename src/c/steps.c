#include "steps.h"

/*
 * Global Variables
 */
GDrawCommandImage *s_step_icon = NULL;
char s_step_buffer[20];
int step_count = 0;

/*
 * Function Implementations
 */

// Shoe outline of step.pdc (same polygon as its stroked path), in 1/8 units
// of the 25x25 icon viewbox. Used to fill the shoe with the progress bar.
#define SHOE_UNITS (25 * 8)
#define SHOE_NUM_POINTS 10
static const GPoint s_shoe_outline[SHOE_NUM_POINTS] = {
  {4, 141}, {189, 140}, {189, 108}, {180, 94}, {135, 94},
  {95, 54}, {76, 54}, {62, 69}, {15, 69}, {3, 86}
};

static void fill_polygon(GContext *ctx, GPoint *points, int num_points, GColor color) {
  if (num_points < 3) return;
  GPathInfo info = { .num_points = num_points, .points = points };
  GPath *path = gpath_create(&info);
  if (!path) return;
  graphics_context_set_fill_color(ctx, color);
  gpath_draw_filled(ctx, path);
  gpath_destroy(path);
}

// Clips a polygon to the half-plane x <= x_limit (Sutherland-Hodgman with a
// single edge). out must hold up to 2 * num_points points.
static int clip_polygon_right(const GPoint *in, int num_points, int x_limit, GPoint *out) {
  int count = 0;
  for (int i = 0; i < num_points; i++) {
    GPoint a = in[i];
    GPoint b = in[(i + 1) % num_points];
    bool a_in = a.x <= x_limit;
    bool b_in = b.x <= x_limit;
    if (a_in) {
      out[count++] = a;
    }
    if (a_in != b_in) {
      int y = a.y + (b.y - a.y) * (x_limit - a.x) / (b.x - a.x);
      out[count++] = GPoint(x_limit, y);
    }
  }
  return count;
}

static void step_icon_layer_update_proc(Layer *layer, GContext *ctx) {
  GRect bounds = layer_get_bounds(layer);
  GPoint origin = GPoint((bounds.size.w - gdraw_command_image_get_bounds_size(s_step_icon).w) / 2,
                         (bounds.size.h - gdraw_command_image_get_bounds_size(s_step_icon).h) / 2);

  GPoint shoe[SHOE_NUM_POINTS];
  for (int i = 0; i < SHOE_NUM_POINTS; i++) {
    shoe[i] = GPoint(origin.x + s_shoe_outline[i].x * STEP_ICON_SIZE / SHOE_UNITS,
                     origin.y + s_shoe_outline[i].y * STEP_ICON_SIZE / SHOE_UNITS);
  }

  // Shoe interior: plain background (hides the mesh inside the shoe only)
  fill_polygon(ctx, shoe, SHOE_NUM_POINTS, get_background_color());

  // Progress: the shoe filled from the left up to the reached share of the goal
  int steps = step_count > s_step_goal ? s_step_goal : step_count;
  if (s_step_goal > 0 && steps > 0) {
    int x_limit = origin.x + (steps * STEP_ICON_SIZE) / s_step_goal;
    GPoint progress[2 * SHOE_NUM_POINTS];
    int n = clip_polygon_right(shoe, SHOE_NUM_POINTS, x_limit, progress);
    fill_polygon(ctx, progress, n, GColorLightGray);
  }

  // Outline on top
  gdraw_command_image_draw(ctx, s_step_icon, origin);
}

void load_step_icon() {
  load_pdc_icon(&s_step_icon, RESOURCE_ID_IMAGE_STEP, ORIG_STEP_ICON_SIZE, STEP_ICON_SIZE);

  // step.pdc contains unstroked filler shapes around the shoe that used to
  // mask a rectangular progress bar. The progress is now drawn inside the
  // shoe outline directly, so hide them - otherwise they paint over the mesh.
  GDrawCommandList *list = gdraw_command_image_get_command_list(s_step_icon);
  int num_commands = gdraw_command_list_get_num_commands(list);
  for (int i = 0; i < num_commands; i++) {
    GDrawCommand *cmd = gdraw_command_list_get_command(list, i);
    if (gdraw_command_get_stroke_width(cmd) == 0) {
      gdraw_command_set_hidden(cmd, true);
    }
  }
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

  int y_pos = bounds.size.h / 4 + 1;
  int x_pos = bounds.size.w / 2 - STEP_ICON_SIZE / 2;
  icon_frame = GRect(x_pos, y_pos-STEP_ICON_SIZE / 2 + 1, STEP_ICON_SIZE, STEP_ICON_SIZE);
#if defined(PBL_LARGE_DISPLAY)
  text_frame = GRect(0, y_pos+10, bounds.size.w, 32);
#else
  text_frame = GRect(0, y_pos+6, bounds.size.w, 28);
#endif
  
  // Create step icon layer via PDC draw command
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