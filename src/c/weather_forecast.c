#include <pebble.h>
#include "weather_forecast.h"
#include "config.h"
#include "weather.h"
#include "icons.h"
#include "steps.h"

static Layer *s_forecast_top_layer = NULL;
static Layer *s_forecast_bottom_layer = NULL;
static AppTimer *s_hide_timer = NULL;

// Slide animation state
static PropertyAnimation *s_top_anim = NULL;
static PropertyAnimation *s_bottom_anim = NULL;
static bool s_is_visible = false;
static bool s_is_animating = false;
static GRect s_screen_bounds;

// Forecast data
ForecastSlot s_forecast[NUM_FORECAST_SLOTS] = {
  { .temperature = 0, .condition_code = -1 },
  { .temperature = 0, .condition_code = -1 },
  { .temperature = 0, .condition_code = -1 }
};

// Forecast icons (drawn in code, see icons.c)
static WeatherIcon s_forecast_icons[NUM_FORECAST_SLOTS];

// Temperature label buffers
static char s_forecast_temp_buffers[NUM_FORECAST_SLOTS][10];

// Forecast labels: now, tomorrow, day after
static const char *s_hour_labels[NUM_FORECAST_SLOTS] = { "Now", "+1d", "+2d" };

// Hourly graph data (12 hours)
int s_hourly_temps[NUM_HOURLY_POINTS] = {0};
int s_hourly_precip[NUM_HOURLY_POINTS] = {0};
bool s_hourly_data_available = false;

#if defined(PBL_LARGE_DISPLAY)
  #define FORECAST_ICON_SIZE 30
#else
  #define FORECAST_ICON_SIZE 20
#endif

// Returns auto-hide delay in ms, or 0 for "forever" (no auto-hide).
static int forecast_display_ms(void) {
  switch (s_weather_forecast_duration) {
    case 0: return 5000;
    case 1: return 10000;
    case 3: return 15000;
    case 4: return 30000;
    case 2:
    default: return 0;
  }
}

void weather_forecast_update_icons() {
  for (int i = 0; i < NUM_FORECAST_SLOTS; i++) {
    bool force_day = (i > 0); // +1d and +2d are always day icons
    s_forecast_icons[i] = weather_icon_for_code(s_forecast[i].condition_code,
                                                force_day || s_is_day == 1);

    const char *unit = s_temperature_unit == 1 ? "F" : "C";
    snprintf(s_forecast_temp_buffers[i], sizeof(s_forecast_temp_buffers[i]),
             "%d°%s", s_forecast[i].temperature, unit);
  }
}

// Parse comma-separated integers into an array, returns count parsed
static int parse_csv_ints(const char *csv, int *out, int max_count) {
  int count = 0;
  const char *p = csv;
  while (*p && count < max_count) {
    // Parse sign and digits
    int neg = 0;
    if (*p == '-') { neg = 1; p++; }
    int val = 0;
    while (*p >= '0' && *p <= '9') {
      val = val * 10 + (*p - '0');
      p++;
    }
    out[count++] = neg ? -val : val;
    if (*p == ',') p++;
  }
  return count;
}

void weather_forecast_parse_hourly_temps(const char *csv) {
  if (csv && csv[0]) {
    parse_csv_ints(csv, s_hourly_temps, NUM_HOURLY_POINTS);
    s_hourly_data_available = true;
  }
  weather_forecast_save_data();
}

void weather_forecast_parse_hourly_precip(const char *csv) {
  if (csv && csv[0]) {
    parse_csv_ints(csv, s_hourly_precip, NUM_HOURLY_POINTS);
  }
  weather_forecast_save_data();
}

void weather_forecast_save_data() {
  persist_write_data(PERSIST_KEY_FORECAST_DATA, s_forecast, sizeof(s_forecast));
  persist_write_data(PERSIST_KEY_HOURLY_TEMPS, s_hourly_temps, sizeof(s_hourly_temps));
  persist_write_data(PERSIST_KEY_HOURLY_PRECIP, s_hourly_precip, sizeof(s_hourly_precip));
  persist_write_bool(PERSIST_KEY_HOURLY_DATA_AVAILABLE, s_hourly_data_available);
  APP_LOG(APP_LOG_LEVEL_DEBUG, "Saved forecast data to storage");
}

