# Code map

What is in which file, and how data gets around. The first lines of each file say more, and why it's done that way.

Last Light has two halves. The **watch program** (`src/c`, C) draws everything and works without the phone for as long as its saved data is good. The **phone script** (`src/pkjs`, JavaScript) runs in the Pebble app while the watch shows Last Light, and does what the watch can't: go online, find the place, show the settings page. The watchface and the app version are built from the same source.

## Watch program: `src/c`

Each `.c` file has a header that says what others may use. Generated files start with `gen_`. Numbers shared by several files start with `g_`, and what one file keeps to itself starts with `s_`.

| Files | What they do |
|---|---|
| `main.c` | Starts everything, and passes on what the system says: minutes, battery, health, connection |
| `settings` | The settings, what their numbers mean, their limits, saving and loading |
| `phone_data`, `plugin_readings`, `holidays`, `time_zones` | What the phone sent, and saving it |
| `messages`, `message_values` | Receiving from the phone, and saying hello |
| `saved` | The list of storage numbers |
| `screen`, `views`, `input` | Which screen is open, moving between them, and taps, swipes, flicks and buttons |
| `seconds` | When the big time shows its seconds, and the tick each minute or second |
| `face` | Where the parts of the face go, and when the map is drawn again |
| `rows`, `items`, `popups`, `top_left`, `time_box`, `weather_graph`, `row_parts` | The parts of the face. `items` are the single readings that your own rows, the date row and the pop-ups all use |
| `view_*` | One file for each full screen |
| `compass`, `clocks`, `app_grid`, `auto_close`, `buzz` | The heading, stopwatch and timer, the grid of apps, closing by itself, chimes and buzzes |
| `map`, `map_shading`, `map_seasons`, `map_projection`, `map_file`, `city_lights` | The map: a colour for each pixel from the sun, the land, snow and clouds |
| `astro`, `sun`, `sky`, `tides`, `health`, `battery` | Working things out: sun and moon, events in the sky, the tide between two high waters, health totals, how long the battery lasts |
| `gfx`, `icons` | Drawing text, icons and lines into the frame buffer |
| `dates`, `time_format`, `units`, `numbers`, `timers` | Small tools |

## Phone script: `src/pkjs`

| Files | What they do |
|---|---|
| `index.js` | Starts everything |
| `updates.js` | What to send the watch, and when |
| `watch.js`, `web.js`, `store.js`, `geo.js` | Sending one message at a time, downloading, saving, distances and the 1 km grid |
| `location.js`, `elevation.js`, `magnetic.js`, `magnetic_model.js` | The place, the height, and how far north on a compass is from true north |
| `weather.js`, `extras.js`, `clouds.js` | The Pebble app's weather plugin, and what it doesn't have, from Open-Meteo |
| `tides.js`, `tide_services.js`, `tide_model.js`, `coast.js`, `shore.js` | Tides from an official service or from a model, and the closest shore |
| `world_clocks.js`, `time_zones.js`, `holidays.js`, `phone_battery.js`, `plugins.js`, `app_grid.js` | One job each, as they're named |
| `config.js` | Every setting and its options |
| `presets.js`, `schedule.js`, `migrate.js`, `watch_settings.js` | The four presets, switching between them, settings from older versions, and the settings as the watch gets them |
| `settings_page.js` | Opens the settings page and takes its changes |
| `page.js`, `page_*.js`, `backup.js` | These run *in* the settings page, not in the script. `page.js` says how they get there and what they can't do |

Data, not code: `coast_data.js`, `holplaces.js`, `tide_stations.js`, `pics.js` (pictures of the screens) and `preview.js` (the watch program for the settings page's pictures).

## The rest

| Folder | What's in it |
|---|---|
| `app/` | What the app version has different, and `build.sh` |
| `resources/` | `data/` is generated; `fonts/` and `icons/` are what it's made from |
| `tools/` | The programs that make the generated files. The start of each says what it needs |
| `tests/` | See "Tests" in [AGENTS.md](../AGENTS.md) |
| `data/`, `holidays/` | Files that phones download from this repository: the magnetic model and the public holidays. **Moving or renaming them breaks installed versions** |
| `download/` | The .pbw files of the version in the store |
| `docs/` | This, [decisions.md](decisions.md), pictures for the README, and the drafts from before the first build |

| Generated file | Made by |
|---|---|
| `gen_layout.h`, `fonts.bin`, `icons.bin`, `colours.bin`, `map_*.bin`, `cities_*.bin` | `tools/gen_assets.py`, then `tools/gen_seasons.py` and `tools/gen_antarctica.py` for the maps |
| `gen_icons3d.h`, `icons3d.bin` | `tools/gen_icons3d.py` |
| `gen_sky.h` | `tools/gen_sky.py` |
| `gen_tzmap.h`, `tzmap.bin` | `tools/gen_tzmap.py`, which runs `sample_time_zones.js` |
| `tide_stations.js` | `tools/gen_tide_stations.py` |
| `holidays/holidays.json` | `tools/gen_holidays.js` |
| `preview.js` | `tools/preview/build.py` |
| `coast_data.js`, `holplaces.js` | Tools in the [pebble-plugins](https://github.com/882352340891237/pebble-plugins) repository |

`map_grid.py` (where each pixel of the map is), `flat_icons.py` and `pebble_colours.py` in `tools/` are shared by those, and `displut.json` has the colours as the screen shows them. Running a tool again gives the same file, as long as its inputs haven't changed. The inputs for the maps are large and not in the repository.

## How data gets around

**Starting.** The watch shows what it saved and sends `HELLO`. The phone answers with the settings, then the place, and then everything that depends on the place (`updates.js`). If nobody answers, the watch asks again a few times.

**A setting.** The page changes a value in Clay's form. In a newer Pebble app it goes straight to `settings_page.js`; in an older one all of them go when Save closes the page. The phone stores them, and sends the watch the ones it hasn't confirmed yet. The watch checks each number against the table in `settings.c`, saves it, and draws again.

**A place.** `location.js` finds it, and the watch gets it as it is, for the sun and the tides' arrow. Before anything goes to a website, `snapToGrid()` in `geo.js` moves it to the middle of a cell about 1 km across: `extras.js`, `tide_model.js`, `tide_services.js` and the choice of a tide station in `tides.js` do that.

**A picture on the settings page.** `page_pictures.js` gives the settings to the real watch program, built as WebAssembly, and cuts the part it needs out of the frame buffer.
