# Guide for developers and AI coding tools

This file explains how Last Light is put together, so that a person or an AI coding assistant can make changes safely. Read it before you edit the code.

## What it is

- A Pebble watchface for the **Pebble Time 2** only (platform `emery`: 200×228 pixels, 64 colours, touch screen).
- The same C code also builds a **watch app** (Last Light App). The compile-time switch is `LL_APP` in `src/c/main.c`: 0 for the face, 1 for the app. `app/build.sh` sets it by adding `app/app_mode.h`, and swaps in `app/app_mode.js` so the phone code knows it's the app (it then also handles the app grid).
- Pebble apps have two halves. The **C half** runs on the watch, and the **JavaScript half** (`src/pkjs/`) runs inside the Pebble app on the phone. They talk through AppMessage, using the keys listed in `package.json` under `pebble.messageKeys`.

## Files

| File | Runs on | What it does |
|---|---|---|
| `src/c/main.c` | watch | Settings, phone data, face layout, rows, full-screen views, compass, battery estimate, AppMessage inbox, button and touch handling |
| `src/c/map.c`, `map.h` | watch | Day, night and twilight per pixel; map colours, snow, relief, clouds, city lights, sun, moon and location marker; flat and Robinson projections; the scaled big map |
| `src/c/astro.c`, `astro.h` | watch | Sun and moon positions, sunrise and sunset, golden hour, and degree-based trig on Pebble's integer tables |
| `src/c/gfx.c`, `gfx.h` | watch | Direct frame-buffer drawing: anti-aliased text from our own glyph atlases, icons, lines, fills, clipping |
| `src/c/gen_layout.h` | watch | **Generated** by `tools/gen_assets.py`: map size and position, row and box geometry, table sizes. Don't edit by hand |
| `src/pkjs/index.js` | phone | Location (snapped to a ~1 km grid), the weather plugin, tides (official services via `tide_stations.js`, else Open-Meteo Marine), hourly extras (sea, air pressure, rain, air quality), cloud cover, monthly WMM.COF check, settings handling, sending queue |
| `src/pkjs/config.js` | phone | The settings themselves (Clay items, grouped in sections with ids) |
| `src/pkjs/page.js` | phone (inside the settings page) | How the settings page looks and works: the list in screen order, dragging, watch preview, preset tabs, pictures, pickers, undo, hiding settings that don't apply. Reads and sets Clay's items, never stores anything itself |
| `src/pkjs/backup.js` | phone (inside the settings page) | Makes and reads backup codes. Its table is what old codes mean, so it never changes: new settings travel by name |
| `src/pkjs/pics.js` | phone (inside the settings page) | Small pictures of the full screens for the settings page's lists |
| `src/pkjs/preview.js` | phone (inside the settings page) | Generated: `src/c` as WebAssembly, which draws the settings page's watch preview and pictures. Rebuild with `tools/preview/build.py` after changing `src/c` or `resources/data` |
| `src/pkjs/presets.js` | phone | Four setting presets and the schedule that switches them (time of day, at work or home, near the coast). Presets live on the phone; the page always edits the active one |
| `src/pkjs/app_mode.js` | phone | `false` here; the app build swaps in `true` |
| `src/pkjs/tz.js` | phone | World clock cities and daylight-saving rules |
| `src/pkjs/wmm.js` | phone | World Magnetic Model 2025, so the compass can show true north |
| `tests/phone.js`, `tests/units.py`, `tests/heading.py` | your computer | Quick tests: the phone side with a made-up phone, live settings and backup codes (`node tests/phone.js`), and the watch's unit conversions against exact arithmetic (`python3 tests/units.py`), and the steadied compass heading (`python3 tests/heading.py`). Run them after changing `src/pkjs`, or a conversion or the compass in `main.c` |
| `tools/gen_assets.py` | your computer | Bakes `resources/data/*.bin` and `gen_layout.h` from map data, fonts and icon PNGs |
| `tools/gen_icons3d.py` | your computer | Bakes the 3D icon style (`resources/data/icons3d.bin`, `src/c/gen_icons3d.h`): each shaded icon lit from 16 directions. The watch reads them from flash as it draws |
| `tools/gen_sky.py`, `tools/gen_tzmap.py`, `tools/gen_tide_stations.py` | your computer | Bake the sky map's stars, the time zone borders and the list of tide stations |
| `resources/data/*.bin` | watch | Baked fonts, icons, maps (flat `_eq`, Robinson `_rb`), colour table and cities |
| `app/` | build | Companion app manifest (own UUID, plus ReadApps and LaunchApps for the app grid), `app_mode.h`, `app_mode.js`, menu icon and `build.sh` |
| `docs/design/` | none | Design drafts and the original spec, kept for history |

