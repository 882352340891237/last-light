# Last Light

A watchface for the Pebble Time 2 (emery, 200×228). Its look is heavily inspired by [Last Time](https://github.com/mgerb/last_time) by mgerb. It shows a live world map with day, night and graded twilight, plus snow by season, mountain relief, the sun, and the moon in its real phase. Below the map are the time, the date, and rows for weather, tides and health.

<p>
<img src="docs/screenshots/face.png" width="200" alt="The watchface">
<img src="docs/screenshots/big-map.png" width="200" alt="The watchface with the big map">
<img src="docs/screenshots/view-world-clocks.png" width="200" alt="World clocks view">
</p>

## Download

**The easy way:** install from the Pebble appstore in the Pebble app on your phone.

<p>
<a href="https://apps.repebble.com/dfbc05f2b2034286945d1d53"><img src="https://img.shields.io/badge/Pebble%20appstore-Get%20the%20watchface-2ea44f?style=for-the-badge" alt="Get the watchface on the Pebble appstore"></a>
<a href="https://apps.repebble.com/11b9ed73c27f43b9b7a83ef7"><img src="https://img.shields.io/badge/Pebble%20appstore-Get%20the%20app%20version-0969da?style=for-the-badge" alt="Get the app version on the Pebble appstore"></a>
</p>

**Or download the file yourself** (the same version as the store, 0.5.4):

<p>
<a href="https://github.com/882352340891237/last-light/raw/main/download/last-light.pbw"><img src="https://img.shields.io/badge/Download-Watchface%20(.pbw)-2ea44f?style=for-the-badge" alt="Download the watchface .pbw"></a>
<a href="https://github.com/882352340891237/last-light/raw/main/download/last-light-app-version.pbw"><img src="https://img.shields.io/badge/Download-App%20version%20(.pbw)-0969da?style=for-the-badge" alt="Download the app version .pbw"></a>
</p>

1. Tap a download button on your phone. The file saves to your Downloads.
2. Open the file and choose the **Pebble** app. The Pebble app offers to install it on your watch.
3. That's it. Open the settings from the Pebble app (the gear next to the face).

The code on this page is often newer than the download. The download always matches what's in the store.

## Made with Claude

Last Light was vibe coded: the whole thing, from the research and design drafts to the C code, the phone code, the map data pipeline and these docs, was written by Claude (Anthropic's AI model) in conversation with its owner, who described what they wanted, tested it on a real watch and gave feedback. No line was written by hand. Read the code with that in mind, and feel free to keep going the same way: [AGENTS.md](AGENTS.md) is written so that another AI coding tool can pick it up.

## Two ways to use it: watchface or app

This repository holds two programs built from the same code. Take whichever you want, or both.

| | **Last Light** (watchface) | **Last Light App** (watch app) |
|---|---|---|
| What it is | The face you see all day | The same face as an app, plus full-screen views |
| Where to get it | [The Pebble appstore](https://apps.repebble.com/dfbc05f2b2034286945d1d53) | [The Pebble appstore](https://apps.repebble.com/11b9ed73c27f43b9b7a83ef7) ("Last Light App Version"), or build it from this source |
| Opening views | A wrist flick opens one view you choose | The same wrist flick, plus the taps and edge swipes you choose, including "rotate through all views" (Back closes a view, then exits; on world time, Up and Down step one time zone west or east, one city each, and Select jumps to UTC) |
| Views stay open | For a set time | For the same set time (the screen the app opens on stays until you close it) |
| Build | `pebble build` | `sh app/build.sh` |

The views are world clocks on a big map, sun and moon with golden hour, an hourly weather graph, a tide chart, health, a calendar, a compass and a full-screen compass. Both programs share settings code, so the settings page looks the same.

## Using the watchface and the app together

This is how the two are meant to be used: the watchface all day, and the app one button-hold away for the compass or world clocks.

1. Install both from the Pebble appstore: [Last Light](https://apps.repebble.com/dfbc05f2b2034286945d1d53) (the watchface) and [Last Light App Version](https://apps.repebble.com/11b9ed73c27f43b9b7a83ef7) (the app).
2. Make Last Light your watchface.
3. On the watch, open **Settings > Quick Launch**, highlight a button (Up or Down works well) and press Select, then pick **Last Light App**.
4. From the watchface, hold that button for about 2 seconds. The app opens straight on the compass. To open it on world clocks or another screen instead, change **The app opens on** in the app's own settings (in the Pebble phone app, open Last Light App Version and tap Settings).
5. Tap and swipe in the app to see more. Leave it, and it closes itself and goes back to your watchface after 30 seconds (change this with **The app closes back to the face after**).

**More on the compass.** In the app, tap the small compass for the full-screen compass. It shows true north and guides calibration. *True north* is the direction to the North Pole, the north on maps. A magnetic compass points to *magnetic north* instead, which can be 20 degrees or more away; the phone works out that difference (the declination) for where you are, and the compass adds it. The dial says TRUE NORTH when it does this, and MAG NORTH until the phone has sent a location. On calibration: Pebble calibrates the compass by itself whenever it's in use, and the guide gets you to tilt the watch every way, which is what calibration needs. It appears on its own when the compass asks for calibration, and a tap on the middle brings it back.

## Touch on the watchface

Right now Pebble only gives touch to watch apps, not watchfaces. That is why the watchface uses a wrist flick and the app exists. The watchface already asks for touch whenever the watch offers it. If a future Pebble firmware allows touch on watchfaces, the face's tap and swipe settings ("Taps and swipes" on the settings page) start working without any code change. Most of the app's extras could then move into the face. See `apply_inputs()` in `src/c/main.c`.

## Screens

| Map looks | | | |
|---|---|---|---|
| <img src="docs/screenshots/face.png" width="160"><br>Atlas (default) | <img src="docs/screenshots/map-colour.png" width="160"><br>Colour | <img src="docs/screenshots/map-height.png" width="160"><br>Height colours | <img src="docs/screenshots/map-no-colour.png" width="160"><br>No colour |

| Views (wrist flick on the face; flick, taps and swipes in the app) | | | |
|---|---|---|---|
| <img src="docs/screenshots/view-world-clocks.png" width="160"><br>World clocks | <img src="docs/screenshots/view-sun-moon.png" width="160"><br>Sun and moon | <img src="docs/screenshots/view-tides.png" width="160"><br>Tides | <img src="docs/screenshots/view-health.png" width="160"><br>Health |

| <img src="docs/screenshots/view-calendar.png" width="160"><br>Calendar | <img src="docs/screenshots/view-compass.png" width="160"><br>Compass | <img src="docs/screenshots/other-rows-no-colour.png" width="160"><br>Other rows, no colour | |
|---|---|---|---|

Screenshots are from the Pebble emulator with a test location in London, made-up tide times and the clock moved to a crescent moon. Map-look and view pictures are from v0.4.0.

## Install

**The watchface:** install **Last Light** from the [Pebble appstore](https://apps.repebble.com/dfbc05f2b2034286945d1d53) in the Pebble app on your phone.

**The app:** install **Last Light App Version** from the [Pebble appstore](https://apps.repebble.com/11b9ed73c27f43b9b7a83ef7), or build it from this source. Install the Pebble SDK (see Build below), run `sh app/build.sh`, then copy `build-app/build/build-app.pbw` to your phone, open it and choose the Pebble app. You can build the watchface the same way with `pebble build`.

When asked, allow **Location** (for your place on the map, sunrise and sunset, and tides), **Health** and **Internet**. Open the settings from the Pebble app: go to the watchfaces (or apps) list and tap the gear icon.

Weather comes from the Pebble app's own weather settings, so the units and location you set there apply.

## Settings

The settings page has these sections, in screen order: Presets, Layout, Map, Time, date and units (including the date row), Custom rows, Health, Location, Wrist flick, Taps and swipes, World clocks, App grid and Bluetooth. A switch at the top resets everything to the defaults.

## Privacy

- Your location stays on your phone, apart from the requests below.
- Before any web request, the location is rounded to a fixed grid of about 1 km.
- Tides come from the official service for your country where there is one (see below), otherwise from Open-Meteo Marine. If you turn cloud cover on, it comes from the Open-Meteo forecast. About once a month the phone also checks this repository for a newer magnetic model file. Those are the only web requests the face makes.
- There are no analytics, accounts or tracking.

Why so many web permissions? Each country runs its own official tide service, so all of them are listed, but your phone only contacts the one for where you are, about once a day or after you move 10 km. Open-Meteo is used for tides elsewhere and for optional cloud cover, and GitHub for a monthly compass model check. Only a rounded location is ever sent.

## How it's built

For a detailed map of the code, written so that people and AI coding tools can pick it up quickly, see [AGENTS.md](AGENTS.md). The design drafts that led here, including a Casio-style layout that was considered and set aside, are in [docs/design](docs/design/). The history of each version is in [CHANGELOG.md](CHANGELOG.md).


- `src/c/map.c` works out the sun's altitude for each pixel (NOAA solar equations) and sorts it into day, three twilight bands and night. It also draws your location, the sun and the moon.
- `src/c/astro.c` works out the positions and phases of the sun and moon, plus sunrise and sunset.
- `src/c/gfx.c` draws text and icons straight into the frame buffer. Text uses 4-level anti-aliased glyph atlases, because Pebble's custom fonts render in 1 bit.
- `src/c/main.c` handles the layout, settings, views, battery estimate, compass and phone messages.
- `src/pkjs/index.js` handles the weather plugin, location, tides (cached, and fetched again daily or after a move of more than 10 km; the arrow to the water is worked out again every hour), cloud cover and the Clay settings page.
- `src/pkjs/tide_stations.js` lists the official tide stations (LINZ, NOAA, CHS, Marine Institute). `tools/gen_tide_stations.py` rebuilds it from those services.
- `src/pkjs/tz.js` holds the world clock cities and their daylight saving rules.
- `src/pkjs/wmm.js` holds the World Magnetic Model 2025, so the compass points to true north. See *Magnetic model updates* below.
- `tools/gen_assets.py` bakes `resources/data/*.bin` from Natural Earth, ERA5, the fonts and the icon PNGs. The baked files are already in the repository, so you only need this tool if you want to change the map.

### Build

You need the Pebble SDK (`pip install pebble-tool` or `uv tool install pebble-tool`, then `pebble sdk install latest`).

```
pebble build                                   # the watchface: build/*.pbw
sh app/build.sh                                # the companion app: build-app/build/build-app.pbw
pebble install --emulator emery                # try it in the emulator (add --vnc with no display)
```

### Tide sources

The phone picks the nearest official station within 25 km and falls back to Open-Meteo Marine if there is none or the service fails:

| Where | Service |
|---|---|
| New Zealand | LINZ tide predictions for the standard ports (yearly tables) |
| United States and territories | NOAA CO-OPS high and low predictions |
| Canada | Canadian Hydrographic Service (IWLS API) |
| Ireland | Marine Institute tide predictions (ERDDAP) |
| Mainland Norway | Kartverket (any point on the coast) |
| Everywhere else | Open-Meteo Marine (global model; harbour times can run early) |

None of these need an API key. To refresh the station list, run `python3 tools/gen_tide_stations.py`.

### Magnetic model updates

The compass uses the World Magnetic Model 2025, which is valid until the end of 2029. NOAA and the British Geological Survey publish the next model (WMM2030) in late 2029. When it's out, replace `data/WMM.COF` in this repository with the new coefficient file from NOAA. Once a month the phone fetches that file from the repository's `main` branch and uses it if it's newer, so watches pick up the new model without a rebuild. (This only works while the repository is public; otherwise the built-in 2025 model is used.) If no newer model arrives, the 2025 model's values are held at their 2030 figures rather than extrapolated further.

## Licence

Last Light is free software under the **GNU General Public License v3.0**. See [LICENSE](LICENSE).

## Credits and attributions

### Inspiration

Last Light is original code, but it was shaped by studying these watchfaces and watches. Thank you to their makers.

- **[Last Time](https://github.com/mgerb/last_time)** by mgerb (GPL-3.0): the layout (top-left status block, map, big time box and rows) and the choice of Terminess and DSEG7 fonts.
- **[pebble-lcd-worldtime](https://github.com/michaellunzer/pebble-lcd-worldtime)** by michaellunzer: the closest existing Casio-style world-time map face, studied for the Casio-style draft in `docs/design/`.
- **[pebble-day-night](https://github.com/rengianforte/pebble-day-night)** by rengianforte: a day and night world map on Pebble.
- **[watchface-digital-classic](https://github.com/dantoth24/watchface-digital-classic)** by dantoth24: studied while researching map faces.
- Closed-source Pebble faces looked at for ideas: *Quartz* by Dalpek, *SolarWorld*, *Mercator*, *Sorta Modular*, *Sun Time Slide* and *DayNight Timezones 2*.
- The **Casio AE-1200** world-time watch, for the Casio-style draft.

### Data, fonts and libraries

- **Fonts:** *Terminess Nerd Font* (based on Terminus) and *DSEG7 Classic Mini* by keshikan. Both are under the SIL Open Font License 1.1, and their licences are in `resources/fonts/`. They are bundled unchanged as sources for the baked glyph atlases.
- **Map data:** *Natural Earth* land, geography regions and populated places (public domain), from naturalearthdata.com.
- **Snow, elevation, vegetation, lakes and bathymetry:** generated using Copernicus Climate Change Service information, 2021–2025. *Modified from ECMWF ERA5 reanalysis data*, retrieved from the Copernicus Climate Data Store and used under the CC BY 4.0 licence. Neither the European Commission nor ECMWF is responsible for any use of this information.
- **Tides and cloud cover:** *Weather data by [Open-Meteo.com](https://open-meteo.com/)*. The data is under CC BY 4.0. Tides use the Open-Meteo Marine API where there's no official service, which is a global model, so harbour times can run early compared with official tables.
- **New Zealand tides:** *Sourced from Toitū Te Whenua Land Information New Zealand* tide predictions, licensed for reuse under CC BY 4.0.
- **United States tides:** NOAA CO-OPS tide predictions (public domain in the United States).
- **Canadian tides:** *Contains information licensed under the Open Government Licence – Canada*, from Fisheries and Oceans Canada, Canadian Hydrographic Service.
- **Irish tides:** Marine Institute tide predictions, under CC BY 4.0.
- **Norwegian tides:** *Data from Kartverket* (Norwegian Mapping Authority), under CC BY 4.0.
- **Weather:** the Pebble app's built-in weather plugin.
- **Compass declination:** *World Magnetic Model 2025* from NOAA NCEI and the British Geological Survey (public domain in the United States).
- **Sun position:** NOAA solar calculation equations.
- **Settings page:** *Clay* by Pebble Technology (MIT licence), via `@rebble/clay`.
