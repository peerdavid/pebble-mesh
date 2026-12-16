#pragma once

#include <pebble.h>
#include "config.h"

// Icons drawn in code, in the style of the original PebbleOS timeline icons
// (same as the round horizon watchface): outlines in the text color, shapes
// filled with the background color.

typedef uint8_t WeatherIcon;   // an IconId of weather_icons.h

// Weather icon for a WMO condition code (-1 = no data yet)
WeatherIcon weather_icon_for_code(int code, bool day);

// Draws a weather icon about `size` pixels big, centered on `center`
void draw_weather_icon(GContext *ctx, GPoint center, WeatherIcon icon, int size);

// The PebbleOS Activity shoe, centered in `box`, filled from the left with
// light gray up to `permille` / 1000
void draw_shoe_icon(GContext *ctx, GRect box, int permille);

// The PebbleOS heart, centered in `box`
void draw_heart_icon(GContext *ctx, GRect box);

// Calendar page with two binder rings, centered in `box` (the day number is
// a text layer on top)
void draw_calendar_icon(GContext *ctx, GRect box);

// A watch with a cross (phone disconnected), centered in `box`
void draw_disconnect_icon(GContext *ctx, GRect box);

// Small filled crescent (Quiet Time is on), centered in `box`
void draw_quiet_time_icon(GContext *ctx, GRect box);

// Small bell (next alarm) with its top left corner at `origin`. With
// `fill_inside` the inside of the bell is filled as well (for an outline).
#define ALARM_ICON_WIDTH 15
#define ALARM_ICON_HEIGHT 16
void draw_alarm_icon(GContext *ctx, GPoint origin, GColor color, bool fill_inside);

// Classic Pebble battery, centered in `box`, filled with light gray up to
// `percent`
void draw_battery_icon(GContext *ctx, GRect box, int percent);
