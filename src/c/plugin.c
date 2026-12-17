#include "plugin.h"

#if defined(PBL_LARGE_DISPLAY)
  #define PBL_IF_LARGE_DISPLAY_ELSE(if_true, if_false) (if_true)
#else
  #define PBL_IF_LARGE_DISPLAY_ELSE(if_true, if_false) (if_false)
#endif

#ifndef MIN
  #define MIN(a, b) ((a) < (b) ? (a) : (b))
#endif

// Largest icon accepted from the phone. The phone asks for 28px (36px on
// large displays); this leaves headroom for plugins that round up while
// keeping the pixels within four persist chunks.
#define PLUGIN_ICON_MAX 44
#define PLUGIN_PALETTE_SIZE 16  // 4-bit palette
#define PLUGIN_PERSIST_CHUNK 256
#define PLUGIN_PERSIST_CHUNKS 4

// Persist keys (see config.h for the other keys)
#define PERSIST_KEY_PLUGIN_META(slot)        (40 + (slot))
#define PERSIST_KEY_PLUGIN_PALETTE(slot)     (44 + (slot))
#define PERSIST_KEY_PLUGIN_PIXELS(slot, i)   (48 + (slot) * PLUGIN_PERSIST_CHUNKS + (i))

// Icon size the phone asks the plugins for (keep in sync with iconSize() in
// src/pkjs/plugins.js). The icon sits at the top of the corner, the value
// right below it; the text frame starts above the glyphs because the Gothic
// fonts have empty space at the top.
#define PLUGIN_ICON_TOP 1
#if defined(PBL_LARGE_DISPLAY)
  #define PLUGIN_ICON_SIZE 36
  #define PLUGIN_TEXT_TOP (PLUGIN_ICON_TOP + PLUGIN_ICON_SIZE - 6)  // Gothic 24: ~8px top space
#else
  #define PLUGIN_ICON_SIZE 28
  #define PLUGIN_TEXT_TOP (PLUGIN_ICON_TOP + PLUGIN_ICON_SIZE - 5)  // Gothic 18: ~7px top space
#endif

// Buffer sizes must match TEXT_BYTES / SUB_BYTES in src/pkjs/plugins.js
typedef struct {
  char text[24];      // shown as is, unless `ends_at` is set
  char sub[48];       // second, smaller line when there is no icon; "" = none
  int32_t ends_at;    // epoch seconds (UTC), 0 = none; shown as a countdown
  int32_t next_ends_at;  // the entry after that (e.g. the next event), 0 = none
  char next_sub[48];
  uint8_t icon_w;     // 0 = no icon
  uint8_t icon_h;
  uint8_t icon_color; // 1 = colored image, keep its colors; 0 = monochrome icon
  uint8_t reserved;
  int32_t at;         // epoch seconds the `text` refers to (e.g. an event's
                      // start), 0 = none; adds the day when it isn't today
                      // and shows a clock time in the watch's 12h/24h style
} PluginMeta;

typedef struct {
  PluginMeta meta;
  char display[24];   // what the text layer shows: `text` or the countdown
#if defined(PBL_COLOR)
  GBitmap *icon;
#else
  // Black & white platforms can't create 4-bit palettised bitmaps, so the
  // icon is kept in the wire format and drawn pixel by pixel.
  uint8_t *pixels;
#endif
  GColor palette[PLUGIN_PALETTE_SIZE];  // as sent by the plugin
  GColor tinted[PLUGIN_PALETTE_SIZE];   // what `icon` is drawn with (see tint_icon)
} PluginSlot;

static PluginSlot s_slots[NUM_INFO_LAYERS];

static void init_slot(PluginSlot *slot) {
  memset(&slot->meta, 0, sizeof(slot->meta));
  snprintf(slot->meta.text, sizeof(slot->meta.text), "--");
}

// The day in front of a value that refers to a later day than today: the
// weekday within the next six days ("Mon 08:00"), else the date alone
// ("Dec 21"). Returns false (and leaves `buffer` alone) for today and for the
// past, e.g. an event that has already started.
static bool format_other_day(time_t at, const char *text, char *buffer, size_t size) {
  time_t now = time(NULL);
  if (at <= now) return false;
  struct tm today = *localtime(&now);
  struct tm day = *localtime(&at);
  if (day.tm_year == today.tm_year && day.tm_yday == today.tm_yday) return false;
  char prefix[24]; // translated names can take 2-3 bytes per letter
  if (at - now < 6 * 24 * 60 * 60) {
    if (strftime(prefix, sizeof(prefix), "%a ", &day) == 0) prefix[0] = '\0';
    size_t len = strlen(prefix) < size ? strlen(prefix) : size - 1;
    memcpy(buffer, prefix, len);
    strncpy(buffer + len, text, size - len - 1);
    buffer[size - 1] = '\0';
  } else {
    strftime(buffer, size, "%b %d", &day);
  }
  return true;
}