void weather_forecast_load_data() {
  if (persist_exists(PERSIST_KEY_FORECAST_DATA)) {
    persist_read_data(PERSIST_KEY_FORECAST_DATA, s_forecast, sizeof(s_forecast));
    APP_LOG(APP_LOG_LEVEL_DEBUG, "Loaded forecast data from storage");
  }
  if (persist_exists(PERSIST_KEY_HOURLY_TEMPS)) {
    persist_read_data(PERSIST_KEY_HOURLY_TEMPS, s_hourly_temps, sizeof(s_hourly_temps));
    APP_LOG(APP_LOG_LEVEL_DEBUG, "Loaded hourly temps from storage");
  }
  if (persist_exists(PERSIST_KEY_HOURLY_PRECIP)) {
    persist_read_data(PERSIST_KEY_HOURLY_PRECIP, s_hourly_precip, sizeof(s_hourly_precip));
    APP_LOG(APP_LOG_LEVEL_DEBUG, "Loaded hourly precip from storage");
  }
  if (persist_exists(PERSIST_KEY_HOURLY_DATA_AVAILABLE)) {
    s_hourly_data_available = persist_read_bool(PERSIST_KEY_HOURLY_DATA_AVAILABLE);
    APP_LOG(APP_LOG_LEVEL_DEBUG, "Loaded hourly data available from storage");
  }
  weather_forecast_update_icons();
}

// Draw text with a 1px outline (background color border, then foreground in center)
static void draw_outlined_text(GContext *ctx, const char *text, GFont font,
                               GRect rect, GTextOverflowMode overflow,
                               GTextAlignment alignment, GColor fg_color) {
  GColor outline_color = get_background_color();
  graphics_context_set_text_color(ctx, outline_color);
  // Draw outline: 4 offsets
  graphics_draw_text(ctx, text, font, GRect(rect.origin.x - 1, rect.origin.y, rect.size.w, rect.size.h), overflow, alignment, NULL);
  graphics_draw_text(ctx, text, font, GRect(rect.origin.x + 1, rect.origin.y, rect.size.w, rect.size.h), overflow, alignment, NULL);
  graphics_draw_text(ctx, text, font, GRect(rect.origin.x, rect.origin.y - 1, rect.size.w, rect.size.h), overflow, alignment, NULL);
  graphics_draw_text(ctx, text, font, GRect(rect.origin.x, rect.origin.y + 1, rect.size.w, rect.size.h), overflow, alignment, NULL);
  // Draw center text
  graphics_context_set_text_color(ctx, fg_color);
  graphics_draw_text(ctx, text, font, rect, overflow, alignment, NULL);
}

// Draw the mesh dot grid pattern within a rect area
#define MESH_GRID_SIZE 8
static void draw_mesh_pattern(GContext *ctx, GRect area) {
  if (!s_enable_mesh) return;
  GColor frame_color = get_text_color();
  graphics_context_set_stroke_color(ctx, frame_color);
  graphics_context_set_stroke_width(ctx, 1);
  for (int y = area.origin.y; y < area.origin.y + area.size.h; y += MESH_GRID_SIZE) {
    for (int x = area.origin.x; x < area.origin.x + area.size.w; x += MESH_GRID_SIZE) {
      graphics_draw_line(ctx, GPoint(x, y), GPoint(x, y));
    }
  }
}

#if defined(PBL_ROUND)
static void draw_round_border(Layer *layer, GContext *ctx);
static void draw_hourly_graph_round(Layer *layer, GContext *ctx, GColor text_color);
static void draw_daily_forecast_round(Layer *layer, GContext *ctx, GColor text_color);

static int isqrt(int n) {
  if (n <= 0) return 0;
  int x = n, y = (x + 1) / 2;
  while (y < x) { x = y; y = (x + n / x) / 2; }
  return x;
}

// Half width of the area inside the bezel border ring at screen row
// screen_y (the ring is drawn at radius w/2 - 2 with stroke 3, so its inner
// edge is at w/2 - 4).
static int round_inner_half_width(int screen_y) {
  int r = s_screen_bounds.size.w / 2 - 4;
  int dy = screen_y - s_screen_bounds.size.h / 2;
  return dy >= r || dy <= -r ? 0 : isqrt(r * r - dy * dy);
}

