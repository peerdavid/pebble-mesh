#include "icons.h"
#include "weather_icons.h"

#define ICON_MAX_POINTS 16

static GColor icon_fg(void) { return get_text_color(); }

// Fill of the icon shapes. On a dithered gray background (BW platforms) use
// GColorLightGray as well: the firmware dithers it with the same
// screen-aligned pattern, so the shapes blend into the background.
static GColor icon_bg(void) {
  return is_bw_gray_background() ? GColorLightGray : get_background_color();
}

// Progress fill of the shoe and the battery: the text color, so it is as
// visible as the text on any background color
static GColor progress_color(void) { return get_text_color(); }

WeatherIcon weather_icon_for_code(int code, bool day) {
  if (code < 0) return ICON_GENERIC;
  switch (code) {
    case 0:                               return day ? ICON_SUNNY : ICON_MOON;
    case 1: case 2:                       return day ? ICON_PARTLY_DAY : ICON_PARTLY_NIGHT;
    case 3:                               return ICON_CLOUDY;
    case 45: case 48:                     return ICON_FOG;
    case 51: case 53: case 61: case 80:   return ICON_LIGHT_RAIN;
    case 55: case 63: case 65: case 81: case 82: return ICON_HEAVY_RAIN;
    case 56: case 57: case 66: case 67:   return ICON_SLEET;
    case 71: case 73: case 77: case 85:   return ICON_LIGHT_SNOW;
    case 75: case 86:                     return ICON_HEAVY_SNOW;
    case 95: case 96: case 99:            return ICON_THUNDER;
  }
  return ICON_CLOUDY;
}

// ---------------------------------------------------------------------------
// Shape drawing (scaled by k percent of the design size)
// ---------------------------------------------------------------------------

static int scale(int v, int k) { return (v * k + (v >= 0 ? 50 : -50)) / 100; }

// Stroke width at scale k: grows with the icon, but at most 3px so the big
// icons don't get heavy
static int stroke_width(int w, int k) {
  int s = scale(w, k);
  if (s < 1) s = 1;
  if (w > 1 && s > 3) s = 3;
  return s;
}

static void fill_polygon(GContext *ctx, GPoint *points, int num_points, GColor color) {
  if (num_points < 3) return;
  GPathInfo info = { .num_points = num_points, .points = points };
  GPath *path = gpath_create(&info);
  if (!path) return;
  graphics_context_set_fill_color(ctx, color);
  gpath_draw_filled(ctx, path);
  gpath_destroy(path);
}

static void outline_polygon(GContext *ctx, GPoint *points, int num_points, int width, GColor color) {
  if (num_points < 2) return;
  GPathInfo info = { .num_points = num_points, .points = points };
  GPath *path = gpath_create(&info);
  if (!path) return;
  graphics_context_set_stroke_color(ctx, color);
  graphics_context_set_stroke_width(ctx, width);
  gpath_draw_outline(ctx, path);
  gpath_destroy(path);
}

// Straight horizontal / vertical strokes are filled as exact rectangles (a
// thick line without antialiasing gets blobby round caps, which turns the
// short snowflake and drizzle strokes into dots). Like the SVG: w wide, and
// each end extended by w/2 for the cap.
static void icon_line(GContext *ctx, GPoint a, GPoint b, int w, GColor color) {
  if (a.x == b.x || a.y == b.y) {
    int x0 = a.x < b.x ? a.x : b.x, x1 = a.x < b.x ? b.x : a.x;
    int y0 = a.y < b.y ? a.y : b.y, y1 = a.y < b.y ? b.y : a.y;
    int cap = w / 2;
    GRect r = (a.x == b.x) ? GRect(x0 - cap, y0 - cap, w, y1 - y0 + 2 * cap)
                           : GRect(x0 - cap, y0 - cap, x1 - x0 + 2 * cap, w);
    graphics_context_set_fill_color(ctx, color);
    graphics_fill_rect(ctx, r, 0, GCornerNone);
  } else {
    graphics_context_set_stroke_color(ctx, color);
    graphics_context_set_stroke_width(ctx, w);
    graphics_draw_line(ctx, a, b);
  }
}