// True for a clock time as plugins send it: "H:MM" or "HH:MM"
static bool is_clock_text(const char *text) {
  size_t len = strlen(text);
  if (len != 4 && len != 5) return false;
  for (size_t i = 0; i < len; i++) {
    bool colon = (i == len - 3);
    if (colon ? text[i] != ':' : (text[i] < '0' || text[i] > '9')) return false;
  }
  return true;
}

// A plugin's clock time (e.g. a calendar event's "13:00") in the watch's
// 12h/24h style: "1:00p" when the watch is set to 12h. Other texts, and
// texts without a moment `at` to take the time from, are copied as they are.
static void format_clock_text(time_t at, const char *text, char *buffer, size_t size) {
  if (at <= 0 || clock_is_24h_style() || !is_clock_text(text)) {
    snprintf(buffer, size, "%s", text);
    return;
  }
  struct tm *t = localtime(&at);
  int hour = t->tm_hour % 12;
  if (hour == 0) hour = 12;
  snprintf(buffer, size, "%d:%02d%c", hour, t->tm_min, t->tm_hour < 12 ? 'a' : 'p');
}

// Fills `display` from the meta. Returns true when it changed.
static bool update_display(PluginSlot *slot) {
  char buffer[sizeof(slot->display)];
  if (slot->meta.ends_at > 0) {
    // Minutes left, rounded up like timers do: 24:30 left shows "25m"
    int32_t left = slot->meta.ends_at - (int32_t)time(NULL);
    int32_t minutes = left > 0 ? (left + 59) / 60 : 0;
    if (minutes < 60) {
      snprintf(buffer, sizeof(buffer), "%dm", (int)minutes);
    } else if (minutes < 24 * 60) {
      snprintf(buffer, sizeof(buffer), "%dh%02d", (int)(minutes / 60), (int)(minutes % 60));
    } else {
      snprintf(buffer, sizeof(buffer), "%dd", (int)(minutes / (24 * 60)));
    }
  } else {
    char text[sizeof(slot->meta.text)];
    format_clock_text(slot->meta.at, slot->meta.text, text, sizeof(text));
    if (slot->meta.at <= 0 || !format_other_day(slot->meta.at, text, buffer, sizeof(buffer))) {
      snprintf(buffer, sizeof(buffer), "%s", text);
    }
  }
  if (strcmp(buffer, slot->display) == 0) return false;
  memcpy(slot->display, buffer, sizeof(buffer));
  return true;
}

static void save_meta(int index);

// Once the countdown is reached, moves on to the next entry (e.g. the next
// calendar event) if the phone sent one. Returns true when it did.
static bool advance_to_next(int index) {
  PluginMeta *meta = &s_slots[index].meta;
  if (meta->ends_at <= 0 || meta->next_ends_at <= 0 || meta->ends_at > (int32_t)time(NULL)) {
    return false;
  }
  meta->ends_at = meta->next_ends_at;
  memcpy(meta->sub, meta->next_sub, sizeof(meta->sub));
  meta->next_ends_at = 0;
  meta->next_sub[0] = '\0';
  save_meta(index);
  return true;
}

PluginChange plugin_update_countdowns(void) {
  PluginChange change = PLUGIN_UNCHANGED;
  for (int i = 0; i < NUM_INFO_LAYERS; i++) {
    if (s_slots[i].meta.ends_at <= 0 && s_slots[i].meta.at <= 0) continue;
    // The next entry's sub text may need another number of lines
    if (advance_to_next(i)) change = PLUGIN_REBUILD;
    if (update_display(&s_slots[i]) && change == PLUGIN_UNCHANGED) change = PLUGIN_REDRAW;
  }
  return change;
}

static bool has_icon(const PluginSlot *slot) {
  return slot->meta.icon_w > 0;
}

