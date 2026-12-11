#include "plugin.h"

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

typedef struct {
  char text[24];      // shown as is, unless `ends_at` is set
  int32_t ends_at;    // epoch seconds (UTC), 0 = none; shown as a countdown
  uint8_t icon_w;     // 0 = no icon
  uint8_t icon_h;
  uint8_t reserved[2];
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
  GColor tinted[PLUGIN_PALETTE_SIZE];   // in the theme's text color, used by `icon`
} PluginSlot;

static PluginSlot s_slots[NUM_INFO_LAYERS];

static void init_slot(PluginSlot *slot) {
  memset(&slot->meta, 0, sizeof(slot->meta));
  snprintf(slot->meta.text, sizeof(slot->meta.text), "--");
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
    snprintf(buffer, sizeof(buffer), "%s", slot->meta.text);
  }
  if (strcmp(buffer, slot->display) == 0) return false;
  memcpy(slot->display, buffer, sizeof(buffer));
  return true;
}

bool plugin_update_countdowns(void) {
  bool changed = false;
  for (int i = 0; i < NUM_INFO_LAYERS; i++) {
    if (s_slots[i].meta.ends_at > 0 && update_display(&s_slots[i])) changed = true;
  }
  return changed;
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

  Tuple *ends_at_tuple = dict_find(iterator, MESSAGE_KEY_PLUGIN_ENDS_AT);
  if (ends_at_tuple) {
    slot->meta.ends_at = ends_at_tuple->value->int32 > 0 ? ends_at_tuple->value->int32 : 0;
    changed = true;
  }

  Tuple *width_tuple = dict_find(iterator, MESSAGE_KEY_PLUGIN_ICON_WIDTH);
  if (width_tuple) {
    int w = (int)width_tuple->value->int32;
    Tuple *height_tuple = dict_find(iterator, MESSAGE_KEY_PLUGIN_ICON_HEIGHT);
    Tuple *palette_tuple = dict_find(iterator, MESSAGE_KEY_PLUGIN_ICON_PALETTE);
    Tuple *pixels_tuple = dict_find(iterator, MESSAGE_KEY_PLUGIN_ICON_PIXELS);
    if (w > 0 && height_tuple && palette_tuple && pixels_tuple &&
        palette_tuple->type == TUPLE_BYTE_ARRAY && pixels_tuple->type == TUPLE_BYTE_ARRAY) {
      int h = (int)height_tuple->value->int32;
      if (w <= PLUGIN_ICON_MAX && h > 0 && h <= PLUGIN_ICON_MAX &&
          create_icon(slot, w, h, palette_tuple->value->data, palette_tuple->length,
                      pixels_tuple->value->data, pixels_tuple->length)) {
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
    save_meta(index);
    update_display(slot);
    APP_LOG(APP_LOG_LEVEL_DEBUG, "Plugin slot %d: '%s' ends %d icon %dx%d", index,
            slot->display, (int)slot->meta.ends_at, slot->meta.icon_w, slot->meta.icon_h);
  }
  return changed;
}

// --- Drawing -----------------------------------------------------------------

#if defined(PBL_COLOR)
// The plugin icon is monochrome; it is drawn in the theme's text color like
// the built-in icons, keeping only its transparency.
static void tint_icon(PluginSlot *slot) {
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

void draw_plugin_info(InfoLayer *info_layer) {
  GRect bounds = info_layer->bounds;
  Layer *layer = info_layer->layer;
  PluginSlot *slot = &s_slots[info_layer->position];

  // Icon
  info_layer->custom_layer = layer_create_with_data(GRect(0, 0, bounds.size.w, bounds.size.h),
                                                    sizeof(int));
  *(int *)layer_get_data(info_layer->custom_layer) = info_layer->position;
  layer_set_update_proc(info_layer->custom_layer, plugin_layer_update_proc);

  // Value: below the icon like the other complications, or centered and
  // bigger when there is no icon
  GRect text_frame;
  GFont font;
  if (has_icon(slot)) {
#if defined(PBL_LARGE_DISPLAY)
    text_frame = GRect(0, PLUGIN_TEXT_TOP, bounds.size.w, 28);
    font = fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD);
#else
    text_frame = GRect(0, PLUGIN_TEXT_TOP, bounds.size.w, 24);
    font = fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD);
#endif
  } else {
#if defined(PBL_LARGE_DISPLAY)
    text_frame = GRect(0, bounds.size.h / 2 - 20, bounds.size.w, 34);
    font = fonts_get_system_font(FONT_KEY_GOTHIC_28_BOLD);
#else
    text_frame = GRect(0, bounds.size.h / 2 - 17, bounds.size.w, 30);
    font = fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD);
#endif
  }
  info_layer->text_layer1 = text_layer_create(text_frame);
  text_layer_set_background_color(info_layer->text_layer1, GColorClear);
  text_layer_set_text_color(info_layer->text_layer1, get_text_color());
  text_layer_set_text(info_layer->text_layer1, slot->display);
  text_layer_set_font(info_layer->text_layer1, font);
  text_layer_set_text_alignment(info_layer->text_layer1, GTextAlignmentCenter);
  text_layer_set_overflow_mode(info_layer->text_layer1, GTextOverflowModeTrailingEllipsis);

  layer_add_child(layer, info_layer->custom_layer);
  layer_add_child(layer, text_layer_get_layer(info_layer->text_layer1));
}
