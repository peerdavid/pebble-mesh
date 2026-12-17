#include "weather.h"
#include "icons.h"


/*
 * Definitions
 */
int s_current_weather_code = -1; // -1 indicates no weather data yet
char s_temperature_buffer[8];
char s_location_buffer[20];
time_t s_weather_last_received = 0;
int s_sunrise_minute = -1;
int s_daylight_minutes = 0;
time_t s_rain_start = 0;
time_t s_rain_end = 0;
static char s_sub_line[20];

#define RAIN_LINE_AHEAD_SECONDS (4 * SECONDS_PER_HOUR)
// "until 3 PM" would be unclear further away than this
#define RAIN_ALL_DAY_SECONDS (12 * SECONDS_PER_HOUR)

#if defined(PBL_LARGE_DISPLAY)
  #define RAIN_STARTS_FORMAT "Rain at %s"
  #define RAIN_ENDS_FORMAT "Rain until %s"
#else
  #define RAIN_STARTS_FORMAT "Rain %s"
  #define RAIN_ENDS_FORMAT "Until %s"
#endif

int compute_is_day(int fallback) {
  if (s_sunrise_minute < 0) return fallback;
  time_t now = time(NULL);
  struct tm *t = localtime(&now);
  int minutes_since_sunrise = t->tm_hour * 60 + t->tm_min - s_sunrise_minute;
  if (minutes_since_sunrise < 0) minutes_since_sunrise += 24 * 60;
  return minutes_since_sunrise < s_daylight_minutes ? 1 : 0;
}

// "4 PM" or "16:00", in the user's 12h or 24h format
static void format_rain_time(char *buffer, size_t size, time_t when) {
  const struct tm *t = localtime(&when);
  if (clock_is_24h_style()) {
    strftime(buffer, size, "%H:%M", t);
  } else {
    // Not with strftime: it would translate AM and PM, the rest is in English
    int hour = t->tm_hour % 12;
    snprintf(buffer, size, "%d %s", hour ? hour : 12, t->tm_hour < 12 ? "AM" : "PM");
  }
}

bool update_temperature_sub_line() {
  char line[sizeof(s_sub_line)];
  time_t now = time(NULL);
  if (s_rain_line && now >= s_rain_start - RAIN_LINE_AHEAD_SECONDS && now < s_rain_end) {
    bool raining = now >= s_rain_start;
    if (raining && s_rain_end - now > RAIN_ALL_DAY_SECONDS) {
      snprintf(line, sizeof(line), "Rain all day");
    } else {
      char when[9];
      format_rain_time(when, sizeof(when), raining ? s_rain_end : s_rain_start);
      snprintf(line, sizeof(line), raining ? RAIN_ENDS_FORMAT : RAIN_STARTS_FORMAT, when);
    }
  } else {
    snprintf(line, sizeof(line), "%s", s_location_buffer);
  }

  if (strcmp(line, s_sub_line) == 0) {
    return false;
  }
  strcpy(s_sub_line, line);
  return true;
}

 /*
  * Draw Functions
  */
static void weather_icon_layer_update_proc(Layer *layer, GContext *ctx) {
  GRect bounds = layer_get_bounds(layer);
  draw_weather_icon(ctx, GPoint(bounds.size.w / 2, bounds.size.h / 2),
                    weather_icon_for_code(s_current_weather_code, s_is_day == 1),
                    WEATHER_ICON_SIZE);
}

void draw_weather_info(InfoLayer* info_layer) {
  Layer* layer = info_layer->layer;
  GRect bounds = layer_get_bounds(layer);
  int y_pos = bounds.size.h / 2 - WEATHER_ICON_SIZE / 2;
#if defined(PBL_LARGE_DISPLAY)
  y_pos -= 1;  // optically centered: an icon looks low when exactly centered
#endif
  int x_pos = (bounds.size.w / 2) - WEATHER_ICON_SIZE / 2;

  // Weather icon layer (drawn in code, see icons.c)
  info_layer->custom_layer = layer_create(GRect(x_pos, y_pos, WEATHER_ICON_SIZE, WEATHER_ICON_SIZE));
  layer_set_update_proc(info_layer->custom_layer, weather_icon_layer_update_proc);

  // Add to the info layer
  layer_add_child(layer, info_layer->custom_layer);
}

void draw_temperature_info(InfoLayer* info_layer) {
  GRect bounds = info_layer->bounds;
  Layer* layer = info_layer->layer;
  int y_center = bounds.size.h / 2 - TWO_LINE_CENTER_OFFSET;
  
  // Create temperature text layer
#if defined(PBL_LARGE_DISPLAY)
  GRect temp_frame = GRect(0, y_center-16, bounds.size.w, 28);
#else
  GRect temp_frame = GRect(0, y_center-14, bounds.size.w, 24);
#endif
  info_layer->text_layer1 = text_layer_create(temp_frame);
  text_layer_set_background_color(info_layer->text_layer1, GColorClear);
  text_layer_set_text_color(info_layer->text_layer1, get_text_color());
  text_layer_set_text(info_layer->text_layer1, s_temperature_buffer);

#if defined(PBL_LARGE_DISPLAY)
  text_layer_set_font(info_layer->text_layer1, fonts_get_system_font(FONT_KEY_GOTHIC_28_BOLD));
#else
  text_layer_set_font(info_layer->text_layer1, fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD));
#endif

  // Create location (or rain) text layer
  update_temperature_sub_line();
#if defined(PBL_LARGE_DISPLAY)
  GRect location_frame = GRect(0, y_center+12, bounds.size.w, 24);
#else
  GRect location_frame = GRect(0, y_center+8, bounds.size.w, 18);