static void destroy_icon(PluginSlot *slot) {
#if defined(PBL_COLOR)
  if (slot->icon) {
    gbitmap_destroy(slot->icon);
    slot->icon = NULL;
  }
#else
  if (slot->pixels) {
    free(slot->pixels);
    slot->pixels = NULL;
  }
#endif
  slot->meta.icon_w = 0;
  slot->meta.icon_h = 0;
}

static uint16_t wire_stride(uint8_t width) {
  return (width + 1) / 2;  // 4 bits per pixel, rows padded to whole bytes
}

// Builds the icon bitmap from the wire format: 4-bit palettised rows of
// ceil(w / 2) bytes, palette of GColor8 bytes.
static bool create_icon(PluginSlot *slot, uint8_t w, uint8_t h,
                        const uint8_t *palette, uint16_t palette_len,
                        const uint8_t *pixels, uint16_t pixels_len) {
  destroy_icon(slot);
  if (w == 0 || h == 0 || w > PLUGIN_ICON_MAX || h > PLUGIN_ICON_MAX) return false;
  if (pixels_len < wire_stride(w) * h) return false;

  memset(slot->palette, 0, sizeof(slot->palette));  // unused entries: clear
  memcpy(slot->palette, palette, MIN(palette_len, PLUGIN_PALETTE_SIZE));
  memcpy(slot->tinted, slot->palette, sizeof(slot->tinted));

#if defined(PBL_COLOR)
  GBitmap *bitmap = gbitmap_create_blank_with_palette(GSize(w, h), GBitmapFormat4BitPalette,
                                                      slot->tinted, false);
  if (!bitmap) return false;
  uint16_t stride = gbitmap_get_bytes_per_row(bitmap);
  uint8_t *data = gbitmap_get_data(bitmap);
  for (int row = 0; row < h; row++) {
    memcpy(data + row * stride, pixels + row * wire_stride(w), wire_stride(w));
  }
  slot->icon = bitmap;
#else
  uint16_t len = wire_stride(w) * h;
  slot->pixels = malloc(len);
  if (!slot->pixels) return false;
  memcpy(slot->pixels, pixels, len);
#endif
  slot->meta.icon_w = w;
  slot->meta.icon_h = h;
  return true;
}

// --- Persistence -------------------------------------------------------------

static void save_meta(int index) {
  persist_write_data(PERSIST_KEY_PLUGIN_META(index), &s_slots[index].meta, sizeof(PluginMeta));
}

static void save_icon(int index, const uint8_t *pixels, uint16_t len) {
  PluginSlot *slot = &s_slots[index];
  if (!has_icon(slot)) return;  // meta says icon_w = 0, the stale chunks are ignored
  persist_write_data(PERSIST_KEY_PLUGIN_PALETTE(index), slot->palette, sizeof(slot->palette));
  for (int i = 0; i < PLUGIN_PERSIST_CHUNKS && i * PLUGIN_PERSIST_CHUNK < len; i++) {
    uint16_t offset = i * PLUGIN_PERSIST_CHUNK;
    persist_write_data(PERSIST_KEY_PLUGIN_PIXELS(index, i), pixels + offset,
                       MIN(PLUGIN_PERSIST_CHUNK, len - offset));
  }
}

static void load_slot(int index) {
  PluginSlot *slot = &s_slots[index];
  init_slot(slot);
  if (persist_get_size(PERSIST_KEY_PLUGIN_META(index)) != (int)sizeof(PluginMeta)) return;

  PluginMeta meta;
  persist_read_data(PERSIST_KEY_PLUGIN_META(index), &meta, sizeof(meta));
  meta.text[sizeof(meta.text) - 1] = '\0';
  meta.sub[sizeof(meta.sub) - 1] = '\0';
  meta.next_sub[sizeof(meta.next_sub) - 1] = '\0';
  slot->meta = meta;
  slot->meta.icon_w = 0;
  slot->meta.icon_h = 0;
  if (meta.icon_w == 0 || meta.icon_h == 0 ||
      meta.icon_w > PLUGIN_ICON_MAX || meta.icon_h > PLUGIN_ICON_MAX) return;

  uint16_t len = wire_stride(meta.icon_w) * meta.icon_h;
  uint8_t *pixels = malloc(len);
  if (!pixels) return;
  bool ok = persist_read_data(PERSIST_KEY_PLUGIN_PALETTE(index), slot->palette,
                              sizeof(slot->palette)) == (int)sizeof(slot->palette);
  for (int i = 0; ok && i * PLUGIN_PERSIST_CHUNK < len; i++) {
    uint16_t offset = i * PLUGIN_PERSIST_CHUNK;
    uint16_t size = MIN(PLUGIN_PERSIST_CHUNK, len - offset);
    ok = persist_read_data(PERSIST_KEY_PLUGIN_PIXELS(index, i), pixels + offset, size) == size;
  }
  if (ok) {
    uint8_t palette[PLUGIN_PALETTE_SIZE];
    memcpy(palette, slot->palette, sizeof(palette));
    create_icon(slot, meta.icon_w, meta.icon_h, palette, sizeof(palette), pixels, len);
  }
  free(pixels);
}