// Shrinks a full-width separator line so it ends inside the border ring
// (3px stroke has round caps, hence the extra 2px)
static void round_clip_line(Layer *layer, int local_y, int *x_start, int *x_end) {
  int half = round_inner_half_width(layer_get_frame(layer).origin.y + local_y) - 2;
  int cx = s_screen_bounds.size.w / 2;
  if (*x_start < cx - half) *x_start = cx - half;
  if (*x_end > cx + half) *x_end = cx + half;
}
#endif

static void draw_forecast_top(Layer *layer, GContext *ctx) {
  GRect bounds = layer_get_bounds(layer);

  // Background
  graphics_context_set_fill_color(ctx, get_background_color());
  graphics_fill_rect(ctx, bounds, 0, GCornerNone);

  // Draw mesh grid pattern
  draw_mesh_pattern(ctx, bounds);

  // Draw separator line at the bottom edge
  GColor text_color = get_text_color();
  graphics_context_set_stroke_color(ctx, text_color);
  graphics_context_set_stroke_width(ctx, 3);
  int line_x_start = 0;
  int line_x_end = bounds.size.w;
  if (is_light_theme()) {
    int max_line_length = (int)(bounds.size.w * 0.8f);
    line_x_start = (bounds.size.w - max_line_length) / 2;
    line_x_end = line_x_start + max_line_length;
  }
#if defined(PBL_ROUND)
  round_clip_line(layer, bounds.size.h - 2, &line_x_start, &line_x_end);
#endif
  graphics_draw_line(ctx, GPoint(line_x_start, bounds.size.h - 2), GPoint(line_x_end, bounds.size.h - 2));

#if defined(PBL_ROUND)
  // Round: the hourly graph lives in the top bar (the 3-day forecast moves
  // to the bottom bar), see draw_hourly_graph_round()
  if (s_hourly_data_available) {
    draw_hourly_graph_round(layer, ctx, text_color);
  } else {
    graphics_context_set_text_color(ctx, text_color);
    graphics_draw_text(ctx, "No forecast data", fonts_get_system_font(FONT_KEY_GOTHIC_14),
                       GRect(4, bounds.size.h / 2 - 10, bounds.size.w - 8, 20),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
  }
  draw_round_border(layer, ctx);
  return;
#endif

  // Layout: 3 columns, each with hour label + icon on top + temperature below
  int col_width = bounds.size.w / NUM_FORECAST_SLOTS;

#if defined(PBL_LARGE_DISPLAY)
  int label_y = 2;
  int icon_y = 18;
  int temp_y = icon_y + FORECAST_ICON_SIZE + 1;
  GFont temp_font = fonts_get_system_font(FONT_KEY_GOTHIC_18);
  GFont label_font = fonts_get_system_font(FONT_KEY_GOTHIC_14);
#else
  int label_y = -4;
  int icon_y = 14;
  int temp_y = icon_y + FORECAST_ICON_SIZE;
  GFont temp_font = fonts_get_system_font(FONT_KEY_GOTHIC_14);
  GFont label_font = fonts_get_system_font(FONT_KEY_GOTHIC_14);
#endif

  for (int i = 0; i < NUM_FORECAST_SLOTS; i++) {
    int col_x = i * col_width;
    int center_x = col_x + col_width / 2;

    // Draw hour label (+3h, +6h, +9h)
    draw_outlined_text(ctx, s_hour_labels[i], label_font,
                       GRect(col_x, label_y, col_width, 16),
                       GTextOverflowModeTrailingEllipsis,
                       GTextAlignmentCenter, text_color);

    // Draw forecast icon
    draw_weather_icon(ctx, GPoint(center_x, icon_y + FORECAST_ICON_SIZE / 2),
                      s_forecast_icons[i], FORECAST_ICON_SIZE);

    // Draw temperature
    draw_outlined_text(ctx, s_forecast_temp_buffers[i], temp_font,
                       GRect(col_x, temp_y, col_width, 20),
                       GTextOverflowModeTrailingEllipsis,
                       GTextAlignmentCenter, text_color);
  }
}

#if defined(PBL_ROUND)
// The forecast bars are painted over the circular dark-theme border, so
// redraw the visible part of it (same geometry as draw_frame) in the bar.
static void draw_round_border(Layer *layer, GContext *ctx) {
  GRect frame = layer_get_frame(layer);
  if (step_ring_percent() >= 0) {
    draw_step_ring(ctx, GRect(-frame.origin.x, -frame.origin.y, s_screen_bounds.size.w, s_screen_bounds.size.h));
    return;
  }
  if (!(is_dark_theme() && s_dark_show_border)) return;
  GPoint center = GPoint(s_screen_bounds.size.w / 2 - frame.origin.x,
                         s_screen_bounds.size.h / 2 - frame.origin.y);
  graphics_context_set_stroke_color(ctx, get_text_color());
  graphics_context_set_stroke_width(ctx, 3);
  graphics_draw_circle(ctx, center, s_screen_bounds.size.w / 2 - 2);
}

// Hourly graph for round displays, shown in the top bar like on the round
// horizon face: today from 0:00 to 23:00 at fixed positions, rain bars
// rising from the separator line, the temperature as a line above them and
// a dashed line at "now". The top of the circle clips the outer hours,
// which are usually low night values anyway; the midday peak sits in the
// wide middle.
static void draw_hourly_graph_round(Layer *layer, GContext *ctx, GColor text_color) {
  GRect bounds = layer_get_bounds(layer);
  const int center_x = bounds.size.w / 2;
  const int x_left = bounds.size.w / 10;                 // x of 0:00
  const int x_right = bounds.size.w - bounds.size.w / 10; // x of 23:00
  const int step = (x_right - x_left) / (NUM_HOURLY_POINTS - 1);
  const int base_y = bounds.size.h - 4;  // just above the separator line
  const int rain_max = 40;               // height of a 100% rain bar
  const int temp_top = 34;
  const int temp_bottom = bounds.size.h - 26;
  #define GRAPH_X(h100) (x_left + ((x_right - x_left) * (h100)) / ((NUM_HOURLY_POINTS - 1) * 100))

  // Hour marks every 6 hours, standing on the separator line
  graphics_context_set_fill_color(ctx, text_color);
  for (int h = 0; h < NUM_HOURLY_POINTS; h += 6) {
    graphics_fill_rect(ctx, GRect(GRAPH_X(h * 100) - 1, base_y - 4, 2, 5), 0, GCornerNone);
  }

  // Rain bars
  graphics_context_set_fill_color(ctx, GColorLightGray);
  for (int h = 0; h < NUM_HOURLY_POINTS; h++) {
    int bar_h = s_hourly_precip[h] * rain_max / 100;
    if (bar_h <= 0) continue;
    graphics_fill_rect(ctx, GRect(GRAPH_X(h * 100) - step / 2 + 1, base_y - bar_h, step - 2, bar_h),
                       0, GCornerNone);
  }

  // Temperature scale (at least 4 degrees, so flat days stay flat)
  int tmin = s_hourly_temps[0], tmax = s_hourly_temps[0];
  for (int h = 1; h < NUM_HOURLY_POINTS; h++) {
    if (s_hourly_temps[h] < tmin) tmin = s_hourly_temps[h];
    if (s_hourly_temps[h] > tmax) tmax = s_hourly_temps[h];
  }
  int lo = tmin, hi = tmax;
  if (hi - lo < 4) { lo = (lo + hi) / 2 - 2; hi = lo + 4; }
  #define TEMP_Y(t) (temp_bottom - ((temp_bottom - temp_top) * ((t) - lo)) / (hi - lo))

  // Background halo first, so the line stays clear over the rain bars
  for (int pass = 0; pass < 2; pass++) {
    graphics_context_set_stroke_color(ctx, pass == 0 ? get_background_color() : text_color);
    graphics_context_set_stroke_width(ctx, pass == 0 ? 6 : 2);
    for (int h = 0; h < NUM_HOURLY_POINTS - 1; h++) {
      graphics_draw_line(ctx, GPoint(GRAPH_X(h * 100), TEMP_Y(s_hourly_temps[h])),
                              GPoint(GRAPH_X((h + 1) * 100), TEMP_Y(s_hourly_temps[h + 1])));
    }
  }

  // Now: dashed vertical line and a dot on the temperature line
  time_t now = time(NULL);
  struct tm *now_tm = localtime(&now);
  int now_h100 = now_tm->tm_hour * 100 + (now_tm->tm_min * 100) / 60;
  const int last_h100 = (NUM_HOURLY_POINTS - 1) * 100;
  if (now_h100 > last_h100) now_h100 = last_h100;
  int nx = GRAPH_X(now_h100);
  // 2px dashes with a background outline, so they stay visible over the
  // light gray rain bars and the mesh pattern
  graphics_context_set_fill_color(ctx, get_background_color());
  for (int y = temp_top - 6; y < base_y; y += 6) {
    graphics_fill_rect(ctx, GRect(nx - 2, y - 1, 4, 5), 0, GCornerNone);
  }
  graphics_context_set_fill_color(ctx, text_color);
  for (int y = temp_top - 6; y < base_y; y += 6) {
    graphics_fill_rect(ctx, GRect(nx - 1, y, 2, 3), 0, GCornerNone);
  }
  int h0 = now_h100 / 100;
  int h1 = h0 < NUM_HOURLY_POINTS - 1 ? h0 + 1 : h0;
  int f = now_h100 % 100;
  int now_y = TEMP_Y(s_hourly_temps[h0]) +
              ((TEMP_Y(s_hourly_temps[h1]) - TEMP_Y(s_hourly_temps[h0])) * f) / 100;
  graphics_context_set_fill_color(ctx, get_background_color());
  graphics_fill_circle(ctx, GPoint(nx, now_y), 5);
  graphics_context_set_fill_color(ctx, text_color);
  graphics_fill_circle(ctx, GPoint(nx, now_y), 3);
  #undef TEMP_Y
  #undef GRAPH_X

  // High / low readout at the top of the dome, above the curve
  char hilo[20];
  snprintf(hilo, sizeof(hilo), "%d° / %d°", tmax, tmin);
  draw_outlined_text(ctx, hilo, fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD),
                     GRect(center_x - 40, 10, 80, 16),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, text_color);
}