static int shape_points(const IconShape *s, GPoint o, int k, GPoint *pts) {
  int n = s->n < ICON_MAX_POINTS ? s->n : ICON_MAX_POINTS;
  for (int i = 0; i < n; i++) {
    pts[i] = GPoint(o.x + scale(s->pts[i].x, k), o.y + scale(s->pts[i].y, k));
  }
  return n;
}

static void draw_shape(GContext *ctx, const IconShape *s, GPoint o, int k) {
  GPoint pts[ICON_MAX_POINTS];
  int n = shape_points(s, o, k, pts);
  int w = stroke_width(s->width, k);
  if (s->kind == K_POLY) {
    fill_polygon(ctx, pts, n, icon_bg());
    outline_polygon(ctx, pts, n, w, icon_fg());
  } else {
    for (int i = 0; i + 1 < n; i++) {
      icon_line(ctx, pts[i], pts[i + 1], w, icon_fg());
    }
  }
}

// ---------------------------------------------------------------------------
// Weather icons
// ---------------------------------------------------------------------------

void draw_weather_icon(GContext *ctx, GPoint center, WeatherIcon icon, int size) {
  if (icon >= ICON_COUNT) icon = ICON_GENERIC;
  // The 50px design for big icons; smaller ones scale the 25px design, which
  // keeps its bold strokes (the drops and flakes of the 50px icon scaled
  // down turn into specks)
  bool large = size >= 40;
  const IconDef *d = &s_icons[icon][large ? 1 : 0];
  int design = large ? 50 : 25;
  int k = (size * 100) / design;

  GPoint o = GPoint(center.x - scale(d->x0 + d->x1, k) / 2,
                    center.y - scale(d->y0 + d->y1, k) / 2);
  // The 50px icons at their design size are crisp pixel art; scaled ones
  // look better antialiased
  graphics_context_set_antialiased(ctx, k != 100);
  // Rays and drops first, so sun and clouds sit on top of them
  for (int pass = 0; pass < 2; pass++) {
    for (int i = 0; i < d->n; i++) {
      int g = d->shapes[i].group;
      bool behind = g == G_RAYS || g == G_FALL;
      if (behind != (pass == 0)) continue;
      draw_shape(ctx, &d->shapes[i], o, k);
    }
  }
  graphics_context_set_antialiased(ctx, true);
}

// ---------------------------------------------------------------------------
// Shoe
// ---------------------------------------------------------------------------

// The Activity shoe of PebbleOS (pebble-dev/iconography, Apache-2.0), in a
// 17x11 design grid; 1px detail lines so they stay apart
static const GPoint s_shoe_body[]  = { {1, 1}, {1, 10}, {16, 10}, {16, 7}, {12, 5}, {10, 4}, {7, 1}, {4, 3} };
static const GPoint s_shoe_sole[]  = { {2, 7}, {5, 7}, {6, 8}, {11, 8} };
static const GPoint s_shoe_lace1[] = { {8, 4}, {9, 3} };
static const GPoint s_shoe_lace2[] = { {10, 6}, {11, 5} };
static const IconShape s_shoe_details[] = {
  { K_LINE, G_STATIC, 1, 4, s_shoe_sole },
  { K_LINE, G_STATIC, 1, 2, s_shoe_lace1 },
  { K_LINE, G_STATIC, 1, 2, s_shoe_lace2 },
};
#define SHOE_W 17
#define SHOE_H 11
#define SHOE_BODY_POINTS 8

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

