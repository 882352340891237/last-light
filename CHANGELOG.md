# Changelog

Each stage below is a commit in this repository's history. Two earlier snapshots can also be browsed as branches: `stage-1-design` (the drafts, including the Casio-style layout) and `stage-2-v0.1.0-terminator` (the first build). `main` is the latest version.

Versions 0.5.1, 0.5.4, 0.8.9, 0.8.10, 0.8.14, 0.8.15, 0.8.18 and 0.8.19 went to the Pebble store. The ones between them were test builds.

## Next version

- The time comes in three sizes. Medium and small leave room for one more row.
- Seconds, off by default: after a wrist flick and while the backlight is on, or always. In three sizes, or in line with the small time.
- AM/PM can go on the right of the time. Off by default.
- Clouds on the larger maps: their dots and checks were stretched with the map, so some lines of the pattern were twice as wide as others. They now follow the pixels of the screen.
- The sun on the larger maps was up to one pixel too far up and to the left.

## v0.8.21 (30 December 2026)

- The huge map size now also works with the flat map. It's the big flat map at the same scale, with Antarctica below it down to 86° south. Like the huge Robinson map it takes two rows.
- The map files are a quarter smaller, even with Antarctica in them. A pixel only has a slope stored if it's on a hill. Nothing looks different.
- City lights are where the cities are on the larger map sizes too. They were rounded to the map's pixels, which made a regular grid of crowded places such as eastern China, most of all on the huge Robinson map.

## v0.8.20 (30 December 2026)

Mostly fixes, two of them for privacy, and the code is tidied up.

- App: one closing time. A view now stays open until the app closes. The time for views only shows when the app is set to never close.

Fixes:

- The setting "Seasons: sea ice, dry grass, autumn leaves" never reached the watch, so turning it off did nothing.
- Changing the corner size of the pop-ups left the corners of the map as they were until the map was next drawn.
- Privacy: where the tides come from Open-Meteo (places with no official tide station near), the request held 17 points around you, each rounded by itself. Together they could narrow your position down to far less than the 1 km promised. The points now go around the centre of your 1 km cell, so everyone in the cell sends the same request.
- The phone battery stayed empty when the date row was the only place that showed it.
- For a place south of the flat map, such as a station deep in Antarctica, the arrow stood at the top edge and pointed north.
- Privacy: the closest tide station was chosen by your exact position. Near the middle between two stations that told on which side you were. It now goes by the centre of your 1 km cell.
- Resetting the settings while the watch was out of reach left the watch with its old ones.
- A place typed or changed while the last one was still being looked up was only used at the next refresh.
- Settings page: the last of two quick changes was lost when the page was closed right after it, and changes made while the watch was out of reach could wait for the next day.
- Settings page: the list of rows was wrong with the full-width Robinson map, and with a tall weather graph above the battery row.
- App: with the three weeks open, a tap on a week opened the screen of the row under it. So did a tap on the lower half of a tall weather graph.
- A tall weather graph in the first row covered the first of the three weeks.
- The full-screen compass moved in steps of 2 degrees instead of 1 when the small one was open before it.
- When the holiday list runs out in its last year, the phone asks for a new one once a day, not every hour.
- Settings page: the small pictures of the rows were lit by the sun of whichever map was drawn last.

The code is reorganised: many small files with one job each, full names, and tests that compare every screen. The watchface has 12 KB more free memory. Nothing else should look or work differently.

## v0.8.19 (24 December 2026)

Permissions: each website now has its own entry in the permission list, with a short reason that names who runs it and what it's used for. Nothing else changed.

## v0.8.18 (24 December 2026)

Store release of everything since 0.8.15, for both the watchface and the app version (0.8.16 and 0.8.17 were test builds). The map follows the seasons, the calendars mark public holidays for where you are, and there's a new settings page where changes show on the watch as you make them. Also new: readings from other Pebble plugins, the next alarm, a tide arrow to the closest shore, a "Time to move" buzz, and separate temperature units.

Map:

- **Seasons:** sea ice freezes and thaws by month (pale blue), grass and fields go brown in the dry season, broadleaf forests turn olive-brown in autumn, and land that is dry all year (inland Australia, the Kalahari, the western US) stays brown. High mountains such as the Alps and the Himalayas keep a little white all year. Everything changes a pixel at a time over weeks, not once a month. From ERA5 and NOAA satellite records, compared month by month with NASA satellite pictures. Setting: Seasons (on).
- **Snow:** closer to satellite pictures: a ragged snow line that moves a little each day, and snowy forest shows some of its trees.
- **City lights** come on one by one through dusk and go off through dawn, so places far north show lights on summer nights too.

Calendar and row items:

- **Public holidays:** the calendar week rows and the full calendar mark public holidays in red, for your country and region (found on the phone from your location), every day of holidays that last several days included. The "Next holiday" item uses the same list. The list comes from a file in this repository, the same for everyone, fetched about once a month. Setting: Public holidays (for where you are, for a country code you type, or none).
- **Readings from other Pebble plugins** (Pebble app 2.0 and later): any reading an installed plugin offers as text or a number, such as weather from a weather plugin. Also "Favourite 1" to "Favourite 5": the readings picked in the Pebble app under Settings > Plugins > Complications. A plugin that needs a permission shows PERM until it's allowed.
- **Next alarm:** the next alarm set in the watch's Alarms app, with the day when it's more than a day away, or "off".
- **Time to move** (off by default): a double buzz after 30 min to 2 hours without walking about, then again after each further stretch. Not while you sleep or in Quiet Time. The watchface only.

Tides:

- The arrow and distance point to the closest shore, worked out on the phone from coastline data in the app (nothing is sent for it). The arrow hides within 1 km of the shore.
- Where there's an official station, the one on the same water as your closest shore is used, not one across a neck of land. A station in a straight line is still used when it's more than 3 km nearer than the shore, for small islands the coastline leaves out.
- Tide times from the Open-Meteo model (used where there's no official station nearby) are 30 minutes later. Checked against official predictions at 14 ports (NOAA: California, Hawaii, Alaska, Florida, South Carolina, Maine, Texas, American Samoa, Guam; Norway's Kartverket: Bergen, Andenes; Canada's DFO: Halifax, Tofino): the model was early at every one, by 24 to 78 minutes (median about 35). Bays and shallow coasts are the furthest out, and stay 15 to 45 minutes early.

Units and presets:

- Temperature has its own unit setting (°C or °F, or as Units). Air pressure can also be in kPa.
- "Near the coast" preset rules come in 1, 3 or 5 km and measure to the real shore. Once one applies, it holds until you're half a kilometre further out, so walking along the edge doesn't flip the preset.

Settings page:

- New layout. "On the face, top to bottom" lists the map, the time and every row in the order the watch shows them. Drag one to move it, or tap it to change what it shows. Rows are added, removed and filled with your own items in the same list, and the map's pop-ups and the items beside it are under Map.
- The item list groups items by kind, shows each as the watch draws it, and lists the readings of your Pebble plugins under each plugin's name. A row of your own says when an item doesn't fit.
- The watch picture, the presets, undo and "..." always stay at the top, so the setting that turned the small watch off is gone.
- Changes show on the watch as you make them, with no Save. This needs a Pebble app that lets settings pages do it (new in December 2026). On an older one the Save button stays.
- Undo and redo, for everything done since the page was opened.
- Backup codes, under "...": a short text that holds all four presets and the shared settings. Paste it back on any phone. Saved places and typed coordinates are left out. Reset to defaults is there too.
- While the page is open and live, the preset schedule waits. It is checked when you leave the page.

Other:

- Region fixes for holidays in several countries, including parts of a region that keep a different day.
- The download is smaller: the pbw no longer carries the script's source map.

## v0.8.15 (24 December 2026)

Store release for both the watchface and the app version: the timer's minutes also step by an hour, "Stopwatch" no longer breaks badly in the app grid, and the settings page has a Quick Launch tip and new pictures.

Details in this version:

- Settings tip: Quick Launch's Tap Up or Tap Down opens the app with a short press.
- Settings page: new pictures of the face with the pop-up compass and of the sky map.
- App grid: a long one-word name such as "Stopwatch" breaks with at least three letters on the second line.
- Timer: the minutes also step by an hour. Tapping the picked minutes goes 1 min, 5 min, 10 min, 1 h, then back to 1 min. The seconds still go 1, 5, 10.

## v0.8.14 (24 December 2026)

Store release of everything since 0.8.10 (the 0.8.11 to 0.8.14 entries), for both the watchface and the app version: a steadier compass and sky map; am and pm on the full screens with a 12-hour clock, and a bigger AM/PM on the face; world time says how far ahead or behind a place is; in the app, the timer steps by 1, 5 or 10 and goes up to 23:59:59. Fixed: the backlight staying on in the app, sleep totals, air pressure in inHg and mmHg, some mph and °F values, missed solstices, scheduled presets not switching back, and old weather or phone battery values shown as current. The settings page has pictures for every screen, and now says correctly how often your location is used.

Details in this version:

- **Timer:** tap the minutes or the seconds you've picked again to change the step between 1, 5 and 10. The buttons show it ("+5 min", "-10 s"). Timers can now be up to 23:59:59; from an hour they show h:mm:ss in smaller digits.
- **12-hour clock:** times on the full screens say "am" or "pm", or "a." and "p." where room is tight (tides, fishing times, world clocks). Hours under the graphs read "6am", "12pm". The AM or PM in the time box is now the size of the rows' text.
- Sun & Moon: the two golden hours are "Golden AM" and "Golden PM".
- Tides: the direction and distance to the water sit above the curve instead of over it.
- World time: once you step to another place, the line under the box gives its UTC offset and how far ahead or behind you it is ("4h ahead", "same time"), instead of repeating its name.
- Small labels such as SEA, WAVE and UV are centred on the value beside them.
- Green, orange and red buttons have dark text.
- Settings page: pictures for every screen in the lists, updated for this version.

## v0.8.13 (24 December 2026)

- The compasses and the sky map finish a small turn. They could stop up to about 10 degrees short when you turned the watch a little and then held it still.
- The phone's battery goes blank after an hour without the phone. It used to show the last known level for as long as the phone was away.

## v0.8.12 (23 December 2026)

- **Sleep was wrong for much of the day.** Last night's sleep shrank as the day went on (7h30 showed as 5h37 by late afternoon) or had part of the night before added to it. It's now the same total as the watch's own health screen, and the average is of your last seven nights.
- **The backlight could stay on for ever** in the app, with "closes back to the face after: Never" or a running stopwatch or timer. It now goes off after the time a view stays open, counted from your last touch, button or flick. The stopwatch redraws once a second after that.
- US units: about four in ten temperatures in the hourly forecast were 1°F out, and winds above about 37 mph often showed 1 mph too much.
- Tide row with heights: long times and heights ("10.5ft") no longer run into the next tide. The arrow makes way first, then the unit.
- World time: a place more than 24 hours from yours (Hawaii and Kiritimati) shows the right difference.
- Weather screen: on a day with little change, the high and low beside the graph were 2° too far apart each way.
- Sky: solar noon and fishing times are worked out again as soon as you move or your first location arrives, not up to ten minutes later.
- Easter could be skipped as the next holiday late on the evening before the clocks change.
- A new install asks for your location again after a minute if it wasn't allowed yet, not after an hour.
- Typed locations can use a decimal comma or N, S, E and W ("51,48" was read as 51, and "0.01 W" as east). Anything unreadable uses the phone's location.
- Preset schedule: when a rule ends and no other matches, the preset from before it comes back. It used to stay on the rule's preset.
- The settings page's preview shows your countdown.
- An open view on the watchface no longer closes when the phone sends its settings.

## v0.8.11 (23 December 2026)

- **Privacy text corrected.** The settings page said the phone sends your rounded location to Open-Meteo once a day. It's about once an hour, for the sea, air pressure, rain and air quality.
- **Air pressure in inHg and mmHg was ten times too small** (3.08 instead of 30.80).
- When a download fails, rain, pressure, sea and air quality no longer show old numbers as new, and rain no longer says "dry 6h+" when it isn't known.
- Tides: the tide screen uses feet with US units, and heights in feet are no longer 2% too big.
- Sun and moon: the next full moon could be a day late.
- Far north and south: the sun and moon screen's daylight shows 24h or 0h when the sun doesn't rise or set, and golden hour is right on winter days when the sun stays low. A day with only a moonrise or only a moonset says which one it is.
- **Sky: about half the time the next solstice was skipped**, and the equinox after it was shown instead. Checked against an astronomy library for 400 dates from 2026 to 2030. A solstice or equinox now also stays on the screen until the end of its day.
- Moon: its position is about five times more exact, so moonrise, moonset, new and full moon are within a few minutes. The fishing times are to the minute and match the moonrise on the sun and moon screen.
- Tides: before the phone has sent your location, the tide screen says so instead of "No sea nearby".
- Health: active time shows as 0h45, like sleep. As "45 min" it cut the label short ("Activ").
- Timer: an hour or more shows as minutes and seconds (65:00, not 1:05).
- Leaving the sky map always switches the compass off again. It could stay on and use the battery.
- The compasses and the sky map hold steady: a change under 3 degrees is ignored, small ones ease in, and a real turn moves at once (also across north). While the compass is still learning, its heading shows with a ~ in front.
- Sky map names no longer run into the corner texts at the bottom.
- Buzz strength works for all the chimes, and the countdown keeps its name after a restart.
- The world time screen on a new install starts with the battery row, as the settings page says.
- Big flat map: a sun at the edge of the map carries on at the other edge, as it does on the small map.
- A preset rule with the same start and end time means all day (it never matched before).
- Settings page: plain names for the night and cloud choices, shorter texts, and nothing listed that can't work where you are (chimes in the app, the app's own screens on the watchface).