// 3-day forecast for round displays, shown in the bottom bar: the three
// slots sit on an arc that follows the bezel - the middle slot low down
// where the screen is narrow, the outer slots higher up and further out
// where the circle is wider. Each slot is an icon with a compact "Now 13°"
// line below.
static void draw_daily_forecast_round(Layer *layer, GContext *ctx, GColor text_color) {
  GRect bounds = layer_get_bounds(layer);
  static const int slot_dx[NUM_FORECAST_SLOTS] = { -60, 0, 60 };
  static const int slot_icon_y[NUM_FORECAST_SLOTS] = { 6, 28, 6 };
  const int slot_w = 60;
  GFont slot_font = fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD);
  const int center_x0 = bounds.size.w / 2;

  for (int i = 0; i < NUM_FORECAST_SLOTS; i++) {
    int center_x = center_x0 + slot_dx[i];
    int icon_y = slot_icon_y[i];

    draw_weather_icon(ctx, GPoint(center_x, icon_y + FORECAST_ICON_SIZE / 2),
                      s_forecast_icons[i], FORECAST_ICON_SIZE);

    // Temperature without unit to keep the line narrow
    char slot_text[16];
    snprintf(slot_text, sizeof(slot_text), "%s %d°", s_hour_labels[i], s_forecast[i].temperature);
    draw_outlined_text(ctx, slot_text, slot_font,
                       GRect(center_x - slot_w / 2, icon_y + FORECAST_ICON_SIZE - 2, slot_w, 22),
                       GTextOverflowModeTrailingEllipsis,
                       GTextAlignmentCenter, text_color);
  }
}
#endif