// Draws a line of the shoe: up to x_limit in the background color (on top of the
// progress fill), behind it in the icon color. All of them run left to right.
static void draw_shoe_detail(GContext *ctx, const IconShape *s, GPoint o, int k, int x_limit) {
  GPoint pts[ICON_MAX_POINTS];
  int n = shape_points(s, o, k, pts);
  int w = stroke_width(s->width, k);
  for (int i = 0; i + 1 < n; i++) {
    GPoint a = pts[i], b = pts[i + 1];
    if (b.x <= x_limit) {
      icon_line(ctx, a, b, w, get_background_color());
    } else if (a.x >= x_limit) {
      icon_line(ctx, a, b, w, icon_fg());
    } else {
      GPoint split = GPoint(x_limit, a.y + (b.y - a.y) * (x_limit - a.x) / (b.x - a.x));
      icon_line(ctx, split, b, w, icon_fg());
      icon_line(ctx, a, split, w, get_background_color());
    }
  }
}

void draw_shoe_icon(GContext *ctx, GRect box, int permille) {
#if defined(PBL_LARGE_DISPLAY)
  const int k = 200;
#else
  const int k = 150;
#endif
  GPoint o = GPoint(box.origin.x + (box.size.w - scale(SHOE_W, k)) / 2,
                    box.origin.y + (box.size.h - scale(SHOE_H, k)) / 2);

  GPoint body[SHOE_BODY_POINTS];
  for (int i = 0; i < SHOE_BODY_POINTS; i++) {
    body[i] = GPoint(o.x + scale(s_shoe_body[i].x, k), o.y + scale(s_shoe_body[i].y, k));
  }

  // Shoe interior: plain background (hides the mesh inside the shoe only)
  fill_polygon(ctx, body, SHOE_BODY_POINTS, icon_bg());

  // Progress: the shoe filled from the left up to the reached share
  if (permille > 1000) permille = 1000;
  if (permille < 0) permille = 0;
  const int x_from = body[0].x;
  const int x_to = o.x + scale(16, k);
  const int x_limit = x_from + ((x_to - x_from) * permille) / 1000;
  if (permille > 0) {
    GPoint progress[2 * SHOE_BODY_POINTS];
    int n = clip_polygon_right(body, SHOE_BODY_POINTS, x_limit, progress);
    fill_polygon(ctx, progress, n, progress_color());
  }

  // Sole and laces, inverted where the fill covers them. The outline comes last,
  // so the inverted parts can't cut into it.
  for (unsigned i = 0; i < ARRAY_LENGTH(s_shoe_details); i++) {
    draw_shoe_detail(ctx, &s_shoe_details[i], o, k, x_limit);
  }
  outline_polygon(ctx, body, SHOE_BODY_POINTS, stroke_width(2, k), icon_fg());
}

// ---------------------------------------------------------------------------
// Heart
// ---------------------------------------------------------------------------

// The PebbleOS heart (pebble-dev/iconography) at 60%, in the shoe's design
// grid so both come out at the same weight
static const GPoint s_heart_body[] = { {7, 4}, {4, 1}, {1, 4}, {1, 8}, {7, 14}, {13, 8}, {13, 4}, {10, 1} };
#define HEART_W 14
#define HEART_H 15

void draw_heart_icon(GContext *ctx, GRect box) {
#if defined(PBL_LARGE_DISPLAY)
  const int k = 200;
#else
  const int k = 150;
#endif
  GPoint o = GPoint(box.origin.x + (box.size.w - scale(HEART_W, k)) / 2,
                    box.origin.y + (box.size.h - scale(HEART_H, k)) / 2);
  const IconShape body = { K_POLY, G_STATIC, 2, ARRAY_LENGTH(s_heart_body), s_heart_body };
  draw_shape(ctx, &body, o, k);
}

// ---------------------------------------------------------------------------
// Calendar
// ---------------------------------------------------------------------------