## v0.8.10 (23 December 2026)

- Settings page: an opened section has a lighter background, so it's easy to see where it ends and the next one starts.
- The sky map is on the watchface as well as the app version: pick it for a flick or a swipe, or reach it in "rotate through all views".
- Sky map, fixed after trying it on a real watch: it now turns with the compass. Held flat it works like a compass, with the way the top of the watch points at the top. Held face down above your head it lines up with the real sky. Tilting only switches between the views, once the watch has been held the new way for half a second, so it no longer jumps between them.
- The sky map uses the compass while it is still calibrating, and says so in the corner.
- Planet names on the sky map no longer go missing when the sky is crowded.

## v0.8.9 (23 December 2026)

Store release of everything since 0.5.4 (see the 0.6.0 to 0.8.9 entries for the details), for both the watchface and the app version.

- New settings page with a live watch preview that stays on screen, and a Reset to defaults button.
- Presets (Main, Work, Travel, Beach) that can switch by time of day or by place.
- Custom rows and a date row you fill yourself; normal, big and huge maps with up to eight pop-ups over the oceans.
- Time box colours and text colours (white on black, for example), with an option to follow the sun; optional 3D icons lit by the sun.
- A new full-screen compass with true north and a calibration guide.
- App version: made for a Quick Launch button. It opens on the compass, goes back to the face after 30 seconds, and has an app grid for nine watch apps.
- Updating keeps your layout and settings, and switches everyone to the new 3D icons (Icon style: Flat brings the old ones back).
- The compasses keep turning for as long as they are open.
- App version: swipes work anywhere on the screen, tapping the time opens the app grid, and the app grid is part of "rotate through all views". On world time, Up and Down step through every time zone in use, one city each, with the zone's real borders shown on the map.
- A new Sky view: solar noon, true solar time, sun vs clock, the next solstice or equinox, sun sign, moon age, new and full moon, supermoons and fishing times.
- About 25 new row items: the sky ones, active minutes, distance, deep sleep, time since you last moved, tide height now, sea temperature, waves, pressure, humidity, dew point, air quality, when rain starts, a countdown to a date and the next holiday.
- The weather view adds next rain, pressure with its trend, humidity and dew point, and air quality; the tide view adds the water now, the sea temperature and waves.
- Feel the time (buzzes the hours, quarters and minutes) and a choice of chimes, off by default.

