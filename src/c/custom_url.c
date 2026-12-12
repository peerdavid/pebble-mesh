#include "custom_url.h"

char s_custom_line1[33] = "N/A";
char s_custom_line2[33] = "";
bool s_custom_data_stale = false;

bool request_custom_url_update() {
  APP_LOG(APP_LOG_LEVEL_DEBUG, "Requesting custom URL update");

  DictionaryIterator *iter;
  AppMessageResult result = app_message_outbox_begin(&iter);

  if (result != APP_MSG_OK || iter == NULL) {
    APP_LOG(APP_LOG_LEVEL_WARNING, "Outbox busy (result=%d), custom URL request not sent", (int)result);
    return false;
  }

  dict_write_uint8(iter, MESSAGE_KEY_CUSTOM_URL_REQUEST, 1);
  app_message_outbox_send();
  return true;
}

void draw_custom_url_info(InfoLayer* info_layer) {
  GRect bounds = info_layer->bounds;
  Layer* layer = info_layer->layer;
  GColor stale_color = is_dark_theme() ? GColorYellow : GColorRed;
  GColor text_color = s_custom_data_stale ? PBL_IF_COLOR_ELSE(stale_color, get_text_color()) : get_text_color();

  bool two_lines = (s_custom_line2[0] != '\0');
  int y_center = bounds.size.h / 2 - TWO_LINE_CENTER_OFFSET;

  if (two_lines) {
    // Line 1 - bigger font (matches temperature line)
#if defined(PBL_LARGE_DISPLAY)
    GRect line1_frame = GRect(0, y_center - 16, bounds.size.w, 28);
#else
    GRect line1_frame = GRect(0, y_center - 14, bounds.size.w, 24);
#endif
    info_layer->text_layer1 = text_layer_create(line1_frame);
    text_layer_set_background_color(info_layer->text_layer1, GColorClear);
    text_layer_set_text_color(info_layer->text_layer1, text_color);
    text_layer_set_text(info_layer->text_layer1, s_custom_line1);
#if defined(PBL_LARGE_DISPLAY)
    text_layer_set_font(info_layer->text_layer1, fonts_get_system_font(FONT_KEY_GOTHIC_28_BOLD));
#else
    text_layer_set_font(info_layer->text_layer1, fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD));
#endif
    text_layer_set_text_alignment(info_layer->text_layer1, GTextAlignmentCenter);
    layer_add_child(layer, text_layer_get_layer(info_layer->text_layer1));

    // Line 2 - smaller font (matches location line)
#if defined(PBL_LARGE_DISPLAY)
    GRect line2_frame = GRect(0, y_center + 12, bounds.size.w, 24);
#else
    GRect line2_frame = GRect(0, y_center + 8, bounds.size.w, 18);
#endif
    info_layer->text_layer2 = text_layer_create(line2_frame);
    text_layer_set_background_color(info_layer->text_layer2, GColorClear);
    text_layer_set_text_color(info_layer->text_layer2, text_color);
    text_layer_set_text(info_layer->text_layer2, s_custom_line2);
#if defined(PBL_LARGE_DISPLAY)
    text_layer_set_font(info_layer->text_layer2, fonts_get_system_font(FONT_KEY_GOTHIC_18));
#else
    text_layer_set_font(info_layer->text_layer2, fonts_get_system_font(FONT_KEY_GOTHIC_14));
#endif
    text_layer_set_text_alignment(info_layer->text_layer2, GTextAlignmentCenter);
    layer_add_child(layer, text_layer_get_layer(info_layer->text_layer2));

  } else {
    // Single line - same large font as line 1 of the two-line layout,
    // vertically centered like a plugin value without a sub text. A text
    // that wraps moves up by half of its extra lines to stay centered.
#if defined(PBL_LARGE_DISPLAY)
    GFont font = fonts_get_system_font(FONT_KEY_GOTHIC_28_BOLD);
    int top = bounds.size.h / 2 - 20;
#else
    GFont font = fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD);
    int top = bounds.size.h / 2 - 17;
#endif
    GSize one_line = graphics_text_layout_get_content_size(
        "0", font, GRect(0, 0, bounds.size.w, 1000), GTextOverflowModeWordWrap, GTextAlignmentCenter);
    GSize all_lines = graphics_text_layout_get_content_size(
        s_custom_line1, font, GRect(0, 0, bounds.size.w, 1000), GTextOverflowModeWordWrap,
        GTextAlignmentCenter);
    if (all_lines.h > one_line.h) top -= (all_lines.h - one_line.h) / 2;
    if (top < 0) top = 0;
    info_layer->text_layer1 = text_layer_create(GRect(0, top, bounds.size.w, bounds.size.h - top));
    text_layer_set_background_color(info_layer->text_layer1, GColorClear);
    text_layer_set_text_color(info_layer->text_layer1, text_color);
    text_layer_set_text(info_layer->text_layer1, s_custom_line1);
    text_layer_set_font(info_layer->text_layer1, font);
    text_layer_set_text_alignment(info_layer->text_layer1, GTextAlignmentCenter);
    text_layer_set_overflow_mode(info_layer->text_layer1, GTextOverflowModeWordWrap);
    layer_add_child(layer, text_layer_get_layer(info_layer->text_layer1));
  }
}