void draw_calendar_icon(GContext *ctx, GRect box) {
  // Same outline weight as the battery; the body leaves room for two digits
#if defined(PBL_LARGE_DISPLAY)
  const int bw = 38, bh = 32, border = 3, ring_w = 4, ring_h = 10;
#else
  const int bw = 28, bh = 24, border = 3, ring_w = 3, ring_h = 7;
#endif
  const int ring_up = ring_h - border - 1;   // how far the rings stick out
  GPoint o = GPoint(box.origin.x + (box.size.w - bw) / 2,
                    box.origin.y + (box.size.h - bh + ring_up) / 2);

  // Interior: plain background (hides the mesh behind the day number)
  graphics_context_set_fill_color(ctx, icon_bg());
  graphics_fill_rect(ctx, GRect(o.x, o.y, bw, bh), 0, GCornerNone);

  graphics_context_set_fill_color(ctx, icon_fg());
  graphics_fill_rect(ctx, GRect(o.x, o.y, bw, border), 0, GCornerNone);
  graphics_fill_rect(ctx, GRect(o.x, o.y + bh - border, bw, border), 0, GCornerNone);
  graphics_fill_rect(ctx, GRect(o.x, o.y, border, bh), 0, GCornerNone);
  graphics_fill_rect(ctx, GRect(o.x + bw - border, o.y, border, bh), 0, GCornerNone);

  // The two binder rings, standing up through the top edge
  int ring_dx = bw / 4;
  graphics_fill_rect(ctx, GRect(o.x + ring_dx - ring_w / 2, o.y - ring_up, ring_w, ring_h), 0, GCornerNone);
  graphics_fill_rect(ctx, GRect(o.x + bw - ring_dx - (ring_w + 1) / 2, o.y - ring_up, ring_w, ring_h),
                     0, GCornerNone);
}

// ---------------------------------------------------------------------------
// Disconnect
// ---------------------------------------------------------------------------

// A watch with a cross next to it (phone not connected), in the shoe's
// design grid so both come out at the same weight
static const GPoint s_disc_strap_top[] = { {3, 5}, {3, 1}, {7, 1}, {7, 5} };
static const GPoint s_disc_strap_bottom[] = { {3, 13}, {3, 17}, {7, 17}, {7, 13} };
static const GPoint s_disc_case[] = { {1, 7}, {3, 5}, {7, 5}, {9, 7}, {9, 11}, {7, 13}, {3, 13}, {1, 11} };
static const GPoint s_disc_cross1[] = { {12, 6}, {18, 12} };
static const GPoint s_disc_cross2[] = { {18, 6}, {12, 12} };
static const IconShape s_disc_shapes[] = {
  { K_POLY, G_STATIC, 2, 4, s_disc_strap_top },
  { K_POLY, G_STATIC, 2, 4, s_disc_strap_bottom },
  { K_POLY, G_STATIC, 2, 8, s_disc_case },
  { K_LINE, G_STATIC, 2, 2, s_disc_cross1 },
  { K_LINE, G_STATIC, 2, 2, s_disc_cross2 },
};
#define DISC_W 19
#define DISC_H 18

void draw_disconnect_icon(GContext *ctx, GRect box) {
#if defined(PBL_LARGE_DISPLAY)
  const int k = 200;
#else
  const int k = 150;
#endif
  GPoint o = GPoint(box.origin.x + (box.size.w - scale(DISC_W, k)) / 2,
                    box.origin.y + (box.size.h - scale(DISC_H, k)) / 2);
  for (unsigned i = 0; i < ARRAY_LENGTH(s_disc_shapes); i++) {
    draw_shape(ctx, &s_disc_shapes[i], o, k);
  }
}

// ---------------------------------------------------------------------------
// Quiet Time
// ---------------------------------------------------------------------------

void draw_quiet_time_icon(GContext *ctx, GRect box) {
  // Filled, so it can't be confused with the outlined moon of a clear night
#if defined(PBL_LARGE_DISPLAY)
  const int r = 8, cut_r = 7, cut_dx = 5, cut_dy = -3;
#else
  const int r = 6, cut_r = 5, cut_dx = 4, cut_dy = -2;
#endif
  GPoint c = grect_center_point(&box);
  // Plain background around it (hides the mesh)
  graphics_context_set_fill_color(ctx, icon_bg());
  graphics_fill_circle(ctx, c, r + 2);
  graphics_context_set_fill_color(ctx, icon_fg());
  graphics_fill_circle(ctx, c, r);
  graphics_context_set_fill_color(ctx, icon_bg());
  graphics_fill_circle(ctx, GPoint(c.x + cut_dx, c.y + cut_dy), cut_r);
}