static void draw_forecast_bottom(Layer *layer, GContext *ctx) {
  GRect bounds = layer_get_bounds(layer);

  // Background
  graphics_context_set_fill_color(ctx, get_background_color());
  graphics_fill_rect(ctx, bounds, 0, GCornerNone);

  // Draw mesh grid pattern
  draw_mesh_pattern(ctx, bounds);

  // Draw separator line at the top edge
  GColor text_color = get_text_color();
  graphics_context_set_stroke_color(ctx, text_color);
  graphics_context_set_stroke_width(ctx, 3);
  int line_x_start = 0;
  int line_x_end = bounds.size.w;
  if (is_light_theme()) {
    int max_line_length = (int)(bounds.size.w * 0.8f);
    line_x_start = (bounds.size.w - max_line_length) / 2;
    line_x_end = line_x_start + max_line_length;
  }
#if defined(PBL_ROUND)
  round_clip_line(layer, 1, &line_x_start, &line_x_end);
#endif
  graphics_draw_line(ctx, GPoint(line_x_start, 1), GPoint(line_x_end, 1));

#if defined(PBL_ROUND)
  draw_daily_forecast_round(layer, ctx, text_color);
  draw_round_border(layer, ctx);
  return;
#endif

  if (!s_hourly_data_available) {
    graphics_context_set_text_color(ctx, text_color);
    GFont font = fonts_get_system_font(FONT_KEY_GOTHIC_14);
    graphics_draw_text(ctx, "No forecast data",
                       font,
                       GRect(4, bounds.size.h / 2 - 10, bounds.size.w - 8, 20),
                       GTextOverflowModeTrailingEllipsis,
                       GTextAlignmentCenter, NULL);
    return;
  }

  // Graph area with margins
  const int margin_left = 4;
  const int margin_right = 4;
  const int margin_top = 8;
  const int margin_bottom = 2;
  const int graph_x = margin_left;
  const int graph_w = bounds.size.w - margin_left - margin_right;
  const int graph_y = margin_top;
  const int graph_h = bounds.size.h - margin_top - margin_bottom;

  // Find temp min/max for scaling
  int temp_min = s_hourly_temps[0];
  int temp_max = s_hourly_temps[0];
  for (int i = 1; i < NUM_HOURLY_POINTS; i++) {
    if (s_hourly_temps[i] < temp_min) temp_min = s_hourly_temps[i];
    if (s_hourly_temps[i] > temp_max) temp_max = s_hourly_temps[i];
  }
  // Ensure at least some range so we don't divide by zero
  if (temp_max == temp_min) { temp_max = temp_min + 1; }

  int col_w = graph_w / NUM_HOURLY_POINTS;
  int graph_offset = (graph_w - col_w * NUM_HOURLY_POINTS) / 2;
  const int gx = graph_x + graph_offset;

  // Get current hour for positioning markers
  time_t now = time(NULL);
  struct tm *now_tm = localtime(&now);
  int current_hour = now_tm->tm_hour;


  // Draw precipitation bars (filled from bottom, height = precip% of graph_h)
  for (int i = 0; i < NUM_HOURLY_POINTS; i++) {
    if (s_hourly_precip[i] <= 0) continue;
    int bar_h = (s_hourly_precip[i] * graph_h) / 100;
    if (bar_h < 1) bar_h = 1;
    int bar_x = gx + i * col_w;
    int bar_y = graph_y + graph_h - bar_h;

    // Use gray for precipitation bars
    graphics_context_set_fill_color(ctx, GColorLightGray);
    graphics_fill_rect(ctx, GRect(bar_x + 1, bar_y, col_w - 2, bar_h), 0, GCornerNone);
  }

  // Draw temperature line graph on top
  graphics_context_set_stroke_color(ctx, text_color);
  graphics_context_set_stroke_width(ctx, 2);

  for (int i = 0; i < NUM_HOURLY_POINTS - 1; i++) {
    int x1 = gx + i * col_w + col_w / 2;
    int y1 = graph_y + graph_h - ((s_hourly_temps[i] - temp_min) * graph_h / (temp_max - temp_min));
    int x2 = gx + (i + 1) * col_w + col_w / 2;
    int y2 = graph_y + graph_h - ((s_hourly_temps[i + 1] - temp_min) * graph_h / (temp_max - temp_min));
    graphics_draw_line(ctx, GPoint(x1, y1), GPoint(x2, y2));
  }

  // Draw "now" dashed line at current hour position (on top of everything)
  {
    int now_x = gx + current_hour * col_w + col_w / 2;
    graphics_context_set_stroke_color(ctx, text_color);
    graphics_context_set_stroke_width(ctx, 1);
    for (int dy = graph_y; dy < graph_y + graph_h; dy += 4) {
      graphics_draw_line(ctx, GPoint(now_x, dy), GPoint(now_x, dy + 1));
    }
  }

  // Draw min/max temp labels on right y-axis
  GFont label_font = fonts_get_system_font(FONT_KEY_GOTHIC_14);
  char min_buf[8], max_buf[8];
  snprintf(min_buf, sizeof(min_buf), "%d°", temp_min);
  snprintf(max_buf, sizeof(max_buf), "%d°", temp_max);

  // Max at top-right
  draw_outlined_text(ctx, max_buf, label_font,
                     GRect(bounds.size.w - 30, graph_y - 2, 28, 16),
                     GTextOverflowModeTrailingEllipsis,
                     GTextAlignmentRight, text_color);
  // Min at bottom-right
  draw_outlined_text(ctx, min_buf, label_font,
                     GRect(bounds.size.w - 30, graph_y + graph_h - 14, 28, 16),
                     GTextOverflowModeTrailingEllipsis,
                     GTextAlignmentRight, text_color);

  // Draw precipitation scale labels on left y-axis (0% to 100%)
  // 100% at top-left
  draw_outlined_text(ctx, "100%", label_font,
                     GRect(2, graph_y - 2, 32, 16),
                     GTextOverflowModeTrailingEllipsis,
                     GTextAlignmentLeft, text_color);
  // 0% at bottom-left
  draw_outlined_text(ctx, "0%", label_font,
                     GRect(2, graph_y + graph_h - 14, 32, 16),
                     GTextOverflowModeTrailingEllipsis,
                     GTextAlignmentLeft, text_color);
}

