#pragma once

#include <pebble.h>

// Platforms with a large display (emery: 200x228, gabbro / Pebble Round 2:
// 260x260 round) use the bigger fonts, icons and spacing.
// Note: the SDK does not define a "large display" flag itself, so it has to
// be derived from the platform defines here.
#if (defined(PBL_PLATFORM_EMERY) || defined(PBL_PLATFORM_GABBRO)) && !defined(PBL_LARGE_DISPLAY)
  #define PBL_LARGE_DISPLAY
#endif

// Vertical distance of the two separator lines above/below the screen
// center. The weather forecast bars end exactly on these lines, so both
// the main face and the forecast must use this value.
#if defined(PBL_LARGE_DISPLAY)
  #define TIME_LINE_OFFSET 41
#else
  #define TIME_LINE_OFFSET 30
#endif