void plugin_load_from_storage(void) {
  for (int i = 0; i < NUM_INFO_LAYERS; i++) {
    load_slot(i);
    update_display(&s_slots[i]);
  }
}

void plugin_deinit(void) {
  for (int i = 0; i < NUM_INFO_LAYERS; i++) {
    destroy_icon(&s_slots[i]);
  }
}

// --- Messages ----------------------------------------------------------------

bool plugin_handle_message(DictionaryIterator *iterator) {
  Tuple *slot_tuple = dict_find(iterator, MESSAGE_KEY_PLUGIN_SLOT);
  if (!slot_tuple) return false;
  int index = (int)slot_tuple->value->int32;
  if (index < 0 || index >= NUM_INFO_LAYERS) return false;
  PluginSlot *slot = &s_slots[index];
  bool changed = false;

  Tuple *text_tuple = dict_find(iterator, MESSAGE_KEY_PLUGIN_TEXT);
  if (text_tuple && text_tuple->type == TUPLE_CSTRING) {
    snprintf(slot->meta.text, sizeof(slot->meta.text), "%s", text_tuple->value->cstring);
    changed = true;
  }

  Tuple *sub_tuple = dict_find(iterator, MESSAGE_KEY_PLUGIN_SUB);
  if (sub_tuple && sub_tuple->type == TUPLE_CSTRING) {
    snprintf(slot->meta.sub, sizeof(slot->meta.sub), "%s", sub_tuple->value->cstring);
    changed = true;
  }

  Tuple *at_tuple = dict_find(iterator, MESSAGE_KEY_PLUGIN_AT);
  if (at_tuple) {
    slot->meta.at = at_tuple->value->int32 > 0 ? at_tuple->value->int32 : 0;
    changed = true;
  }

  Tuple *ends_at_tuple = dict_find(iterator, MESSAGE_KEY_PLUGIN_ENDS_AT);
  if (ends_at_tuple) {
    slot->meta.ends_at = ends_at_tuple->value->int32 > 0 ? ends_at_tuple->value->int32 : 0;
    changed = true;
  }

  Tuple *next_ends_at_tuple = dict_find(iterator, MESSAGE_KEY_PLUGIN_NEXT_ENDS_AT);
  if (next_ends_at_tuple) {
    slot->meta.next_ends_at = next_ends_at_tuple->value->int32 > 0 ? next_ends_at_tuple->value->int32 : 0;
    changed = true;
  }

  Tuple *next_sub_tuple = dict_find(iterator, MESSAGE_KEY_PLUGIN_NEXT_SUB);
  if (next_sub_tuple && next_sub_tuple->type == TUPLE_CSTRING) {
    snprintf(slot->meta.next_sub, sizeof(slot->meta.next_sub), "%s", next_sub_tuple->value->cstring);
    changed = true;
  }

  Tuple *width_tuple = dict_find(iterator, MESSAGE_KEY_PLUGIN_ICON_WIDTH);
  if (width_tuple) {
    int w = (int)width_tuple->value->int32;
    Tuple *height_tuple = dict_find(iterator, MESSAGE_KEY_PLUGIN_ICON_HEIGHT);
    Tuple *palette_tuple = dict_find(iterator, MESSAGE_KEY_PLUGIN_ICON_PALETTE);
    Tuple *pixels_tuple = dict_find(iterator, MESSAGE_KEY_PLUGIN_ICON_PIXELS);
    Tuple *color_tuple = dict_find(iterator, MESSAGE_KEY_PLUGIN_ICON_COLOR);
    if (w > 0 && height_tuple && palette_tuple && pixels_tuple &&
        palette_tuple->type == TUPLE_BYTE_ARRAY && pixels_tuple->type == TUPLE_BYTE_ARRAY) {
      int h = (int)height_tuple->value->int32;
      if (w <= PLUGIN_ICON_MAX && h > 0 && h <= PLUGIN_ICON_MAX &&
          create_icon(slot, w, h, palette_tuple->value->data, palette_tuple->length,
                      pixels_tuple->value->data, pixels_tuple->length)) {
        slot->meta.icon_color = (color_tuple && color_tuple->value->int32) ? 1 : 0;
        save_icon(index, pixels_tuple->value->data, wire_stride(w) * h);
      } else {
        APP_LOG(APP_LOG_LEVEL_WARNING, "Plugin slot %d: rejected %dx%d icon", index, w, h);
        destroy_icon(slot);
      }
    } else {
      destroy_icon(slot);
    }
    changed = true;
  }

  if (changed) {
    advance_to_next(index);  // the phone may send an entry that just started
    save_meta(index);
    update_display(slot);
    APP_LOG(APP_LOG_LEVEL_DEBUG, "Plugin slot %d: '%s' / '%s' at %d ends %d next %d icon %dx%d",
            index, slot->display, slot->meta.sub, (int)slot->meta.at, (int)slot->meta.ends_at,
            (int)slot->meta.next_ends_at,
            slot->meta.icon_w, slot->meta.icon_h);
  }
  return changed;
}

