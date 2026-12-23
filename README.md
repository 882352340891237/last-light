# Last Light

A watchface for the Pebble Time 2 with a live map of the world: day and night, the sun, the moon in its real phase, and snow by season. Under it are the time, the date, and rows for weather, tides and health.

It started with the author liking the Casio world time watch and daydreaming about watch complications. Then they got a Pebble, which seemed able to do everything. Two watchfaces set the direction: [Last Time](https://github.com/mgerb/last_time) by mgerb, which heavily inspired the look, and one with a day and night Earth, which was awesome but left the author wishing for more complications. They had also read about a real watch with a tide complication, and thought how good it would be for a smartwatch to show the tide at the closest sea by itself.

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

Tap a download button on your phone, open the file, and choose the **Pebble** app to install it.

When asked, allow Location, Health and Internet. The settings are in the Pebble app, behind the gear next to the face. Temperature and other weather come from the Pebble app's own weather, so set your place there.

The code here is often newer than the download, which always matches the store.

## Watchface or app

This repository holds two programs built from the same code. Take either, or both.

| | **Last Light** (watchface) | **Last Light App** (watch app) |
|---|---|---|
| What it is | The face you see all day | The same face as an app, with touch |
| Opening the full screens | A wrist flick opens the one you choose | Taps, swipes and flicks you choose |
| Only here | Chimes | App grid, stopwatch and timer |
| In the store as | [Last Light](https://apps.repebble.com/dfbc05f2b2034286945d1d53) | [Last Light App Version](https://apps.repebble.com/11b9ed73c27f43b9b7a83ef7) |

They're made to work together: wear the watchface, and put Last Light App on a Quick Launch button (on the watch: Settings > Quick Launch). Holding that button on the face then opens the app on the compass, or on whichever screen you pick in the app's own settings, and the app goes back to the face by itself after 30 seconds (you can change that too).

The app exists because Pebble only gives touch to watch apps. The watchface already asks for touch, so if a firmware update ever allows it, taps and swipes start working on the face as well.

## What it does

Almost everything can be changed on the settings page, which shows your watch as you go.

| A day passing | Some of the looks | Rows you choose | App version screens |
|:-:|:-:|:-:|:-:|
| <img src="docs/demos/day.gif" width="200" alt="A whole day passing on the map: the night shadow, sun and moon move and the clock runs"> | <img src="docs/demos/looks.gif" width="200" alt="Box colours, map looks and map sizes, and the pop-up compass"> | <img src="docs/demos/rows.gif" width="200" alt="Custom rows, a date row, text colours and grey labels"> | <img src="docs/demos/app-screens.gif" width="200" alt="App version screens: compass, world time, sun and moon, sky, tides, calendar, app grid and timer"> |

### The map

The map comes in four colour styles, flat or Robinson, and four sizes. Snow follows the seasons, twilight fades in steps, and you can turn on live cloud cover. The sun and moon sit where they are overhead, the moon in its real phase, with a crosshair on you. Up to eight items, such as battery or the next tide, can sit over the oceans.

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

Pick what each of the four rows shows: the sun with a second time zone, tides with an arrow to the sea, weather or a graph of it, health, a week of the calendar, or batteries. You can also build four rows of your own from 47 items, from the next rain to fishing times and a countdown. The date row and the top left can be changed too. Icons are 3D, lit from where the sun is on the map, or flat.

| <img src="docs/features/rows-weeks.png" width="150"><br>A week row | <img src="docs/features/custom-rows.png" width="150"><br>Custom rows | <img src="docs/features/date-row.png" width="150"><br>Week number and date | <img src="docs/features/icons-flat.png" width="150"><br>Flat icons |
|---|---|---|---|
| <img src="docs/features/grey-labels.png" width="150"><br>Grey labels | <img src="docs/screenshots/other-rows-no-colour.png" width="150"><br>Other rows, no colour | | |

### Full-screen views

World clocks with the real time zone borders, sun and moon, sky, weather, tides, health, a calendar and a compass that points to true north. In the app, swiping left goes through them all, and nine tiles can open other watch apps.

The sky map shows the stars, planets and constellations above you and turns with the compass. Hold the watch flat for the whole sky, on its side for the sky ahead, or face down above your head to line it up with the real thing.

| <img src="docs/screenshots/view-world-clocks.png" width="150"><br>World clocks | <img src="docs/screenshots/view-sun-moon.png" width="150"><br>Sun and moon | <img src="docs/screenshots/view-tides.png" width="150"><br>Tides | <img src="docs/screenshots/view-health.png" width="150"><br>Health |
|---|---|---|---|
| <img src="docs/screenshots/view-calendar.png" width="150"><br>Calendar | <img src="docs/screenshots/view-compass.png" width="150"><br>Full-screen compass | <img src="docs/features/app-compass.png" width="150"><br>App: pop-up compass | <img src="docs/features/app-olive-height.png" width="150"><br>App: another look |
| <img src="docs/features/view-sky.png" width="150"><br>Sky | | | |

### Everything else

- Four presets that switch by hand, by time, at work or home, or near the coast.
- Tides anywhere in the world, from official stations in five countries and a global model elsewhere (see [Tide sources](#tide-sources)).
- Hourly chimes, as buzzes or as tunes on the speaker. Off by default.
- Feel the time: a flick or tap buzzes out the hours, quarters and minutes.
- Metric or US units, with wind and pressure units of their own.

Pictures and demos are from the Pebble emulator with a test location in the Falkland Islands (the crosshair, on the Robinson map), made-up tide times, and the clock set to the December solstice with the sun over the middle of the South Atlantic.

## Privacy

There are no accounts, analytics or tracking. These are the only web requests, and your location is rounded to a fixed grid about 1 km across before it's used in any of them:

| What | From | How often | Your rounded location |
|---|---|---|---|
| Tide times | The official service for the nearest station, or Open-Meteo | About once a day, or after moving 10 km | Only to Open-Meteo, and to Kartverket in Norway; the others are asked for a station |
| Sea, air pressure, humidity, rain, air quality | Open-Meteo | About once an hour | Yes |
| Cloud cover (off by default) | Open-Meteo, for a grid of the whole world | Every 6 hours | No |
| Newer compass model | This repository | About once a month | No |

The app asks for so many web permissions because every country's tide service has to be listed. Your phone only contacts the nearest.

## How it's built

[AGENTS.md](AGENTS.md) maps the code, [docs/design](docs/design/) has the drafts, including a Casio-style layout that was set aside, and [CHANGELOG.md](CHANGELOG.md) has the history.

- `src/c/map.c` works out the sun's altitude for each pixel (NOAA solar equations) and sorts it into day, three twilight bands and night. It also draws your location, the sun and the moon.
- `src/c/astro.c` works out the positions and phases of the sun and moon, plus sunrise and sunset.
- `src/c/gfx.c` draws text and icons straight into the frame buffer. Text uses 4-level anti-aliased glyph atlases, because Pebble's custom fonts render in 1 bit.
- `src/c/main.c` handles the layout, settings, views, battery estimate, compass and phone messages.
- `src/pkjs/index.js` handles the weather plugin, location, tides, cloud cover and the Clay settings page.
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

The compass uses the World Magnetic Model 2025, which is valid until the end of 2029. NOAA and the British Geological Survey publish the next model (WMM2030) in late 2029. When it's out, replace `data/WMM.COF` in this repository with the new coefficient file from NOAA. Once a month the phone fetches that file from the repository's `main` branch and uses it if it's newer, so watches pick up the new model without a rebuild. If no newer model arrives, the 2025 values are held at their 2030 figures.

## Made with Claude

The author vibe coded this with Claude (Anthropic's AI model): the author said what they wanted, tested it on their watch and gave feedback. Claude did the research and the design drafts, and wrote the code and these docs. Read the code with that in mind. If you want your own version, point an AI coding tool at this repository; [AGENTS.md](AGENTS.md) explains the code to such tools.

## Licence

Last Light is free software under the **GNU General Public License v3.0**. See [LICENSE](LICENSE).

## Credits and attributions

### Inspiration

The code is new, but these watchfaces and watches shaped it. Thank you to their makers.

- **[Last Time](https://github.com/mgerb/last_time)** by mgerb (GPL-3.0): the layout and the choice of Terminess and DSEG7 fonts.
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
