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

**Or download the file yourself** (the same version as the store, 0.8.10):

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
| Opening views | A wrist flick opens one view you choose | The same wrist flick, plus the taps and swipes you choose (anywhere on the screen; tapping the time opens the app grid by default), including "rotate through all views" (Back closes a view, then exits; on world time, Up and Down step one time zone west or east, one city each, and Select jumps to UTC) |
| Views stay open | For a set time | For the same set time (the screen the app opens on stays until you close it) |
| Build | `pebble build` | `sh app/build.sh` |

The views are world clocks on a big map, sun and moon with golden hour, an hourly weather graph, a tide chart, health, a calendar, a compass and a full-screen compass. Both programs share settings code, so the settings page looks the same.

**Using the app with the face.** The two are meant to work together: wear the watchface, and put Last Light App on a Quick Launch button (on the watch: Settings > Quick Launch). Holding that button for a couple of seconds on the face then opens the app straight on the compass, or on whichever screen you pick under **The app opens on** in the app's own settings, and the app goes back to the face by itself after 30 seconds (setting). In the app, tap the small compass for the full-screen compass. It shows true north and guides calibration. *True north* is the direction to the North Pole, the north on maps. A magnetic compass points to *magnetic north* instead, which can be 20 degrees or more away; the phone works out that difference (the declination) for where you are, and the compass adds it. The dial says TRUE NORTH when it does this, and MAG NORTH until the phone has sent a location. On calibration: Pebble calibrates the compass by itself whenever it's in use, and the guide gets you to tilt the watch every way, which is what calibration needs. It appears on its own when the compass asks for calibration, and a tap on the middle brings it back.

## Touch on the watchface

Right now Pebble only gives touch to watch apps, not watchfaces. That is why the watchface uses a wrist flick and the app exists. The watchface already asks for touch whenever the watch offers it. If a future Pebble firmware allows touch on watchfaces, the face's tap and swipe settings ("Taps and swipes" on the settings page) start working without any code change. Most of the app's extras could then move into the face. See `apply_inputs()` in `src/c/main.c`.

## Features

Almost everything can be changed on the settings page, which shows a live preview of your watch as you go, and has a Reset to defaults button.

| A day passing | Some of the looks | Rows you choose | App version screens |
|:-:|:-:|:-:|:-:|
| <img src="docs/demos/day.gif" width="200" alt="A whole day passing on the map: the night shadow, sun and moon move and the clock runs"> | <img src="docs/demos/looks.gif" width="200" alt="Box colours, map looks and map sizes, and the pop-up compass"> | <img src="docs/demos/rows.gif" width="200" alt="Custom rows, a date row, text colours and grey labels"> | <img src="docs/demos/app-screens.gif" width="200" alt="App version screens: compass, world time, sun and moon, sky, tides, calendar, app grid and timer"> |

The demos use a test location in the Falkland Islands on the December solstice.

### The map

- **Four looks:** atlas (forests, deserts, sea depth and city lights; the default), colour, height colours, or no colour.
- **Flat or Robinson projection, in four sizes:** normal, big, huge, or a big Robinson on the right.
- Snow by season, mountain relief, graded twilight with six darkness levels, a day/night line and optional live cloud cover.
- The sun, the moon in its real phase, and a crosshair on where you are.
- **Pop-ups:** up to eight items over the oceans (battery, heart rate, temperature, steps, next tide and more), placed so nothing jumps around when a number grows.

| <img src="docs/screenshots/face.png" width="150"><br>Atlas, Robinson | <img src="docs/screenshots/map-colour.png" width="150"><br>Colour | <img src="docs/screenshots/map-height.png" width="150"><br>Height colours | <img src="docs/screenshots/map-no-colour.png" width="150"><br>No colour |
|---|---|---|---|
| <img src="docs/features/map-flat.png" width="150"><br>Flat map | <img src="docs/features/map-big.png" width="150"><br>Big map | <img src="docs/features/map-huge.png" width="150"><br>Huge Robinson | <img src="docs/features/map-bigright.png" width="150"><br>Big Robinson on the right |
| <img src="docs/features/popups.png" width="150"><br>Pop-ups over the map | | | |

### The time box

Eight box colours and seven text colours, or let the box follow the sun: your colour by day, pale yellow in golden hour, black with white digits at night. The rows and the top-left area can have their own background and text colour too, or match the box.