static void hide_timer_callback(void *data);
static void save_forecast_visible(bool visible);

// Helper to cancel running animations
static void cancel_animations() {
  if (s_top_anim) {
    animation_unschedule((Animation *)s_top_anim);
    property_animation_destroy(s_top_anim);
    s_top_anim = NULL;
  }
  if (s_bottom_anim) {
    animation_unschedule((Animation *)s_bottom_anim);
    property_animation_destroy(s_bottom_anim);
    s_bottom_anim = NULL;
  }
  s_is_animating = false;
}

// Get the hidden/visible frame positions for each layer.
// The bars end exactly on the time separator lines (screen center
// -/+ TIME_LINE_OFFSET) so their own separator line, drawn 3px wide, covers
// the time line pixel for pixel.
static int top_bar_height() {
  // separator drawn at local y = height - 2, i.e. on line_y_upper
  return s_screen_bounds.size.h / 2 - TIME_LINE_OFFSET + 2;
}
static int bottom_bar_y() {
  // separator drawn at local y = 1, i.e. on line_y_lower
  return s_screen_bounds.size.h / 2 + TIME_LINE_OFFSET - 1;
}
static GRect top_hidden_frame() {
  return GRect(0, -top_bar_height(), s_screen_bounds.size.w, top_bar_height());
}
static GRect top_visible_frame() {
  return GRect(0, 0, s_screen_bounds.size.w, top_bar_height());
}
static GRect bottom_hidden_frame() {
  return GRect(0, s_screen_bounds.size.h, s_screen_bounds.size.w, s_screen_bounds.size.h - bottom_bar_y());
}
static GRect bottom_visible_frame() {
  return GRect(0, bottom_bar_y(), s_screen_bounds.size.w, s_screen_bounds.size.h - bottom_bar_y());
}

