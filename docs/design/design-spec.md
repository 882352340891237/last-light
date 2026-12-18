# Pebble Time 2 world-map watchface: final draft spec (for approval)

This is the spec as approved before the first build (19 December 2026). The shipped face has moved on since; see CHANGELOG.md. The chosen layout is `8-chosen-layout.png` in this folder.

## Layout (200×228, emery), Last Time style
Every edge and every gap between sections is 3 px.

1. **Top row:** the map, about 161×60, takes all the space to the right of the top-left block.
   - The top-left block has three rows with the icons aligned on the left: vertical battery icon with the number (no %), Bluetooth icon with estimated battery days left, red heart with heart rate.
2. **Sun row:** sunrise, UTC and sunset. The sunrise and sunset icons are a full disc with a black triangle, no rays.
3. **Time box:** the same as the original Last Time.
   - Box: white, 68 px time area, then a full-width black line, then a 26 px date strip, with 4 px rounded corners.
   - Time: DSEG7 Classic Mini Bold, about 57 px, right-aligned, 24 h.
   - Date strip: "Sat" on the left and "2026-12-19" on the right, in Terminess, one size up.
4. **Weather row:** weather icon (changes with conditions) and temperature, UV, wind icon (style changes with strength) and speed, umbrella and rain %.
5. **Tide row:** high-tide wave icon, "HI 01:12", then low-tide icon (half-height wave), "LO 07:25".
6. **Health row:**
   - Steps: the full number below 10k, then "12.3k".
   - Sleep: "7h12".
   - Each has a bar: the full length is your target, the fill is today, and the tick is your average. The steps bar turns green when you hit the target.
- **Fonts:** Terminess Nerd Font Mono Bold at 18 px, with grey edge pixels, plus DSEG7.
- **Icons:** hand-drawn 12 px pixel icons, each centred on its text, placed before the number.

## Map
- **Projection:** flat (equirectangular), 80°N to 60°S, cut at the Bering Strait (169°W).
- **Day and night:** NOAA sun maths worked out for every pixel. Graded twilight: civil, nautical, astronomical.
- **Colours:** green land and blue sea, with night shades.
- **Snow:** ERA5 monthly snow climatology for 2021 to 2025, baked in (about 15 KB) and blended between months.
- **Relief, "both":** a light height tint (over 1500 m and over 3000 m) plus hillshade lit from the real sun on the day side, from ERA5 elevation.
- **Sun marker:** a disc with 1 px rays that don't touch it, wrapping across the map edge.
- **Moon marker:** 6 px, real phase, with the lit side turned toward the sun and a curved shadow edge. No outline. Drawn on top.
- **Location crosshair:** white. Each line runs to a 1 px space, a 2 px dash, a 1 px space and a 1 px dot, then the gap around you. Exactly symmetric.
- **Compass overlay:** a square grey bezel from the top-left corner down over the sun row.
  - A raised plate with 4 hollow "o" rivets, lit on the top-left half.
  - A single bezel ring cut off at the plate edges.
  - A black dial with a white ring, rotating N/E/S/W and the heading number at 18 px.

## Settings (default first)
- **Compass:** off / wrist flick / tap, plus how long it stays up.
- **Map:** colour / no colour; flat / Robinson; border none / white / grey, square / rounded.
- **Layout:** row order (default: weather, tide, health); a 2-week calendar instead of the tide and health rows (last+this or this+next).
- **Temperature:** actual / feels-like.
- **Targets:** steps target (10k); sleep target (8 h).
- **UTC row:** UTC or any offset.
- **Air quality:** very low priority, maybe later.

## Data
- **Watch:** Pebble Health (steps, heart rate, sleep), compass, battery, Bluetooth.
- **Phone:** location and Open-Meteo weather and marine/tide data. Free with no API key. Fetched about every 30 to 60 minutes and cached on the watch.
- **Baked in:** land (Natural Earth, public domain), snow and elevation (ERA5, Copernicus licence, needs attribution).
- **Battery days left:** estimated from our own record of how fast it drains.

## Risks to check during the build
- **Grey text edges:** Pebble's own text drawing may be 1-bit, so check in the emulator.
- **Map redraw:** the per-pixel day/night, relief and snow work, about 10k pixels a minute. Precompute or cache if it's slow.
- **Resources:** fit the baked masks and the Robinson lookup into the app size limits.
- **Tide accuracy:** about ±15 to 30 min from Open-Meteo. Spot-check against LINZ.
- **Health data:** heart rate update rate and sleep data availability on the Time 2.
- **Compass:** calibration prompts.

## Decisions from the final review (19 Dec)
- **Weather graph:** none. The rain % is today's chance of rain (Open-Meteo's daily maximum precipitation probability).
- **Wind:** add a small direction arrow next to the speed.
- **Units:** metric only.
- **Time format:** a setting for 12 h or 24 h, default 24 h.
- **Location:** phone GPS by default, with an option to enter a manual location.
- **Old data:**
  - Weather greys out once it's a few hours old.
  - Tides are a 7-day forecast fetched daily and cached, so they stay right offline. They only grey out when the cached week runs out, or when the phone reports you're more than 20 km from where they were fetched but can't get new tides (for example, no mobile data abroad). The watch has no GPS, so it only knows about a move through the phone. While the phone has data, a move just triggers a refetch, and with the phone out of range the watch can't detect a move at all.
- **Bluetooth:** vibrate when the connection drops or comes back. The icon hides while disconnected.
- **Casio layout:** not being built, but kept in the files in case it's wanted later.
- **Pressure and altitude:** left out.
- **If resources are tight,** in this order:
  1. optimise the data (pack the masks, use coarser grids)
  2. drop the sun hillshade and keep only the constant height tint
  3. drop the snow

## Build checklist from the permutation audit
- Use fixed-width slots, so a 3-digit battery or the FL label never moves the map or the rows.
- Size each slot for its worst case: -12°, wind 105 with its arrow, 100% rain, 10h45 sleep, 38.2k steps, 12 h time.
- Redraw Robinson with the new map (snow, relief, Bering cut).
- Check the compass over the no-colour map, the greyed-out old data, and every setting combination in the emulator.