## How data flows

1. The watch starts and sends `HELLO`. The phone replies with location, settings, weather, tides, world clocks and declination.
2. The phone sends messages one at a time through a queue in `index.js` (`queue`, `sending`). Keep that, because Pebble drops overlapping sends.
3. `main.c` handles everything in its inbox handler. The `SET(KEY, field)` and `SETM(KEY, field)` macros copy a setting into `s_set` (`SETM` also redraws the map).
4. Settings and the latest data are saved on the watch with `persist_write_data`, so the face works without the phone.

## Recipes

**Add a setting**

1. Add the key to the **end** of `pebble.messageKeys` in **both** `package.json` and `app/package.json`. Keys are numbered by their place in the list, so a key added in the middle renumbers the ones after it.
2. Add the control to `src/pkjs/config.js`. Select values are strings.
3. Add a field to the **end** of `Settings` in `main.c`, below the "append new settings here" comment. Then update `SETTINGS_LEN` to end at the new last field. Older saved settings are a prefix of the struct, so they still load.
4. Give it a default in `DEFAULT_SETTINGS`, clamp it in `sanitise_settings()`, and read it in the inbox handler with `SET` or `SETM`.
5. If an old setting is replaced, migrate it in both `migrateSettings()` in `index.js` and the load code in `main.c`. See `tl1`/`tl2` becoming `tla`/`tlb` for an example.

**Settings page.** `page.js` lays the page out as one list in screen order (`drawList`): cards for the map, the time and rows 1 to 4, then groups for what affects the whole face. The list is what sets `POS_MAP`, `POS_TIME` and the row keys, and the watch leaves out empty rows, so there is no separate order to choose. A row's own items live in the `CR` keys. A new item in `config.js` shows up by itself, in the card or group its section maps to; new row items appear in the item picker, under a heading if they are added to `ITEM_GROUPS`. Selects with a few short choices become buttons, the rest stay Clay controls. Sliders become less/more buttons, because Clay's slider changed when a finger scrolled past it. `PAGE_MINI` is an old switch that is no longer shown; the key stays so that old settings and backup codes still read. In the real Pebble app Clay's style sheet comes after `page.js`'s, so test new styles both ways. In `page.js`, add it to `SHOW` if it only matters with another setting, or to `PICTURES` for picture choices. The preview runs the watch's C code (`preview.js`): run `python3 tools/preview/build.py` after any change to `src/c` or `resources/data`, and `--check` before a release. `stack` and `rowState` in `page.js` still copy the row rules of `compute_layout()` and `row_shown()` for the list and the places to tap. Plugin readings (ids 200-244) come from `plugins.js` in `clay.meta.userData.plugins`; their ids differ between phones, so backup codes also carry their names. All settings must survive a save untouched: never rename a `messageKey` or an option `value`.

**Live settings.** In newer Pebble apps `window.Pebble.sendMessage` exists in the settings page and `configmessage` in `index.js`, so `page.js` sends every change as it's made and `index.js` passes on only the values the watch hasn't confirmed (`watchHas`). Everything must also work without them: then Save hands the page over through `webviewclosed`. Don't set `configPage` in `package.json`: it would replace this page for everyone. Undo keeps whole setups (`steps` in `page.js`), so a new setting needs nothing extra.

**Watchface memory.** The face has only a few KB of heap to spare (check with `pebble logs`, then install another app: the exit line shows "Heap Usage"). When it runs out, AppMessage can't allocate its inbox and every message from the phone is dropped, so settings stop reaching the watch with no other sign. Put big app-only features behind `#if LL_APP` and test an update from the store version, which shows this at once.

**Add a row type**: add a `ROW_*` value in `main.c`, draw it in the row drawing switch, and add it to `ROWS` in `config.js`.

**Add a full-screen view**: add an `A_*` value in `main.c` (before `A_N`), draw it in the view code, add it to `ACTIONS` in `config.js`. The app reaches views the same way as the face (flick, taps, swipes). Back closes a view; Up, Down and Select only do something on the world time and timer screens.

