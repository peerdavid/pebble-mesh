#ifndef WEATHER_H
#define WEATHER_H

#include <pebble.h>
#include "config.h"


/*
 * Definitions
 */

#if defined(PBL_LARGE_DISPLAY)
  #define WEATHER_ICON_SIZE 50
#else
  #define WEATHER_ICON_SIZE 36
#endif

extern int s_current_weather_code;
extern char s_temperature_buffer[8];
extern char s_location_buffer[20];
extern time_t s_weather_last_received; // 0 = never received live data
extern int s_sunrise_minute;   // minutes after midnight, -1 = unknown
extern int s_daylight_minutes; // from sunrise to sunset (0 = polar night, 1440 = polar day)
extern time_t s_rain_start; // the next (or current) rain, both 0 = none in sight
extern time_t s_rain_end;

/*
 * Function Declarations
 */
void draw_weather_info(InfoLayer* info_layer);
void draw_temperature_info(InfoLayer* info_layer);
void load_weather_icon();
// Day or night from the sunrise/sunset times, without asking the phone.
// Returns `fallback` as long as the times are unknown.
int compute_is_day(int fallback);
// The small line under the temperature: the location, or when it starts or
// stops raining. Returns true if the text changed.
bool update_temperature_sub_line();
void request_weather_update();
void save_weather_to_storage();
void load_weather_from_storage();

#endif // WEATHER_H