#endif
  info_layer->text_layer2 = text_layer_create(location_frame);
  text_layer_set_background_color(info_layer->text_layer2, GColorClear);
  text_layer_set_text_color(info_layer->text_layer2, get_text_color());
  text_layer_set_text(info_layer->text_layer2, s_sub_line);
#if defined(PBL_LARGE_DISPLAY)
  text_layer_set_font(info_layer->text_layer2, fonts_get_system_font(FONT_KEY_GOTHIC_18));
#else
  text_layer_set_font(info_layer->text_layer2, fonts_get_system_font(FONT_KEY_GOTHIC_14));
#endif
  
  // Set alignment based on layer alignment
  text_layer_set_text_alignment(info_layer->text_layer1, GTextAlignmentCenter);
  text_layer_set_text_alignment(info_layer->text_layer2, GTextAlignmentCenter);

  // Add to the info layer
  layer_add_child(layer, text_layer_get_layer(info_layer->text_layer1));
  layer_add_child(layer, text_layer_get_layer(info_layer->text_layer2));
}

void load_weather_icon() {
  // Drawn in code (icons.c) from s_current_weather_code / s_is_day, nothing to
  // load
}

/*
* App Connection
 */
void request_weather_update() {
  APP_LOG(APP_LOG_LEVEL_DEBUG, "Requesting weather update");

  DictionaryIterator *iter;
  app_message_outbox_begin(&iter);

  if (iter == NULL) {
    APP_LOG(APP_LOG_LEVEL_ERROR, "Failed to create message iterator");
    return;
  }

  dict_write_uint8(iter, MESSAGE_KEY_WEATHER_REQUEST, 1);
  app_message_outbox_send();
}

/*
 * Storage of weather 
 */
void save_weather_to_storage() {
  persist_write_int(PERSIST_KEY_WEATHER_CODE, s_current_weather_code);
  persist_write_string(PERSIST_KEY_TEMPERATURE, s_temperature_buffer);
  persist_write_string(PERSIST_KEY_LOCATION, s_location_buffer);
  persist_write_int(PERSIST_KEY_IS_DAY, s_is_day);
  persist_write_int(PERSIST_KEY_WEATHER_TIMESTAMP, (int)s_weather_last_received);
  if (s_sunrise_minute >= 0) {
    persist_write_int(PERSIST_KEY_SUNRISE_MINUTE, s_sunrise_minute);
    persist_write_int(PERSIST_KEY_DAYLIGHT_MINUTES, s_daylight_minutes);
  }
  persist_write_int(PERSIST_KEY_RAIN_START, (int)s_rain_start);
  persist_write_int(PERSIST_KEY_RAIN_END, (int)s_rain_end);
  APP_LOG(APP_LOG_LEVEL_DEBUG, "Saved weather to storage: code=%d, temp=%s, location=%s", 
          s_current_weather_code, s_temperature_buffer, s_location_buffer);
}

void load_weather_from_storage() {
  // Load weather code
  if (persist_exists(PERSIST_KEY_WEATHER_CODE)) {
    s_current_weather_code = persist_read_int(PERSIST_KEY_WEATHER_CODE);
    APP_LOG(APP_LOG_LEVEL_DEBUG, "Loaded weather code from storage: %d", s_current_weather_code);
  }
  
  // Load temperature
  if (persist_exists(PERSIST_KEY_TEMPERATURE)) {
    persist_read_string(PERSIST_KEY_TEMPERATURE, s_temperature_buffer, sizeof(s_temperature_buffer));
    APP_LOG(APP_LOG_LEVEL_DEBUG, "Loaded temperature from storage: %s", s_temperature_buffer);
  } else {
    // Use the current temperature unit for the default display
    const char* unit_symbol = s_temperature_unit == 1 ? "°F" : "°C";
    snprintf(s_temperature_buffer, sizeof(s_temperature_buffer), "---%s", unit_symbol);
  }
  
  // Load location
  if (persist_exists(PERSIST_KEY_LOCATION)) {
    persist_read_string(PERSIST_KEY_LOCATION, s_location_buffer, sizeof(s_location_buffer));
    APP_LOG(APP_LOG_LEVEL_DEBUG, "Loaded location from storage: %s", s_location_buffer);
  } else {
    snprintf(s_location_buffer, sizeof(s_location_buffer), "---");
  }

  // Load is_day
  if (persist_exists(PERSIST_KEY_IS_DAY)) {
    s_is_day = persist_read_int(PERSIST_KEY_IS_DAY);
    APP_LOG(APP_LOG_LEVEL_DEBUG, "Loaded is_day from storage: %d", s_is_day);
  } else {
    s_is_day = 1; // Default to day
  }
  if (persist_exists(PERSIST_KEY_SUNRISE_MINUTE) && persist_exists(PERSIST_KEY_DAYLIGHT_MINUTES)) {
    s_sunrise_minute = persist_read_int(PERSIST_KEY_SUNRISE_MINUTE);
    s_daylight_minutes = persist_read_int(PERSIST_KEY_DAYLIGHT_MINUTES);
    s_is_day = compute_is_day(s_is_day);
  }

  // Reads 0 (no rain) if there is nothing saved yet
  s_rain_start = (time_t)persist_read_int(PERSIST_KEY_RAIN_START);
  s_rain_end = (time_t)persist_read_int(PERSIST_KEY_RAIN_END);

  // Load the time the weather was last received, so a watchface restart
  // (e.g. after visiting an app) doesn't re-request still-fresh data
  if (persist_exists(PERSIST_KEY_WEATHER_TIMESTAMP)) {
    s_weather_last_received = (time_t)persist_read_int(PERSIST_KEY_WEATHER_TIMESTAMP);
    APP_LOG(APP_LOG_LEVEL_DEBUG, "Loaded weather timestamp from storage");
  }
}