**Change the map, fonts or icons**: edit `tools/gen_assets.py` or the PNGs in `resources/icons/`, then run the tool. It needs Natural Earth 50 m land, Natural Earth 10 m geography regions, and ERA5 climatology and elevation arrays. See the docstring at the top of the tool. Commit the new `.bin` files and `gen_layout.h`. If you change an icon PNG that has a 3D version, also run `python3 tools/gen_icons3d.py`.

## Rules and traps

- **No FPU.** Doubles are emulated in software. The map does its per-pixel work in fixed point (Q16 and degrees ×10⁴) and only every few minutes. Keep per-frame work to integer maths.
- **Memory is tight.** Large buffers are static, and nothing should `malloc` per frame. Each persisted struct must fit in `PERSIST_DATA_MAX_LENGTH` (256 bytes). `_Static_assert`s check this.
- **Colours** are Pebble 8-bit `0b11RRGGBB`. The frame buffer is one byte per pixel. Use `gfx_*`, and draw only between `gfx_begin()` and `gfx_end()`.
- **Text** uses our own 2-bit glyph atlases, because Pebble renders custom fonts in 1 bit. Pen x positions are in quarter pixels.
- **Keep the UUIDs.** The face is `6a1f3c2e-…` and the app is `9416b341-…`. Changing either makes the store and watches treat it as a different program.
- **Raise the version** in `package.json` and `app/package.json` for every release. The appstore refuses a version it already has.
- **Privacy.** Always pass location through `snapToGrid()` before a web request. Don't add analytics.
- **Time** is 32-bit `time_t` on the watch, so it has the 2038 limit.
- **Touch.** Watchfaces get no touch events on current firmware. `apply_inputs()` asks for touch whenever `touch_service_is_enabled()` is true, so the face's tap and swipe settings will work if firmware ever allows it. Until then the face uses `accel_tap_service` (a wrist flick).
- **Test builds.** Put forced settings in `src/c/test_override.h` (git ignores it). Delete it and run `rm -rf build` before a release build, because waf caches.

## Build and test

```
uv tool install pebble-tool        # or: pip install pebble-tool
pebble sdk install latest
pebble build                       # watchface: build/*.pbw
sh app/build.sh                    # app: build-app/build/build-app.pbw
pebble install --emulator emery    # add --vnc on a machine with no display
pebble screenshot shot.png
```

The emery emulator has no compass, so the compass view shows "--" there.

## Test touch without a person

The SDK's emulated Pebble Time 2 has a working touch screen, but `pebble` has no command for it (checked with pebble-tool 5.5.1 and SDK 4.44). `tools/emu_touch.py` sends the touches through the emulator's VNC server, so no person or display is needed:

```
(cd build-app && pebble install --emulator emery --vnc)   # the app; build it first with sh app/build.sh
python3 tools/emu_touch.py tap 100 114            # watch pixels, 0 0 is the top left
python3 tools/emu_touch.py doubletap 100 114
python3 tools/emu_touch.py hold 100 114 --ms 900
python3 tools/emu_touch.py swipe left             # or right, up, down, or x0 y0 x1 y1
python3 tools/emu_touch.py drag 100 180 100 60 --hold 700   # hold still, then slide
pebble screenshot --emulator emery --vnc --no-open shot.png
```

- Pass `--vnc` to every `pebble` command. Without it pebble-tool restarts the emulator with VNC off.
- Leave a second or two after a touch before the screenshot, so the watch has drawn the change.
- If the install can't connect because the machine has no IPv6, change `("", self.port)` to `("0.0.0.0", self.port)` in the installed `pypkjs/runner/websocket.py`.
- If you write your own VNC client: send a SetEncodings message first, or every touch lands on 0,0. The VNC picture is 208 wide for a 200 pixel screen, so x needs scaling.
- `touch_service_subscribe` with an `APP_LOG` of `type`, `x` and `y` is the quickest check that touches arrive (`pebble logs --emulator emery --vnc`).
- Use the app build, because the face doesn't get touch. On default settings a swipe up opens the calendar, a tap on the time opens the app grid and a swipe right opens health.

## Custom rows and map items

Custom rows, the date row, map pop-ups and the battery row draw from one item catalogue (`IT_*` in `main.c`, `ITEMS` in `config.js`; keep the numbers in step). `item_get` fills an item, `draw_items` lays out up to four in a row and drops what doesn't fit. To add an item: add an `IT_*` value before `IT_N`, a case in `item_get`, and an entry in `ITEMS`.