- App version: a stopwatch with laps and a countdown timer (minutes and seconds); the app grid can hold Last Light's own screens as well as other apps.
- Health view: steps or heart rate for each hour of the day, deep sleep and active minutes.
- Tide view: which way the water is and how far.
- Wind in km/h, mph, knots or m/s, and pressure in hPa, inHg or mmHg.

- App version: a sky map. Tap the Sky screen to open it. Held flat it's a round chart of the whole sky above you, the way you face at the bottom; on its side it shows the sky ahead down to the horizon; held face down above your head it lines up with the sky behind it. Sun, moon, the five bright planets, the brightest stars, and the Southern Cross, Orion, the Big Dipper, Scorpius and Cassiopeia. It turns with the compass.
- Chime tunes on the watch speaker: Westminster (Big Ben) on the hour or every quarter, cuckoo, or two beeps, with a volume. Off by default, and silent when the watch is muted or in Quiet Time.
- Buzz strength and speed, for the chimes and feel the time.
- A date format for the screens (Fri 9 Jan, Fri Jan 9, 9/1, 1/9 or 01-09).
- World time names each time zone after its best-known city.
- Sky map names stay clear of the stars and of each other, and the moon shows its phase, tilted as in the real sky.
- Colours for the rows and the top-left area: a background (black, the time box's colour, or white, pale yellow, peach, mint, LCD olive, sky blue or grey) and a text colour.

Fixes since 0.8.5, found on a real watch: the settings page no longer closes while you're on it (the app's auto-quit closed it), the air quality value no longer runs into its label (long values now shrink the label), the sky view always shows two fishing times, the hourly steps chart shows real hours, the timer can be set to any length in minutes and seconds (Up and Down on the watch too), swiping through the app's screens includes the stopwatch and timer, and the world time steps skip the empty UTC-12 ocean zone. Planets on the map were taken out again (too small to tell apart).

## v0.8.8 (23 December 2026)

- Names on the sky map stay clear of the stars and of each other.

## v0.8.7 (23 December 2026)

- App version: a sky map, opened by tapping the Sky screen.
- Chime tunes on the speaker, buzz strength and speed, and a date format for the screens.
- World time names each time zone after its best-known city.
- Fix: the face ran out of memory, so it silently dropped settings from the phone.

## v0.8.6 (23 December 2026)

- Health view: steps or heart rate for each hour of the day, deep sleep and active minutes.
- Tide view: which way the water is and how far.
- Wind in km/h, mph, knots or m/s, and pressure in hPa, inHg or mmHg.

Fixes since 0.8.5, found on a real watch: the settings page no longer closes while you're on it (the app's auto-quit closed it), the air quality value no longer runs into its label (long values now shrink the label), the sky view always shows two fishing times, the hourly steps chart shows real hours, the timer can be set to any length in minutes and seconds (Up and Down on the watch too), swiping through the app's screens includes the stopwatch and timer, and the world time steps skip the empty UTC-12 ocean zone. Planets on the map were taken out again (too small to tell apart).

## v0.8.5 (23 December 2026)