// --- Drawing -----------------------------------------------------------------

#if defined(PBL_COLOR)
// A monochrome plugin icon is drawn in the theme's text color like the
// built-in icons, keeping only its transparency. A colored image keeps its
// own colors.
static void tint_icon(PluginSlot *slot) {
  if (slot->meta.icon_color) {
    memcpy(slot->tinted, slot->palette, sizeof(slot->tinted));
    return;
  }
  GColor ink = get_text_color();
  for (int i = 0; i < PLUGIN_PALETTE_SIZE; i++) {
    uint8_t alpha = slot->palette[i].argb & 0xC0;
    slot->tinted[i].argb = alpha ? (alpha | (ink.argb & 0x3F)) : 0;
  }
}
#endif

static void plugin_layer_update_proc(Layer *layer, GContext *ctx) {
  int index = *(int *)layer_get_data(layer);
  PluginSlot *slot = &s_slots[index];
  GRect bounds = layer_get_bounds(layer);

  if (has_icon(slot)) {
    // Centered in the icon area (a plugin may send a smaller icon)
    GSize size = GSize(slot->meta.icon_w, slot->meta.icon_h);
    GRect frame = GRect((bounds.size.w - size.w) / 2,
                        PLUGIN_ICON_TOP + (PLUGIN_ICON_SIZE - size.h) / 2, size.w, size.h);
#if defined(PBL_COLOR)
    tint_icon(slot);
    graphics_context_set_compositing_mode(ctx, GCompOpSet);
    graphics_draw_bitmap_in_rect(ctx, slot->icon, frame);
    graphics_context_set_compositing_mode(ctx, GCompOpAssign);
#else
    // Every pixel that isn't (mostly) transparent in the text color; the
    // first pixel of a byte is its high nibble
    graphics_context_set_stroke_color(ctx, get_text_color());
    uint16_t stride = wire_stride(size.w);
    for (int y = 0; y < size.h; y++) {
      for (int x = 0; x < size.w; x++) {
        uint8_t byte = slot->pixels[y * stride + x / 2];
        uint8_t index = (x % 2 == 0) ? (byte >> 4) : (byte & 0x0F);
        if ((slot->palette[index].argb & 0xC0) >= 0x80) {
          graphics_draw_pixel(ctx, GPoint(frame.origin.x + x, frame.origin.y + y));
        }
      }
    }
#endif
  }
}

// --- Layout ------------------------------------------------------------------

// Where the glyphs of a Gothic font sit in a text frame: empty space above
// the capitals, the capitals' height and the distance between two lines.
typedef struct {
  const char *key;
  int8_t top;
  int8_t cap;
  int8_t line;
} FontMetrics;

