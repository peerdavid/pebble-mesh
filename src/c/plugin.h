#ifndef PLUGIN_H
#define PLUGIN_H

#include <pebble.h>
#include "config.h"

// Corners showing a value from a phone plugin (INFO_TYPE_PLUGIN). The phone
// decides which plugin feeds which corner and pushes the value and an
// optional monochrome icon per corner.

// Loads the last values of all corners from persistent storage.
void plugin_load_from_storage(void);

// Applies a PLUGIN_* message. Returns true when the corner's content changed
// and the info layers need to be rebuilt.
bool plugin_handle_message(DictionaryIterator *iterator);

typedef enum {
  PLUGIN_UNCHANGED,
  PLUGIN_REDRAW,   // a corner's text changed
  PLUGIN_REBUILD,  // a corner moved on to its next entry: rebuild its layout
} PluginChange;

// Recomputes the countdowns (values given as an end time) and the days in
// front of values for another day. Call once a minute.
PluginChange plugin_update_countdowns(void);

void draw_plugin_info(InfoLayer *info_layer);

void plugin_deinit(void);

#endif // PLUGIN_H