| <img src="docs/features/box-0.png" width="110"> | <img src="docs/features/box-1.png" width="110"> | <img src="docs/features/box-2.png" width="110"> | <img src="docs/features/box-3.png" width="110"> | <img src="docs/features/box-4.png" width="110"> | <img src="docs/features/box-5.png" width="110"> | <img src="docs/features/box-6.png" width="110"> | <img src="docs/features/box-7.png" width="110"> |
|---|---|---|---|---|---|---|---|
| White | Pale yellow | Peach | Mint | LCD olive | Sky blue | Grey | Black |
| <img src="docs/features/ink-1.png" width="110"> | <img src="docs/features/ink-2.png" width="110"> | | | | | | |
| Orange on black | Red on white | | | | | | |

### Rows and icons

- **Four rows** to choose from: sunrise and sunset with a second time zone or daylight left in the middle, tides with the next high and low and an arrow pointing to the sea, weather, an hourly weather graph, health with step and sleep goals, last, this or next week, a battery row, or **four custom rows** you build from almost 50 items, including solar noon, moon age, fishing times, active minutes, distance, sea temperature, waves, pressure, air quality, when rain starts, a countdown to a date and the next holiday.
- **Date row:** weekday, seven date formats, week number, day of the year, or any small item, left and right.
- **Top left:** watch and phone battery with time left, Bluetooth and heart rate.
- **Icons:** 3D, lit from where the sun is on the map (the default), or flat. Optional grey labels.

| <img src="docs/features/rows-weeks.png" width="150"><br>A week row | <img src="docs/features/custom-rows.png" width="150"><br>Custom rows | <img src="docs/features/date-row.png" width="150"><br>Week number and date | <img src="docs/features/icons-flat.png" width="150"><br>Flat icons |
|---|---|---|---|
| <img src="docs/features/grey-labels.png" width="150"><br>Grey labels | <img src="docs/screenshots/other-rows-no-colour.png" width="150"><br>Other rows, no colour | | |

### Full-screen views

On the watchface a wrist flick opens the view you choose. In the app, taps and swipes open them too, and swiping left rotates through them all: world clocks on a big map, sun and moon with golden hour, a sky view (solar time, sun vs clock, seasons, moon age, supermoons and fishing times), hourly weather, a tide chart, health, a month calendar, a compass with true north and a calibration guide, and a sky map: the stars, planets and constellations above you, turned by the compass. Hold the watch flat for the whole sky laid out like a compass, on its side for the sky ahead, or face down above your head to line it up with the real sky (in the app, tap the sky view to open it). The app adds a stopwatch with laps, a countdown timer and an app grid: nine tiles, one tap to open, each one another watch app or any Last Light screen.

| <img src="docs/screenshots/view-world-clocks.png" width="150"><br>World clocks | <img src="docs/screenshots/view-sun-moon.png" width="150"><br>Sun and moon | <img src="docs/screenshots/view-tides.png" width="150"><br>Tides | <img src="docs/screenshots/view-health.png" width="150"><br>Health |
|---|---|---|---|
| <img src="docs/screenshots/view-calendar.png" width="150"><br>Calendar | <img src="docs/screenshots/view-compass.png" width="150"><br>Full-screen compass | <img src="docs/features/app-compass.png" width="150"><br>App: pop-up compass | <img src="docs/features/app-olive-height.png" width="150"><br>App: another look |
| <img src="docs/features/view-sky.png" width="150"><br>Sky | | | |

### And more

- **Presets:** Main, Work, Travel and Beach looks, switched by hand, by time and day, when you're at work or home (saved spots, within about 1 km), or near the coast.
- **Tides worldwide:** official stations in Canada, Ireland, New Zealand, Norway and the US, Open-Meteo Marine everywhere else.
- **Weather** from the Pebble app's own weather service.
- **World time:** the real time zone borders on the map, outlined and lit up; in the app, Up and Down step one time zone at a time (one city for every offset in use), with daylight saving shown.
- °C or °F, wind in km/h, mph, knots or m/s, pressure in hPa, inHg or mmHg, 12 or 24 hour, a choice of chimes and chime tunes on the speaker such as Westminster (watchface only, off by default), buzz strength and speed, a date format, a buzz when Bluetooth drops, and **feel the time**: a flick or tap can buzz out the hours, quarters and minutes so you can tell the time without looking.
- **Countdown to a date** of your own, and the calendar marks it, Easter, Good Friday, Christmas and New Year.
- **Privacy:** location rounded to about 1 km, no tracking (see Privacy below).

