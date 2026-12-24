# Last Light

A world map watchface for the Pebble Time 2, with day and night, the sun and moon, tides, weather and health.

The author likes the Casio world time watch. After getting a Pebble, they wanted a day and night map with more complications than the existing watchfaces had. The tides came from reading about a watch with a tide complication. This one uses the closest sea automatically. The look is heavily inspired by [Last Time](https://github.com/mgerb/last_time) by mgerb.

<p>
<img src="docs/demos/year.gif" width="200" alt="A year in one loop, one frame a day: the sun, night shadow and moon move, snow, sea ice and autumn colours come and go, and the face follows trips abroad, time zone changes and work hours">
<img src="docs/demos/looks.gif" width="200" alt="Box colours, map looks and map sizes, and the pop-up compass">
<img src="docs/screenshots/view-compass.png" width="200" alt="The full-screen compass">
</p>

## Download

From the Pebble appstore:

<p>
<a href="https://apps.repebble.com/dfbc05f2b2034286945d1d53"><img src="https://img.shields.io/badge/Pebble%20appstore-Get%20the%20watchface-2ea44f?style=for-the-badge" alt="Get the watchface on the Pebble appstore"></a>
<a href="https://apps.repebble.com/11b9ed73c27f43b9b7a83ef7"><img src="https://img.shields.io/badge/Pebble%20appstore-Get%20the%20app%20version-0969da?style=for-the-badge" alt="Get the app version on the Pebble appstore"></a>
</p>

Or as a file (0.8.15, same as the store):

<p>
<a href="https://github.com/882352340891237/last-light/raw/main/download/last-light.pbw"><img src="https://img.shields.io/badge/Download-Watchface%20(.pbw)-2ea44f?style=for-the-badge" alt="Download the watchface .pbw"></a>
<a href="https://github.com/882352340891237/last-light/raw/main/download/last-light-app-version.pbw"><img src="https://img.shields.io/badge/Download-App%20version%20(.pbw)-0969da?style=for-the-badge" alt="Download the app version .pbw"></a>
</p>

To install a file, open it on your phone with the Pebble app.

Allow Location, Health and Internet when asked. Settings are behind the gear in the Pebble app. Weather uses the place set in the Pebble app.

The code here is often newer than the download.

## Watchface or app

Two programs, same code. Use either or both.

| | **Last Light** (watchface) | **Last Light App** (watch app) |
|---|---|---|
| What it is | A watchface | The same face as an app, with touch |
| Full screens | Wrist flick opens one | Taps, swipes and flicks open any |
| Only here | Chimes | App grid, stopwatch and timer |
| In the store as | [Last Light](https://apps.repebble.com/dfbc05f2b2034286945d1d53) | [Last Light App Version](https://apps.repebble.com/11b9ed73c27f43b9b7a83ef7) |

To use both: wear the Last Light watchface, and press Up or Down once to open the app on the compass. Tap the map to open it up to the world time view, then press Up and Down to go through cities in every time zone, or swipe to open a different view. After 30 seconds the app goes back to your watchface. To set it up on the watch: Settings > Quick Launch > Tap Up or Tap Down > Last Light App. You can change the opening screen, the taps and the time in the app's settings.

Pebble only gives touch to apps. If that changes, taps and swipes will work on the watchface too.

## What it does

Most of it can be changed on the settings page, which has a live preview, undo and backup codes. With an up-to-date Pebble app, changes show on the watch as you make them.

The app version, with each tap, swipe and button press marked:

| Compass and world time | Sun, sky and sky map | Timer, stopwatch, app grid | Health, tides, weather |
|:-:|:-:|:-:|:-:|
| <img src="docs/demos/app-compass-world.gif" width="200" alt="Press Up to open the app on the compass, tap the map for world time, press Down through the cities"> | <img src="docs/demos/app-sky.gif" width="200" alt="Swipe to Sun and Moon and Sky, tap for the sky map, which turns with the compass"> | <img src="docs/demos/app-clocks.gif" width="200" alt="Tap the time for the app grid, set and start the timer, start the stopwatch"> | <img src="docs/demos/app-day.gif" width="200" alt="Swipe through health, tides and weather, then up for the calendar"> |

### The map

Four colour styles, four sizes, flat or Robinson. It shows twilight, the seasons (snow, sea ice, dry grass and autumn forest by month), city lights coming on through dusk, the sun, the moon's phase, your location and, if turned on, live clouds. Up to eight pop-ups, such as battery or next tide, go over the oceans.

| <img src="docs/screenshots/face.png" width="150"><br>Atlas, Robinson | <img src="docs/screenshots/map-colour.png" width="150"><br>Colour | <img src="docs/screenshots/map-height.png" width="150"><br>Height colours | <img src="docs/screenshots/map-no-colour.png" width="150"><br>No colour |
|---|---|---|---|
| <img src="docs/features/map-flat.png" width="150"><br>Flat map | <img src="docs/features/map-big.png" width="150"><br>Big map | <img src="docs/features/map-huge.png" width="150"><br>Huge map | <img src="docs/features/map-bigright.png" width="150"><br>Big map on the right |
| <img src="docs/features/popups.png" width="150"><br>Pop-ups over the map | | | |

### The time box

Eight box colours and seven text colours. The box can also follow the sun: your colour by day, pale yellow in golden hour, black at night. The rows and top left have their own colours.

| <img src="docs/features/box-0.png" width="110"> | <img src="docs/features/box-1.png" width="110"> | <img src="docs/features/box-2.png" width="110"> | <img src="docs/features/box-3.png" width="110"> | <img src="docs/features/box-4.png" width="110"> | <img src="docs/features/box-5.png" width="110"> | <img src="docs/features/box-6.png" width="110"> | <img src="docs/features/box-7.png" width="110"> |
|---|---|---|---|---|---|---|---|
| White | Pale yellow | Peach | Mint | LCD olive | Sky blue | Grey | Black |
| <img src="docs/features/ink-1.png" width="110"> | <img src="docs/features/ink-2.png" width="110"> | | | | | | |
| Orange on black | Red on white | | | | | | |

### Rows and icons

Four rows: sun times and a second time zone, tides, weather, health, a calendar week, or batteries. You can also build your own rows from 47 items. The date row and top left can be changed too. Icons are 3D or flat.

| <img src="docs/features/rows-weeks.png" width="150"><br>A week row | <img src="docs/features/custom-rows.png" width="150"><br>Custom rows | <img src="docs/features/date-row.png" width="150"><br>Week number and date | <img src="docs/features/icons-flat.png" width="150"><br>Flat icons |
|---|---|---|---|
| <img src="docs/features/grey-labels.png" width="150"><br>Grey labels | <img src="docs/screenshots/other-rows-no-colour.png" width="150"><br>Other rows, no colour | | |

### Full-screen views

World clocks with time zone borders, sun and moon, sky, sky map, weather, tides, health, calendar, and a compass with true north. In the app, swipe left to go through them.

The sky map shows stars, planets and constellations, and turns with the compass. Hold the watch flat for the whole sky, on its side for the sky ahead, or face down above your head to match the real sky.

The app version demos above show most of them.

### Everything else

- Four presets, switched by hand, by time, at a saved place, or within 1, 3 or 5 km of the coast.
- Tides worldwide (see [Tide sources](#tide-sources)), with an arrow and distance to the closest shore.
- Hourly chimes, as buzzes or tunes. Off by default.
- Feel the time: buzzes out the hours, quarters and minutes.
- Metric or US units. Temperature, wind and pressure units can be set separately.
- Time to move: a buzz after a set time without walking about. Off by default.
- Row items include sea temperature, waves, rain timing, air pressure, humidity, air quality, countdowns and public holidays for where you are (country and region, worked out on the phone), which are also marked on the calendars.
- Row items can also show the next alarm set in the watch's Alarms app, and readings from other Pebble plugins (Pebble app 2.0 and later), including your Pebble complication favourites.
- 12- or 24-hour clock, and a choice of date formats.
- Buzz strength and speed.
- App version: a stopwatch with laps, and a timer up to 23:59:59 that steps from a second to an hour.

Pictures and demos are from the emulator, with a test location in the Falkland Islands, made-up tide times and the clock set to the December solstice.

## Privacy

No accounts, analytics or tracking. Your location is rounded to a grid of about 1 km before any web request. These are all the requests:

| What | From | How often | Your rounded location |
|---|---|---|---|
| Tide times | The official service for the nearest station, or Open-Meteo | About once a day, or after moving 10 km | Only to Open-Meteo, and to Kartverket in Norway. Others are asked for a station |
| Sea, air pressure, humidity, rain, air quality | Open-Meteo | About once an hour | Yes |
| Cloud cover (off by default) | Open-Meteo, for a grid of the whole world | Every 6 hours | No |
| Newer compass model | This repository | About once a month | No |
| Public holiday list (the same whole file for everyone) | This repository | About once a month | No |

The permission list is long because it includes every country's tide service. Your phone only contacts the nearest.

## How it's built

[AGENTS.md](AGENTS.md) maps the code, [docs/design](docs/design/) has early drafts, and [CHANGELOG.md](CHANGELOG.md) has the history.

- `src/c/map.c` works out the sun's altitude for each pixel (NOAA solar equations) and sorts it into day, three twilight bands and night. It also draws your location, the sun and the moon.
- `src/c/astro.c` works out the positions and phases of the sun and moon, plus sunrise and sunset.
- `src/c/gfx.c` draws text and icons straight into the frame buffer. Text uses 4-level anti-aliased glyph atlases, because Pebble's custom fonts render in 1 bit.
- `src/c/main.c` handles the layout, settings, views, battery estimate, compass and phone messages.
- `src/pkjs/index.js` handles the weather plugin, location, tides, cloud cover and the Clay settings page.
- `src/pkjs/tide_stations.js` lists the official tide stations (LINZ, NOAA, CHS, Marine Institute). `tools/gen_tide_stations.py` rebuilds it from those services.
- `src/pkjs/tz.js` holds the world clock cities and their daylight saving rules.
- `src/pkjs/wmm.js` holds the World Magnetic Model 2025, so the compass points to true north. See [Magnetic model updates](#magnetic-model-updates).
- `tools/gen_assets.py` bakes `resources/data/*.bin` from Natural Earth, ERA5, the fonts and the icon PNGs. The baked files are in the repository, so it's only needed to change the map.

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

The compass uses the World Magnetic Model 2025, which is valid until the end of 2029. NOAA and the British Geological Survey publish the next model (WMM2030) in late 2029. When it's out, replace `data/WMM.COF` in this repository with the new coefficient file from NOAA. Once a month the phone fetches that file from the repository's `main` branch and uses it if it's newer, so watches pick up the new model without a rebuild. If no newer model arrives, the 2025 values are held at their 2030 figures.

## Made with Claude

Vibe coded with Claude, Anthropic's AI model. Claude wrote the code and docs. The author said what they wanted, tested it on their watch and gave feedback.

[AGENTS.md](AGENTS.md) explains the code to AI coding tools.

## Licence

GNU General Public License v3.0. See [LICENSE](LICENSE).

## Credits and attributions

### Inspiration

- **[Last Time](https://github.com/mgerb/last_time)** by mgerb (GPL-3.0): the layout and the choice of Terminess and DSEG7 fonts.
- **[pebble-lcd-worldtime](https://github.com/michaellunzer/pebble-lcd-worldtime)** by michaellunzer: a Casio-style world time map face, studied for the Casio-style draft in `docs/design/`.
- **[pebble-day-night](https://github.com/rengianforte/pebble-day-night)** by rengianforte: a day and night world map on Pebble.
- **[watchface-digital-classic](https://github.com/dantoth24/watchface-digital-classic)** by dantoth24: studied while researching map faces.
- Closed-source Pebble faces looked at for ideas: *Quartz* by Dalpek, *SolarWorld*, *Mercator*, *Sorta Modular*, *Sun Time Slide* and *DayNight Timezones 2*.
- The **Casio AE-1200** world-time watch, for the Casio-style draft.

### Data, fonts and libraries

- **Fonts:** *Terminess Nerd Font* (based on Terminus) and *DSEG7 Classic Mini* by keshikan. Both are under the SIL Open Font License 1.1, and their licences are in `resources/fonts/`. They are bundled unchanged as sources for the baked glyph atlases.
- **Map data:** *Natural Earth* land, geography regions, populated places, glaciated areas, and country and state borders (public domain), from naturalearthdata.com. The borders become `src/pkjs/holplaces.js` (a 0.05 degree grid, made by the public-holidays plugin's `tools/build_places.py` in the author's pebble-plugins repository), which the phone uses to find the country and region for holidays.
- **Time zone borders:** from *timezone-boundary-builder* by Evan Siroky (Open Database License, ODbL), via the *@photostructure/tz-lookup* package (MIT). Daylight-saving rules from the IANA time zone database (public domain). `tools/gen_tzmap.py` bakes them into `resources/data/tzmap.bin`, which is a derived database under the ODbL.
- **Snow, sea ice, elevation, vegetation, lakes and bathymetry:** generated using Copernicus Climate Change Service information, 2015–2025. *Modified from ECMWF ERA5 reanalysis data*, retrieved from the Copernicus Climate Data Store and used under the CC BY 4.0 licence. Neither the European Commission nor ECMWF is responsible for any use of this information.
- **Seasonal greenness (dry grass, autumn forest):** NOAA Climate Data Record (CDR) of VIIRS Normalized Difference Vegetation Index (NDVI), Version 1, NOAA National Centers for Environmental Information, 2019–2021. `tools/gen_seasons.py` bakes it, the sea ice and the glaciers into `resources/data/map_*.bin`.
- **Coastline:** *GSHHG* 2.3.6 by Paul Wessel and Walter H. F. Smith (LGPL 3 or later), simplified into `src/pkjs/coast_data.js` by the Tides plugin's `tools/build_coast.py` in the author's pebble-plugins repository. The phone uses it to find the closest shore for the tide arrow, so no location is sent for it.
- **Public holidays:** *date-holidays* by commenthol (code ISC, holiday data CC BY-SA 4.0). `holidays/holidays.json` is made from it by `tools/gen_holidays.js` and is shared under CC BY-SA 4.0.
- **Tides and cloud cover:** *Weather data by [Open-Meteo.com](https://open-meteo.com/)*. The data is under CC BY 4.0.
- **Canadian tides:** *Contains information licensed under the Open Government Licence – Canada*, from Fisheries and Oceans Canada, Canadian Hydrographic Service.
- **Irish tides:** Marine Institute tide predictions, under CC BY 4.0.
- **New Zealand tides:** *Sourced from Toitū Te Whenua Land Information New Zealand* tide predictions, licensed for reuse under CC BY 4.0.
- **Norwegian tides:** *Data from Kartverket* (Norwegian Mapping Authority), under CC BY 4.0.
- **United States tides:** NOAA CO-OPS tide predictions (public domain in the United States).
- **Weather:** the Pebble app's built-in weather plugin.
- **Compass declination:** *World Magnetic Model 2025* from NOAA NCEI and the British Geological Survey (public domain in the United States).
- **Sun position:** NOAA solar calculation equations.
- **Settings page:** *Clay* by Pebble Technology (MIT licence), via `@rebble/clay`.
