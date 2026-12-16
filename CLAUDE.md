# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project Overview

Pebble Mesh is a watchface for Pebble smartwatches written in C (watch-side) and JavaScript (phone-side). It displays time, date, step count, battery level, and real-time weather. It targets three Pebble platforms: basalt, diorite, and emery.

## Build Commands

```bash
pebble build          # Compile for all platforms
pebble clean          # Clean build artifacts
pebble install        # Deploy to connected watch or emulator
pebble logs           # View watch logs
pebble analyze-size   # Analyze binary size
```

There is no test suite or linter configured for this project.

## Architecture

### C (Watch-side) — `src/c/`

- **pebble-mesh.c** — Main entry point. Handles window lifecycle, UI rendering, mesh border animation (frame-based at 50ms intervals, 500 frames), time/date display, and the typewriter text animation.
- **config.c / config.h** — Persistent storage for settings, theme management (dark/light/dynamic sunrise-sunset/dynamic quiet-time), and AppMessage inbox handler for receiving config from phone.
- **weather.c / weather.h** — Weather display: maps WMO condition codes to icons, renders temperature and location text.
- **steps.c / steps.h** — Step count display using Pebble Health API, progress bar rendering against configurable daily goal.
- **battery.c / battery.h** — Battery status icon and percentage display.
- **plugin.c / plugin.h** — Plugin corners (`INFO_TYPE_PLUGIN`): value text (a plugin's clock time such as an event's "13:00" is reformatted from its timestamp in the watch's 12h/24h style, e.g. "1:00p"; or a countdown to an end time, moving on to the next entry such as the next calendar event by itself), a small second line (title/name) when there is no icon, and an optional icon pushed from a phone plugin: the colored `image` on color watches, else the monochrome `icon` drawn in the text color, persisted per corner (persist keys 40-63).

The display layout uses four corner quadrants: weather icon (upper-left), temperature+location (upper-right), steps+progress (lower-left), battery (lower-right).

### JavaScript (Phone-side) — `src/pkjs/`

- **index.js** — Handles weather fetching (Open-Meteo API for weather/sunrise-sunset, BigDataCloud for reverse geocoding), GPS location, and relays settings to the watch via AppMessage keys.
- **config.js** — Pebble Clay settings UI schema definition (theme, step goal, temperature unit, animations, location).
- **plugins.js** — Pebble plugin support (phone app 2.0+): adds installed plugins' values as a "Plugins" group to the corner selects and subscribes to them with `Pebble.subscribeToSource`. A no-op on phone apps without plugin support.

### Watch↔Phone Communication

Uses Pebble AppMessage with keys defined in `package.json` under `messageKeys`: `WEATHER_TEMPERATURE`, `WEATHER_LOCATION`, `WEATHER_CONDITION`, `WEATHER_IS_DAY`, `WEATHER_REQUEST`, `WEATHER_LOCATION_CONFIG`, `COLOR_THEME`, `STEP_GOAL`, `TEMPERATURE_UNIT`, `ENABLE_ANIMATIONS`.

### Resources

Weather icons, step icon, and battery icon each have light/dark variants in `resources/images/`. All resources are declared in `package.json` under `resources.media`.

## Key Details

- Uses Pebble SDK 3 with WAF build system (`wscript`)
- Settings UI powered by `pebble-clay` dependency
- Weather refreshes every 30 minutes
- Debug logging uses `APP_LOG()` macro


## Contributors

Contributors are credited in the `CONTRIBUTORS` section of `README.md`. When you help someone with a change to this project:

1. Check whether they are already listed there (compare their GitHub username, or their name from `git config user.name`). If they are, do nothing and don't bring it up.
2. Otherwise ask once, before committing or opening the pull request, whether they want to be added. It is optional: if they decline, carry on without it and don't ask again.
3. If they agree, ask which name and GitHub profile to show and add a line at the end of the list: `- Name (https://github.com/username)`. Never add someone, or publish their name, without their OK.