static void anim_show_stopped(Animation *animation, bool finished, void *context) {
  s_is_animating = false;
  s_top_anim = NULL;
  s_bottom_anim = NULL;
  // Schedule auto-hide after display duration (unless "forever")
  int display_ms = forecast_display_ms();
  if (display_ms > 0) {
    s_hide_timer = app_timer_register(display_ms, hide_timer_callback, NULL);
  }
}

static void anim_hide_stopped(Animation *animation, bool finished, void *context) {
  s_is_animating = false;
  s_is_visible = false;
  s_top_anim = NULL;
  s_bottom_anim = NULL;
}

static void animate_slide(bool show) {
  cancel_animations();

  GRect top_to = show ? top_visible_frame() : top_hidden_frame();
  GRect bot_to = show ? bottom_visible_frame() : bottom_hidden_frame();

  if (s_enable_animations == 0) {
    // Animations disabled - snap straight to the target position
    layer_set_frame(s_forecast_top_layer, top_to);
    layer_set_frame(s_forecast_bottom_layer, bot_to);
    layer_mark_dirty(s_forecast_top_layer);
    layer_mark_dirty(s_forecast_bottom_layer);
    if (show) {
      anim_show_stopped(NULL, true, NULL);
    } else {
      anim_hide_stopped(NULL, true, NULL);
    }
    return;
  }

  GRect top_from = show ? top_hidden_frame() : top_visible_frame();
  GRect bot_from = show ? bottom_hidden_frame() : bottom_visible_frame();

  s_top_anim = property_animation_create_layer_frame(s_forecast_top_layer, &top_from, &top_to);
  s_bottom_anim = property_animation_create_layer_frame(s_forecast_bottom_layer, &bot_from, &bot_to);

  animation_set_duration((Animation *)s_top_anim, WEATHER_FORECAST_ANIM_DURATION_MS);
  animation_set_duration((Animation *)s_bottom_anim, WEATHER_FORECAST_ANIM_DURATION_MS);
  animation_set_curve((Animation *)s_top_anim, AnimationCurveEaseInOut);
  animation_set_curve((Animation *)s_bottom_anim, AnimationCurveEaseInOut);

  AnimationHandlers handlers = {
    .stopped = show ? anim_show_stopped : anim_hide_stopped
  };
  // Only set handler on one animation (they run in parallel)
  animation_set_handlers((Animation *)s_top_anim, handlers, NULL);

  s_is_animating = true;
  animation_schedule((Animation *)s_top_anim);
  animation_schedule((Animation *)s_bottom_anim);
}