- **App grid mixes Last Light's own screens with other apps.** Each of the nine tiles can be another watch app or any Last Light screen: world time, sun and moon, sky, weather, tides, health, calendar, weeks, either compass, the stopwatch, the timer, or the feel-the-time buzz.

## v0.8.4 (23 December 2026)

- **Planets on the map** (setting, off by default): Mercury, Venus, Mars, Jupiter and Saturn as small coloured dots where each is overhead.
- **App version: stopwatch with laps and a countdown timer.** Open them with any tap, swipe or flick, or as the screen the app opens on. Stopwatch: tap the left half to start or stop, the right half for a lap (or reset when stopped). Timer: +1 and +5 minutes, start or pause, reset. The timer buzzes when it ends, even if the app was closed (the watch reopens it). The app stays open while either is running and on screen.

## v0.8.3 (23 December 2026)

- **Sea and weather extras**, from Open-Meteo about once an hour: sea temperature and wave height, air pressure with its 3-hour trend, humidity and dew point, when rain starts or stops in the next six hours, and the US air quality index. They show in the weather and tide views and as row items.
- **Tides:** the tide view's bottom line shows the water now, the sea temperature and waves. New setting "Tide row: show each tide's height" puts the height after each time.
- **Dates:** "Countdown to a date" with your own short name, and "Next holiday" (Easter, Good Friday, Christmas, New Year) as row items. The calendar marks them with a dot.
- **Feel the time:** a new action for any tap, swipe or flick that buzzes out the time without a screen: long buzzes for the hours, double buzzes for the quarters, short buzzes for the minutes.
- **Chime** replaces "Short buzz on the hour": off, a short or double buzz on the hour, one buzz per hour, or a buzz every quarter. Still off by default and quiet in Quiet Time.
- Memory: the flat icons are now read from storage as they're drawn, which frees about 17 KB on the watch. 0.8.2 was within about 1 KB of running out.

## v0.8.2 (23 December 2026)

- **Sky view** (in "rotate through all views", and a choice for any tap, swipe or flick): solar noon, true solar time, how far the sun is ahead of or behind the clock (equation of time), the next solstice or equinox, the sun sign, the moon's age, the next new and full moon, the next perigee or supermoon, and the day's major and minor solunar (fishing) periods. All worked out on the watch, nothing downloaded.
- **New row items** for custom rows, the date row and map pop-ups: solar noon, solar time, sun vs clock, days to the next solstice or equinox, sun sign, moon age, next moonrise or moonset, days to new moon, full moon and perigee (or supermoon), the next solunar period, active minutes, distance walked, active calories, deep sleep and time since you last moved.
- World time: the time zone shows as a dotted outline and lit up together by default (the other choices stay). The world time cities on the map are red instead of pink.
- Behind the scenes: a code clean-up with nothing drawn differently (1,618 screens compared), and two more fixes: cloud cover was downloaded twice at every start, and Chile's clock change was a week early in 2029, 2030 and 2035.

## v0.8.1 (23 December 2026)