// ---------------------------------------------------------------------------
// Next alarm
// ---------------------------------------------------------------------------

// The bell of the PebbleOS notifications (Generic_notification in
// pebble-dev/iconography), with a bigger, centered clapper. Pixel by pixel, as
// scaled paths get blurry at this size. One row per line, the leftmost pixel is
// the highest bit.
static const uint16_t s_alarm_rows[ALARM_ICON_HEIGHT] = {
  0x01C0,  // ......###......
  0x01C0,  // ......###......
  0x07F0,  // ....#######....
  0x0FF8,  // ...#########...
  0x0E38,  // ...###...###...
  0x0C18,  // ...##.....##...
  0x0C18,  // ...##.....##...
  0x1C1C,  // ..###.....###..
  0x380E,  // .###.......###.
  0x7F07,  // #######.....###
  0x6003,  // ##...........##
  0x7FFF,  // ###############
  0x7FFF,  // ###############
  0x03E0,  // .....#####.....
  0x03E0,  // .....#####.....
  0x01C0,  // ......###......
};

void draw_alarm_icon(GContext *ctx, GPoint origin, GColor color, bool fill_inside) {
  graphics_context_set_stroke_color(ctx, color);
  graphics_context_set_fill_color(ctx, color);
  for (int y = 0; y < ALARM_ICON_HEIGHT; y++) {
    for (int x = 0; x < ALARM_ICON_WIDTH; x++) {
      if (s_alarm_rows[y] & (1 << (ALARM_ICON_WIDTH - 1 - x))) {
        graphics_draw_pixel(ctx, GPoint(origin.x + x, origin.y + y));
      }
    }
  }
  if (fill_inside) {
    graphics_fill_rect(ctx, GRect(origin.x + 4, origin.y + 3, 7, 6), 0, GCornerNone);
    graphics_fill_rect(ctx, GRect(origin.x + 2, origin.y + 8, 11, 4), 0, GCornerNone);
  }
}

// ---------------------------------------------------------------------------
// Battery
// ---------------------------------------------------------------------------

void draw_battery_icon(GContext *ctx, GRect box, int percent) {
#if defined(PBL_LARGE_DISPLAY)
  const int bw = 32, bh = 20, border = 3, gap = 2, nub_w = 5;
#else
  const int bw = 24, bh = 15, border = 3, gap = 1, nub_w = 4;
#endif
  const int inset = border + gap;
  const int nub_h = bh - 2 * inset;
  GPoint o = GPoint(box.origin.x + (box.size.w - bw - nub_w) / 2,
                    box.origin.y + (box.size.h - bh) / 2);

  // Interior: plain background (hides the mesh inside the battery)
  graphics_context_set_fill_color(ctx, icon_bg());
  graphics_fill_rect(ctx, GRect(o.x, o.y, bw, bh), 0, GCornerNone);

  // Body outline and nub
  graphics_context_set_fill_color(ctx, icon_fg());
  graphics_fill_rect(ctx, GRect(o.x, o.y, bw, border), 0, GCornerNone);
  graphics_fill_rect(ctx, GRect(o.x, o.y + bh - border, bw, border), 0, GCornerNone);
  graphics_fill_rect(ctx, GRect(o.x, o.y, border, bh), 0, GCornerNone);
  graphics_fill_rect(ctx, GRect(o.x + bw - border, o.y, border, bh), 0, GCornerNone);
  graphics_fill_rect(ctx, GRect(o.x + bw, o.y + (bh - nub_h) / 2, nub_w, nub_h), 0, GCornerNone);

  // Level
  if (percent > 100) percent = 100;
  int inner = bw - 2 * inset;
  int level = (inner * percent + 50) / 100;
  if (percent > 0 && level < 1) level = 1;
  if (level > 0) {
    graphics_context_set_fill_color(ctx, progress_color());
    graphics_fill_rect(ctx, GRect(o.x + inset, o.y + inset, level, bh - 2 * inset), 0, GCornerNone);
  }
}