static const FontMetrics s_font_metrics[] = {
  { FONT_KEY_GOTHIC_14,      4, 10, 14 },
  { FONT_KEY_GOTHIC_14_BOLD, 4, 10, 14 },
  { FONT_KEY_GOTHIC_18,      6, 12, 18 },
  { FONT_KEY_GOTHIC_18_BOLD, 6, 12, 18 },
  { FONT_KEY_GOTHIC_24_BOLD, 8, 16, 24 },
  { FONT_KEY_GOTHIC_28_BOLD, 10, 19, 28 },
};

static const FontMetrics *font_metrics(const char *key) {
  for (unsigned i = 0; i < ARRAY_LENGTH(s_font_metrics); i++) {
    if (strcmp(s_font_metrics[i].key, key) == 0) return &s_font_metrics[i];
  }
  return &s_font_metrics[0];
}

static const char *smaller_bold_font(const char *key) {
  if (strcmp(key, FONT_KEY_GOTHIC_28_BOLD) == 0) return FONT_KEY_GOTHIC_24_BOLD;
  if (strcmp(key, FONT_KEY_GOTHIC_24_BOLD) == 0) return FONT_KEY_GOTHIC_18_BOLD;
  return FONT_KEY_GOTHIC_14_BOLD;
}

// Space between the value's capitals and the first sub line's capitals' top
#define PLUGIN_SUB_GAP 3

// How many lines `text` takes when wrapped at `width` (0 for no text)
static int text_lines(const char *text, const char *font_key, int width) {
  if (!text[0]) return 0;
  GFont font = fonts_get_system_font(font_key);
  GSize one = graphics_text_layout_get_content_size(text, font, GRect(0, 0, 1000, 100),
                                                    GTextOverflowModeWordWrap, GTextAlignmentCenter);
  if (one.w <= width) return 1;
  GSize wrapped = graphics_text_layout_get_content_size(text, font, GRect(0, 0, width, 1000),
                                                        GTextOverflowModeWordWrap, GTextAlignmentCenter);
  int line = font_metrics(font_key)->line;
  return (wrapped.h + line / 2) / line;
}