- World time: the map shows the real borders of the time zone you step to (from the time zone database, with daylight saving on today's date), as a dotted outline or lit up ("Time zone on the map"). This replaces the straight 15-degree lines.
- World time: every UTC offset in use somewhere gets a stop with one city: your own cities first, then the best-known city, then the biggest city in that zone (Marquesas, Eucla, Chatham and Kiritimati included). Open ocean zones show as "UTC-12" and so on.
- Fixes from a code review: the hourly buzz never worked on the watchface; the phone battery in a custom row or pop-up stayed hidden after a save; low tides below zero lost their minus sign and the tide view's hour labels were often missing; a broken reply from an official tide service now falls back to Open-Meteo; swiping up in a full-screen view no longer opens the weeks behind it.

## v0.8.0 (23 December 2026)

- World time: swipes move between screens like everywhere else; Up and Down step through the time zones. Once you step away from your own zone, dashed lines on the map mark that zone (its standard 15-degree slice).
- Turning the preset schedule on during a scheduled time applies as soon as you save.
- Settings page: "Reset to defaults" is now under the watch at the top as well as at the end. The Save bar was covering the one at the end.

## v0.7.9 (23 December 2026)

- Swipes work anywhere on the screen instead of only from an edge. Inside a screen, swipe right goes back one screen; on world time, left and right step through the time zones.
- Tapping the time opens the app grid by default (the "Tap the time" setting).
- The app grid is the last stop in "rotate through all views", and its tiles are black with a thin grey outline.
- While the small compass shows, taps on the rest of the face work as usual (a tap on the compass still opens the full-screen one).

## v0.7.8 (23 December 2026)

- "Time box text colour" (automatic, black, white, grey, red, blue, green or orange). A text colour that matches the box switches to black or white.

## v0.7.7 (23 December 2026)

- Fix: both compasses stopped turning about 11 seconds after they opened. The watch's quick compass check ("peek") switches the compass off again after 11 seconds, so the face no longer uses it. The first reading arrives on its own.

## v0.7.6 (23 December 2026)

- The settings page preview runs the watch's own drawing code, and everything can be reset to the defaults.

## v0.7.5 (23 December 2026)

- Settings page: the watch preview and all the small pictures are now drawn by the watch's own code, so they follow every setting, including map colours on the big and Robinson maps, units, 12-hour time, goals and the second time's city.
- Settings page: a "Reset to defaults" button at the bottom, for one preset or for everything.
- Time box: mint green and sky blue replace pale green and pale blue, which looked white on the watch.
- Switching to another preset and saving no longer loses Main's settings when Main had never been saved as a preset (for example right after updating from 0.5.4).
- Battery row: with steps as the third item, the steps now load even when no health row is showing.

## v0.7.4 (23 December 2026)

- Settings page: a half-size watch and the preset tabs stay at the top while you scroll. Turn this off under "This page, privacy and reset".
- Settings page: much more compact. Each section is one line, choices sit beside their names, and pictures share rows.
- Step and sleep targets use less and more buttons. The sliders could change when you only meant to scroll.
- Time box and map pictures fill their tiles and are no longer cut off.

## v0.7.3 (22 December 2026)

- Settings page: everything now stays within the phone screen. In the real Pebble app the page ran off to the right, hiding preset tabs, Save and parts of Layout.

## v0.7.2 (22 December 2026)

- New settings page: a live picture of the watch at the top (tap a part to change it), presets as tabs you can edit in one go, pictures to choose from, and settings that don't apply are hidden. Saved settings are unchanged.
- A preset you open for the first time starts from preset 1, not from whichever preset was in use.
- Time box colour: white (default), pale yellow, peach, pale green, LCD olive, pale blue, grey or black. "Time box follows the sun" (off by default): your colour by day, pale yellow in golden hour, black with white digits at night.
- "Grey labels" (off by default): HI, LO, UV, the units and the small row icons in grey.
- The day/night line is pale yellow on the colour maps, and the crosshair is fainter: light blue over the sea by day, dimmer at night.
- 3D icons: half-sun sunrise and sunset, and every weather icon, lit from the sun. Goal bars are 8 px with a soft shaded edge.
- Phone battery has its own smartphone icon.
- Daylight left reads 8h12.
- Views: the current time at the top right, and a line under the title showing which of the seven views you're on. Swipe right from the left edge goes back one view (from the first, to the face).
- World time: once you step to another zone, the date row shows the place and its day.
- Full-screen compass: a red N for north and no inner ring of ticks.
- Map pop-ups: heart rate keeps its place in the stack when it reaches 100.
- Travel preset: the time sits right under the map, with the sun row below it.
- The map's sun stays flat (the 3D sun ball is gone).
- Updating keeps your look: the new settings start off, and installs from before 0.6 keep flat icons.

## v0.7.1 (22 December 2026)

- Icon style setting: 3D (the default for new installs) or Flat. 3D icons are lit from where the sun is on the map, from 16 directions: heart, batteries, umbrella, sunrise and sunset, sunny weather, tide waves, Bluetooth, steps, sleep, the globe, the goal bars and the map's sun. Updating keeps the flat icons until you pick 3D.
- The normal map is 11 px wider, and the top-left items sit at the left edge in line with the rows. There, a 3-digit heart rate shows in red without the heart, battery 100 drops its icon, and time left is cut to 2 characters (9h, <d for under a day, 3d, 2w for whole weeks from 10 days, ch while charging).
- Map pop-ups: a heart rate of 100 or more shows in red without the heart, and 10,000 steps or more as whole thousands (23k). New pop-up spaces for the wider map.
- Fix: the app grid's app lists and the preset names now show on the settings page.

## v0.7.0 (22 December 2026)

- Full-screen compass redesigned: a grey plate like the pop-up's with flat-head screws, a sunk dial behind a raised lip, degree numbers every 30, a two-tone north arrow, and an LCD window with the direction and the heading in 7-segment digits. The middle says TRUE NORTH, or MAG NORTH until a location is known. CALIBRATING and NO COMPASS show in the LCD.
- The small pop-up compass is lit from the sun on the map: its ring, dial edge and rivets turn as the sun moves (top-left light when there's no sun on screen).
- While the small compass is showing, the tide and wind arrows turn with the watch and point the real way.

## v0.6.9 (22 December 2026)

- Updating from an older version keeps your look. Settings you never changed now stay at the old defaults instead of switching to the new ones when you first press Save: rows, rounded map corners, step goal, flick, swipes, world time rows, and the app opening on the face. The battery row isn't added to a big map you already had.

## v0.6.8 (22 December 2026)

- Map pop-ups: new "Smart" fill order (the default): one per line up the left side, widest at the bottom, then along the bottom, then up the right. Each item keeps a place wide enough for its widest value, so nothing jumps around when a number grows. New "Up both sides" order.
- The default pop-up look is now white text with a 2 px black outline (outlines are drawn under all the text so lines never cover each other). The black-text look keeps a 1 px white outline.
- Black boxes: Box size setting (Roomy, Compact, Joined; Joined replaces the old Join switch) and Corner size (Round or Small, which also sets the map's rounded corners).
- Presets: Work stacks temperature, battery, heart rate and Bluetooth up the left. Travel uses the huge Robinson map. The big Robinson on the right shows the top-left items beside it.
- Weather graph row leaves out the icon and temperature when a weather row is also on screen.

## v0.6.7 (22 December 2026)

- **World time:** stepping shows one city per time zone (the offsets in force now, so zones follow daylight saving), always moving one zone west or east. Your own world clocks win their zone, otherwise the best-known city does. Select jumps to UTC, which isn't a stop when stepping. The text under the time is white, and the bottom row now shows battery, Bluetooth and heart rate by default.
- **Rotate through all views:** a new choice for the flick, taps and swipes. Each use opens the next view (world clocks, calendar, sun and moon, weather, health, tides, compass), then goes back to the face. It's the default for swipe left.
- **Swipe settings** now say which edge each swipe starts from.
- **Battery row first:** if a map size takes away the row you picked for battery, Bluetooth and heart rate, it moves to the lowest row still showing. A two-row weather graph never covers it.
- **Map pop-ups without a box** get a 1 px outline in the opposite colour, so they read over any part of the map.
- **New defaults** (new installs and after a reset): rows sun, tides, weather, health; rounded map corners; 8000 steps; no wrist flick; swipe up for the weeks, left to rotate, right for health.
- **Presets have their own looks:** Work (big map, the weeks, pop-ups up the left), Travel (huge Robinson with battery and heart pop-ups) and Beach (tides first, weather graph, daylight left) start from these the first time they're opened and after a reset. Presets you've already saved keep your values.

## v0.6.6 (22 December 2026)

- **App grid:** with no apps picked, it fills with the first nine watch apps in the order the Pebble app lists them (no longer sorted by name), and the settings page now shows those nine so they can be changed. The order is logged so it can be checked against the watch's app menu.

## v0.6.5 (22 December 2026)

- **Full-screen compass:** in the app, tap the small compass to open it (it's also a choice for the flick, taps, swipes and the screen the app opens on). It shows true north with a turning dial, the heading and its direction (like WSW), and the declination it corrects for.
- **Calibration guide:** when the compass asks for calibration, a ring appears and fills as you tilt the watch each way. Tap the middle of the compass to show or hide it any time.
- The README and store texts explain using the app on a Quick Launch button with the face.

## v0.6.4 (22 December 2026)

- **Map pop-ups:** pick up to eight items to show over the map. Each map size has fixed spaces one row tall along its edges, over ocean and Antarctica, stacked with the rows' 2 px gap. Items fill them in order (bottom to top, left to right by default; or right to left, or one side's stack first) and an item that fits nowhere is left out. They now work on the normal small map too. The old corner and ocean picks carry over.
- Pop-up look: black boxes (default), or no box with white or black text. A setting joins neighbouring boxes into one black block.
- **New map size:** big Robinson at its true shape on the right, leaving room for pop-ups over the Pacific.
- **Settings page:** every section folds open and closed and starts closed, so the page opens as a short list. Map pop-ups have their own section.

## v0.6.3 (22 December 2026)

- Big and huge maps move battery, Bluetooth and heart rate to the lowest row unless a row already shows them (a setting can turn this off).
- Top-left line 2 and the status row show a battery icon when they show a battery level; phone battery uses the same battery icon as the watch.
- The tide screen's hour labels stay on screen at the edges.

## v0.6.2 (22 December 2026)

- **Date row:** pick what goes on the left and right under the time: weekday (short or full), the date in eight formats, week number, day of the year, or any small item from the custom row list, all in black on white. If both sides don't fit, a full weekday shortens, then the left side makes way.
- The settings page now runs in screen order: presets, layout, map, time and date, custom rows, health, location, then the screens and Bluetooth.

## v0.6.1 (22 December 2026)

- Map items now sit on small black pop-ups with the same rounded corners as the time box, inside the map's border.
- Rounded corners and the border now work on the big and huge maps too.

## v0.6.0 (22 December 2026)

- **Presets:** keep up to four sets of settings (named on the settings page), and switch between them by hand or on a schedule: by time and day, when you're at work or home (saved spots, within about 1 km), or near the coast.
- **Custom rows:** four rows you build yourself, each with up to four items from one list (battery, phone battery, Bluetooth, heart rate, steps, sleep, temperature, UV, wind, rain, sunrise, sunset, daylight left, second time, tides, elevation). Items that don't fit are left out.
- **Map size:** normal, big, or a new huge Robinson map that fills the width at its true shape (two rows make way). Big and huge maps can show an item in each empty Robinson corner, or up to three along the Southern Ocean on the flat map.
- **World time:** the first row always shows the city, its offset and the difference from you (shortened for long city names); a new row shows daylight saving (on or off, and the next change).
- **App:** opens on the compass by default (made for a Quick Launch button), closes back to the face after 30 seconds without use (setting), and has a new app grid: nine apps as tiles with no gaps, tap to open (uses the Pebble app's app list and launcher).
- A switch at the top of the settings page resets everything to defaults.

## v0.5.4 (21 December 2026)

- The world time screen opens on a city in your own time zone.
- In the app, on the world time screen, Up and Down step west and east through the cities, and Select jumps to London. Elsewhere the app still only uses Back.

## v0.5.3 (21 December 2026)

- Swipes that open views now start at the screen edge they move away from, with about 30 px of grace (swipe up from the bottom edge, left from the right edge, and so on). Swipes in the middle of the screen no longer open views by accident. Stepping between cities in the world view still works from anywhere.

## v0.5.2 (21 December 2026)

- The compass plate is taller (87 px) so it covers the map and the whole row under it instead of cutting that row in half. If the time box sits right under the map, it keeps the old size.
- The companion app now behaves like the watchface: the wrist flick, taps and swipes open and close views, and views close after their set time. Its only button is Back, which closes a view and then exits. The screen the app opens on stays until you close it.

## v0.5.1 (21 December 2026)

- The Internet permission now lists every web host the phone uses (the official tide services and the magnetic model check), with an up-to-date reason. Without this the phone app could block the official tide requests and fall back to Open-Meteo.

## v0.5.0 (21 December 2026)

- Tides come from official services where they exist: LINZ (New Zealand), NOAA (United States), the Canadian Hydrographic Service, the Marine Institute (Ireland) and Kartverket (Norway). Elsewhere they still come from Open-Meteo Marine, which is also the fallback.
- Tides are fetched again after a move of 10 km (was 20 km), and the arrow to the water is worked out again every hour from your latest location.
- The phone checks monthly for a newer World Magnetic Model file (`data/WMM.COF`), so the compass can move to WMM2030 without a rebuild.
- The battery row's third item can also be UV, wind, rain chance, the next tide, last night's sleep, daylight left, sunrise or sunset.

## v0.4.0 (21 December 2026)

- The moon's shadow points away from the sun as the two sit on the map.
- Atlas look and the twilight line are the defaults (existing settings switch once).
- New map look: height colours (green lowlands, khaki hills, brown mountains).
- The umbrella turns blue when rain is likely in the next 3 hours.
- Sun row middle can show daylight left (or time to sunrise at night) instead of the second time.
- Optional short buzz on the hour.
- The world screen shows all of the original Casio world-time cities (48 plus UTC) as marks you can step through, each with its own daylight-saving rules.
- The battery, Bluetooth and heart row has a third item you can pick: the other battery, steps, second time, temperature or the next sunrise or sunset.

## v0.3.0 (20 December 2026)

- Added the companion watch app, **Last Light App**, built from the same code. It has touch and button control of all the views.
- Bigger default map, an uncropped true-shape Robinson map, a location crosshair setting, and settings that carry over between versions.
- Top-left lines can show watch or phone battery, or time left. Added a "Time and units" settings section, °F, GPS elevation and a tide-direction arrow.
- Code comments, AGENTS.md and a cleaned-up README for publishing under GPLv3.

## v0.2.0 (20 December 2026)

No separate snapshot of this stage was kept, so it has no tag. Its changes are in v0.3.0.

- Renamed to **Last Light**.
- Night darkness options, map looks (colour, atlas and no colour) and cloud cover.
- Full-screen views: world clocks on a big map, sun and moon with golden hour, weather graph, health, tide chart, calendar and compass.
- Touch turned out not to reach watchfaces, so a wrist flick opens one chosen view instead.

## v0.1.0 "Terminator" (20 December 2026)

The first build under the working name "Terminator".

- A live day, night and twilight world map with snow by season, mountain relief, the sun and the moon in its phase.
- Time box, date, weather from the Pebble app's weather plugin, tides from Open-Meteo Marine, steps, heart rate and sleep.
- Flat or Robinson map, a second time zone, and manual tide shift settings (later removed).

## design (19 December 2026)

Research and layout drafts, kept in `docs/design/`.

- Looked at existing day/night map faces and analysed how they work.
- Drew several layouts. A layout in the style of a Casio digital watch (round world-time dial, segment time display, map panel) was drawn and set aside in favour of the Last Time-style layout. The Casio-style drafts are kept for a possible later variant.
- Picked the Last Time-style layout: a map top right, a battery, Bluetooth and heart block top left, a big time box, and rows for sun, weather, tides and health.