Pictures are from the Pebble emulator with a test location in the Falkland Islands (the crosshair, on the Robinson map), made-up tide times, and the clock set to the December solstice with the sun over the middle of the South Atlantic.

## Install

**The watchface:** install **Last Light** from the [Pebble appstore](https://apps.repebble.com/dfbc05f2b2034286945d1d53) in the Pebble app on your phone.

**The app:** install **Last Light App Version** from the [Pebble appstore](https://apps.repebble.com/11b9ed73c27f43b9b7a83ef7), or build it from this source. Install the Pebble SDK (see Build below), run `sh app/build.sh`, then copy `build-app/build/build-app.pbw` to your phone, open it and choose the Pebble app. You can build the watchface the same way with `pebble build`.

When asked, allow **Location** (for your place on the map, sunrise and sunset, and tides), **Health** and **Internet**. Open the settings from the Pebble app: go to the watchfaces (or apps) list and tap the gear icon.

Weather comes from the Pebble app's own weather service, so the location you set there applies. The units are in Last Light's own settings.

## Settings

The settings page has these sections: Layout, Custom rows, Map, Map pop-ups, Time, date and units, Health, Wrist flick, World clocks, Preset names and schedule, Location, Vibrations, and This page, privacy and sources. The app adds Taps and swipes and App grid. Reset to defaults is under the watch at the top.

## Privacy

- Your location stays on your phone, apart from the requests below.
- Before any web request, the location is rounded to a fixed grid of about 1 km.
- Tides come from the official service for your country where there is one (see below), otherwise from Open-Meteo Marine. About once an hour the phone also asks Open-Meteo for the sea temperature and waves, air pressure, humidity, when rain starts or stops, and air quality (its forecast, marine and air quality services). If you turn cloud cover on, it comes from the Open-Meteo forecast. About once a month the phone also checks this repository for a newer magnetic model file. Those are the only web requests the face makes.
- There are no analytics, accounts or tracking.

Why so many web permissions? Each country runs its own official tide service, so all of them are listed, but your phone only contacts the one for where you are, about once a day or after you move 10 km. Open-Meteo is used for tides elsewhere, for the sea, pressure, humidity, rain timing and air quality, and for optional cloud cover, and GitHub for a monthly compass model check. Only a rounded location is ever sent.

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
| Canada | Canadian Hydrographic Service (IWLS API) |
| Ireland | Marine Institute tide predictions (ERDDAP) |
| New Zealand | LINZ tide predictions for the standard ports (yearly tables) |
| Mainland Norway | Kartverket (any point on the coast) |
| United States and territories | NOAA CO-OPS high and low predictions |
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
- **Time zone borders:** from *timezone-boundary-builder* by Evan Siroky (Open Database License, ODbL), via the *@photostructure/tz-lookup* package (MIT). Daylight-saving rules from the IANA time zone database (public domain). `tools/gen_tzmap.py` bakes them into `resources/data/tzmap.bin`, which is a derived database under the ODbL.
- **Snow, elevation, vegetation, lakes and bathymetry:** generated using Copernicus Climate Change Service information, 2021–2025. *Modified from ECMWF ERA5 reanalysis data*, retrieved from the Copernicus Climate Data Store and used under the CC BY 4.0 licence. Neither the European Commission nor ECMWF is responsible for any use of this information.
- **Tides and cloud cover:** *Weather data by [Open-Meteo.com](https://open-meteo.com/)*. The data is under CC BY 4.0. Tides use the Open-Meteo Marine API where there's no official service, which is a global model, so harbour times can run early compared with official tables.
- **Canadian tides:** *Contains information licensed under the Open Government Licence – Canada*, from Fisheries and Oceans Canada, Canadian Hydrographic Service.
- **Irish tides:** Marine Institute tide predictions, under CC BY 4.0.
- **New Zealand tides:** *Sourced from Toitū Te Whenua Land Information New Zealand* tide predictions, licensed for reuse under CC BY 4.0.
- **Norwegian tides:** *Data from Kartverket* (Norwegian Mapping Authority), under CC BY 4.0.
- **United States tides:** NOAA CO-OPS tide predictions (public domain in the United States).
- **Weather:** the Pebble app's built-in weather plugin.
- **Compass declination:** *World Magnetic Model 2025* from NOAA NCEI and the British Geological Survey (public domain in the United States).
- **Sun position:** NOAA solar calculation equations.
- **Settings page:** *Clay* by Pebble Technology (MIT licence), via `@rebble/clay`.