void draw_plugin_info(InfoLayer *info_layer) {
  GRect bounds = info_layer->bounds;
  Layer *layer = info_layer->layer;
  PluginSlot *slot = &s_slots[info_layer->position];

  // Icon
  info_layer->custom_layer = layer_create_with_data(GRect(0, 0, bounds.size.w, bounds.size.h),
                                                    sizeof(int));
  *(int *)layer_get_data(info_layer->custom_layer) = info_layer->position;
  layer_set_update_proc(info_layer->custom_layer, plugin_layer_update_proc);

  // Value: below the icon like the other complications. Without an icon it
  // is bigger, with the sub text below it in the layout of the temperature +
  // location corner (two lines also when only the next entry has a sub text,
  // so the watch can switch to it without rebuilding the layers). A sub text
  // too long for one line wraps onto a second one; the value then takes the
  // next smaller font to make room, and both are centered together.
  int w = bounds.size.w;
  bool two_lines = !has_icon(slot) && (slot->meta.sub[0] != '\0' || slot->meta.next_sub[0] != '\0');
  int y_center = bounds.size.h / 2 - TWO_LINE_CENTER_OFFSET;

  GRect sub_frame = GRect(0, 0, w, 0);
#if defined(PBL_ROUND)
  // The bezel hides the outer end of the corner: a narrower sub text wraps
  // or ends in "..." before it gets there. Narrowed on both sides, so it stays
  // centered below the value (the bezel may still cut it off a little).
  sub_frame.origin.x += 6;
  sub_frame.size.w -= 12;
#endif
#if defined(PBL_LARGE_DISPLAY)
  const char *sub_font_key = FONT_KEY_GOTHIC_18;
#else
  const char *sub_font_key = FONT_KEY_GOTHIC_14;
#endif
  int sub_lines = two_lines ? text_lines(slot->meta.sub, sub_font_key, sub_frame.size.w) : 0;
#if defined(PBL_LARGE_DISPLAY)
  // More than two lines in Gothic 18: Gothic 14 fits more words
  if (sub_lines > 2) {
    sub_font_key = FONT_KEY_GOTHIC_14;
    sub_lines = text_lines(slot->meta.sub, sub_font_key, sub_frame.size.w);
  }
#endif
  bool wrapped = sub_lines > 1;

  const char *font_key;
  GRect text_frame;
  if (has_icon(slot)) {
    font_key = PBL_IF_LARGE_DISPLAY_ELSE(FONT_KEY_GOTHIC_24_BOLD, FONT_KEY_GOTHIC_18_BOLD);
    text_frame = GRect(0, PLUGIN_TEXT_TOP, w, PBL_IF_LARGE_DISPLAY_ELSE(28, 24));
  } else if (wrapped) {
    font_key = PBL_IF_LARGE_DISPLAY_ELSE(FONT_KEY_GOTHIC_24_BOLD, FONT_KEY_GOTHIC_18_BOLD);
    text_frame = GRect(0, 0, w, 0);  // placed below, with the sub text
  } else if (two_lines) {
    font_key = PBL_IF_LARGE_DISPLAY_ELSE(FONT_KEY_GOTHIC_28_BOLD, FONT_KEY_GOTHIC_24_BOLD);
    text_frame = GRect(0, PBL_IF_LARGE_DISPLAY_ELSE(y_center - 16, y_center - 14), w,
                       PBL_IF_LARGE_DISPLAY_ELSE(28, 24));
  } else {
    font_key = PBL_IF_LARGE_DISPLAY_ELSE(FONT_KEY_GOTHIC_28_BOLD, FONT_KEY_GOTHIC_24_BOLD);
    text_frame = GRect(0, PBL_IF_LARGE_DISPLAY_ELSE(bounds.size.h / 2 - 20, bounds.size.h / 2 - 17), w,
                       PBL_IF_LARGE_DISPLAY_ELSE(34, 30));
  }

  // A longer value ("Mon 08:00") gets the next smaller font before it has to
  // be cut off. The day only ever goes away without a new message (at
  // midnight), so the font chosen here keeps fitting until the next rebuild.
  GSize text_size = graphics_text_layout_get_content_size(
      slot->display, fonts_get_system_font(font_key), GRect(0, 0, 400, 40),
      GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter);
  if (text_size.w > w) {
    font_key = smaller_bold_font(font_key);
    text_frame.origin.y += 3;  // keep it about where the larger font sat
  }

  if (wrapped) {
    // Value and the two sub lines as one block, centered in the corner. The
    // frames start above the glyphs by the font's empty top space.
    const FontMetrics *value = font_metrics(font_key);
    const FontMetrics *sub = font_metrics(sub_font_key);
    int block = value->cap + PLUGIN_SUB_GAP + sub->line + sub->cap;
    int top = (bounds.size.h - block) / 2;
    text_frame = GRect(0, top - value->top, w, value->top + value->cap + 8);
    sub_frame.origin.y = top + value->cap + PLUGIN_SUB_GAP - sub->top;
    sub_frame.size.h = sub->top + sub->line + sub->cap + 6;  // room for descenders
  } else if (two_lines) {
#if defined(PBL_LARGE_DISPLAY)
    sub_frame.origin.y = y_center + 12;
    sub_frame.size.h = 24;
#else
    sub_frame.origin.y = y_center + 8;
    sub_frame.size.h = 18;
#endif
  }

  info_layer->text_layer1 = text_layer_create(text_frame);
  text_layer_set_background_color(info_layer->text_layer1, GColorClear);
  text_layer_set_text_color(info_layer->text_layer1, get_text_color());
  text_layer_set_text(info_layer->text_layer1, slot->display);
  text_layer_set_font(info_layer->text_layer1, fonts_get_system_font(font_key));
  text_layer_set_text_alignment(info_layer->text_layer1, GTextAlignmentCenter);
  text_layer_set_overflow_mode(info_layer->text_layer1, GTextOverflowModeTrailingEllipsis);

  if (two_lines) {
    info_layer->text_layer2 = text_layer_create(sub_frame);
    text_layer_set_font(info_layer->text_layer2, fonts_get_system_font(sub_font_key));
    text_layer_set_background_color(info_layer->text_layer2, GColorClear);
    text_layer_set_text_color(info_layer->text_layer2, get_text_color());
    text_layer_set_text(info_layer->text_layer2, slot->meta.sub);
    text_layer_set_text_alignment(info_layer->text_layer2, GTextAlignmentCenter);
    text_layer_set_overflow_mode(info_layer->text_layer2, GTextOverflowModeTrailingEllipsis);
  }

  layer_add_child(layer, info_layer->custom_layer);
  layer_add_child(layer, text_layer_get_layer(info_layer->text_layer1));
  if (info_layer->text_layer2) {
    layer_add_child(layer, text_layer_get_layer(info_layer->text_layer2));
  }
}
