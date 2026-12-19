# Terminator (placeholder name)

A Pebble Time 2 (emery, 200×228) watchface with a live world map showing day, night and graded twilight. It also shows snow by season, mountain relief, the sun, and the moon in its real phase. Below the map are the time, date, weather, tides and health.

## Install on your phone

1. Copy `terminator.pbw` (one folder up) to your phone, for example by emailing it to yourself or saving it to cloud storage.
2. Open the file on the phone and choose the **Pebble** app. The app offers to install it on the watch.
3. If asked, allow **Location** (needed for the map crosshair, sunrise and sunset, and tides), **Health** and **Internet**.
4. Open the face's settings from the Pebble app (watchfaces list, then the gear icon).

Weather comes from the Pebble app's own weather settings, so the units and location you set there apply.

## Settings (defaults)

| Group | Setting | Default |
|---|---|---|
| Map | Colour or no colour, flat or Robinson | Colour, flat |
| Map | Mountains: off, height tint, or tint plus sun shading | Tint plus sun shading |
| Map | Seasonal snow | On |
| Map | Border none/white/grey, rounded corners | None, square |
| Location | Phone location or manual lat/lon | Phone |
| Tides | Shift high or low tides (−120 to +120 min) | 0 |
| Layout | Row order (6 orders), two-week calendar instead of tide and health rows, 24-hour clock, second time zone, feels-like temperature | Weather, tide, health; off; 24 h; UTC; off |
| Health | Steps target, sleep target | 10,000; 8 h |
| Compass | Off, or shown on a wrist flick for 5/10/20/30 s | Off |
| Bluetooth | Vibrate on disconnect and reconnect | On |

## How it's built

- `src/c/map.c`: works out the sun's altitude for each pixel (NOAA solar equations) and sorts it into day, three twilight bands and night. It recomputes every 5 minutes, which takes about 10 to 15 ms on the emulator. It also draws the crosshair, the sun and the moon.
- `src/c/astro.c`: positions and phase of the sun and moon, plus sunrise and sunset.
- `src/c/gfx.c`: draws text and icons directly into the frame buffer. Text uses 4-level anti-aliased glyph atlases, because Pebble's own custom fonts render in 1 bit.
- `src/c/main.c`: layout, settings, battery-life estimate, compass, and phone messages.
- `src/pkjs/index.js`: the weather plugin subscription, location, fetching and caching tides (refetched daily or after a move of more than 20 km), and the Clay settings page.
- `tools/gen_assets.py`: bakes `resources/data/*.bin` from these sources:
  - Natural Earth 1:50m land
  - ERA5 monthly snow climatology for 2021–2025
  - ERA5 surface elevation
  - the two fonts
  - the icon PNGs

  Re-run it with the paths to those sources.

Build: `pebble build` (SDK 4.44). Emulator: `pebble install --emulator emery --vnc`.

## Credits and licences

- Layout inspired by **Last Time** by mgerb (GPL-3.0).
- Fonts: **Terminess Nerd Font** (Terminus, OFL) and **DSEG7 Classic Mini** (OFL). Licences are in `resources/fonts/`.
- Land: **Natural Earth** (public domain).
- Snow and elevation: **Copernicus Climate Change Service ERA5** (contains modified Copernicus information).
- Tides: **Open-Meteo** (CC BY 4.0). Weather: the Pebble app weather plugin.
