# Decisions

Why Last Light is the way it is, where the code alone doesn't tell. If you undo one of these, change it here too.

## The watch

**The flat map leaves out the poles.** It goes from 80° north to 60° south, so the places where people live are bigger. The huge size has room for more, so it goes on to 86° south, at the same scale: a map that shrank to fit would lose what the size is for. The far north stays cut off, because there's only sea ice.

**The flat and the Robinson map are stored apart.** One could be worked out from the other, which would save about 50 KB, but about 1 land pixel in 10 then lands somewhere else and the coasts get rougher. A finer map to make both from would be larger than the two together, because the snow and the seasons are stored by pixel. There's about 44 KB free of the store's 256, so it isn't needed.

**One closing time to set.** The face closes a view after a while, and the app closes itself, which ends the view too. The app only offers the time for views when it's set to never close.

**Our own drawing, not Pebble's.** Pebble draws custom fonts without grey edges and only at whole pixels. `gfx.c` writes to the frame buffer itself, from glyphs with four shades, placed to a quarter pixel.

**Icons and letters stay in flash.** They're read as they're drawn. When the 14 KB font file was kept in memory, the app version could run out after an update and all the text vanished.

**Free memory comes first.** When it runs low, Pebble drops messages from the phone and says nothing: settings simply stop arriving (0.8.7 had this). So big things are only built into the app version when the face can't use them, buffers have a fixed size, and nothing asks for memory while drawing.

**Seconds after a flick, not only with the light.** A tick each second wakes the watch 60 times as often, so seconds are off by default and can be shown only when you look. The backlight alone doesn't tell when that is: Pebble keeps it off in bright light, even after a flick, and it can be switched off. So a flick counts by itself. If a flick also opens a view, it still does. The place of the seconds stays empty while they're hidden: a time that moves over for them would do so just when it's being read.

**Each second only draws the seconds.** The rest of the face would be the same, so `screen.c` leaves the last picture in the frame buffer. The window has no background colour for that reason: Pebble would fill it first.

**A smaller time buys a row.** A row takes 17 pixels. Digits of 48 instead of 57 pixels with tighter gaps give exactly that, and on the 24-hour clock seconds force the time down to 48 anyway. The time stands where 12:58 would be in the middle, so it doesn't move at 10:00. The seconds are narrow digits because there are only 28 pixels beside a 24-hour time.

**Whole numbers in the map.** The watch works out `double`s in software, and the map has about 11,000 pixels. So it uses whole numbers scaled up, and is only worked out again every few minutes.

**Saved data only grows.** New settings go at the end of the struct, new messages at the end of `messageKeys`, and a storage number is never used twice. An update then finds everything the older version left. Every number that comes in is checked against a table of limits, so bad data can't reach a list it doesn't fit.

**The compass ignores small changes.** The sensor is never still. Under 3 degrees nothing moves, small turns ease in and big ones happen at once. When the watch is face down, PebbleOS turns the heading by 180 degrees, and the sky map counts on that.

**Touch only in the app version.** Pebble gives watchfaces no touch. The face still asks for it, so taps and swipes will work there if that changes.

**No planets on the map.** They were tried in 0.8.4 and taken out in 0.8.6: too small to tell apart. The sky map has them.

## The phone

**Your place is rounded first.** The README promises that nobody gets more than a cell of about 1 km. Requests with several points around you have to start from the middle of the cell too: rounding each point by itself gives away much more (fixed after 0.8.19).

**Official tides where there are any.** A model of the open sea doesn't know what a harbour or a river mouth does to the tide. The model is for everywhere else.

**The holiday list is one file for the whole world.** Asking for one country would say where you are.

**Open-Meteo's tides are moved 30 minutes later.** Compared with official times on open coasts, the model was that much early.

**One message at a time.** Pebble refuses a message while another is on its way.

**The weather comes from the Pebble app first**, so people choose their own weather source there. Open-Meteo only fills in what that doesn't have.

**The holiday list leaves out the Falkland Islands.** They weren't in the list of places this was built from, and catching every exception isn't worth the work. The pictures use them only as a sample place.

## The settings page

**Clay stays underneath.** It stores the settings and knows how to get them to and from the phone. `page.js` moves its controls around and adds its own, but never saves anything itself. If it fails, a plain page with all the settings is left.

**The page's code is sent as text.** Clay turns the function it's given, and any functions in its data, into text and puts them in the page. That's why the `page_*.js` files are written in old JavaScript and can't `require` anything.

**The pictures come from the watch's own code**, so they follow every setting. The price is that `preview.js` has to be built again after a change in `src/c`; a test checks that.

**No `configPage` in package.json.** It would replace this page for everyone, with older apps too.

**The table in `backup.js` never changes.** A backup code only says what's different from it, so another table would give old codes another meaning.

**Everyone got the 3D icons in 0.8.7**, also those who had the flat ones by default. Other defaults that changed in 0.6 stayed as they were for people who updated (`migrate.js`).

## The tests

**The real program, on a computer.** The watch code is compiled with a small imitation of the watch and drawn screen by screen. That takes seconds, where the emulator takes minutes. What it can't show: the real compass, touch, buzzes, speaker, light, and how memory behaves.

**Pictures are kept as short fingerprints** in `tests/watch/expected.txt`. A failing test saves the picture for you to look at.

## Choices nobody wrote a reason for

They work, and changing one needs no more than a good reason:

- The flat map is cut at the Bering Strait.
- By default a view closes after 60 seconds on the face, and the app closes after 30.