static void hide_timer_callback(void *data) {
  s_hide_timer = NULL;
  animate_slide(false);
  save_forecast_visible(false);
}

void weather_forecast_init(Layer *window_layer, GRect bounds) {
  s_screen_bounds = bounds;

  // Top bar: start off-screen above
  s_forecast_top_layer = layer_create(top_hidden_frame());
  layer_set_update_proc(s_forecast_top_layer, draw_forecast_top);
  layer_add_child(window_layer, s_forecast_top_layer);

  // Bottom bar: start off-screen below
  s_forecast_bottom_layer = layer_create(bottom_hidden_frame());
  layer_set_update_proc(s_forecast_bottom_layer, draw_forecast_bottom);
  layer_add_child(window_layer, s_forecast_bottom_layer);

  weather_forecast_load_data();

  // Restore previous visible state (not if disabled)
  if (s_weather_forecast_flick_mode != 0 && persist_exists(PERSIST_KEY_WEATHER_FORECAST_VISIBLE)
      && persist_read_bool(PERSIST_KEY_WEATHER_FORECAST_VISIBLE)) {
    // Show immediately without animation
    layer_set_frame(s_forecast_top_layer, top_visible_frame());
    layer_set_frame(s_forecast_bottom_layer, bottom_visible_frame());
    s_is_visible = true;

    // Schedule auto-hide if not "forever"
    int display_ms = forecast_display_ms();
    if (display_ms > 0) {
      s_hide_timer = app_timer_register(display_ms, hide_timer_callback, NULL);
    }
  }
}

void weather_forecast_deinit() {
  cancel_animations();
  if (s_hide_timer) {
    app_timer_cancel(s_hide_timer);
    s_hide_timer = NULL;
  }
  if (s_forecast_top_layer) {
    layer_destroy(s_forecast_top_layer);
    s_forecast_top_layer = NULL;
  }
  if (s_forecast_bottom_layer) {
    layer_destroy(s_forecast_bottom_layer);
    s_forecast_bottom_layer = NULL;
  }
}

static void save_forecast_visible(bool visible) {
  persist_write_bool(PERSIST_KEY_WEATHER_FORECAST_VISIBLE, visible);
}

void weather_forecast_show() {
  // Ignore flicks while the bars slide. Restarting the animation would leave
  // the first hide timer running, which later flashes the bars up once more.
  if (s_is_animating) return;

  // If visible, dismiss
  if (s_is_visible) {
    if (s_hide_timer) {
      app_timer_cancel(s_hide_timer);
      s_hide_timer = NULL;
    }
    animate_slide(false);
    save_forecast_visible(false);
    return;
  }

  // Cancel any ongoing hide timer
  if (s_hide_timer) {
    app_timer_cancel(s_hide_timer);
    s_hide_timer = NULL;
  }

  s_is_visible = true;
  animate_slide(true);
  save_forecast_visible(true);
}

bool weather_forecast_is_visible() {
  return s_is_visible && !layer_get_hidden(s_forecast_top_layer);
}

// Hides a forecast that stays until it is dismissed, without dismissing it.
// One that was opened for a few seconds may finish.
void weather_forecast_set_calm(bool calm) {
  bool hidden = calm && forecast_display_ms() == 0;
  layer_set_hidden(s_forecast_top_layer, hidden);
  layer_set_hidden(s_forecast_bottom_layer, hidden);
}
