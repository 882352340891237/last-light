# Guide for developers and AI coding tools

Read this before you change anything. [docs/code-map.md](docs/code-map.md) says what is in which file, and [docs/decisions.md](docs/decisions.md) why it's like that.

## Where it stands

- Last Light is a watchface for the **Pebble Time 2** (platform `emery`: 200×228 pixels, 64 colours, touch), and an app from the same source. Both are in the Pebble store.
- `package.json` has the version on `main`, and `download/` holds the version in the store. When `package.json` is ahead, that version is still to be tried on a real watch and released. [CHANGELOG.md](CHANGELOG.md) says what's in each.
- 0.8.20 was the first version since the code was reorganised. The tests can't check the compass, touch, buzzes, sound, light, or the settings page inside the real Pebble app.
- Waiting for others: touch for watchfaces in PebbleOS. The face's taps and swipes are ready for it.

## Build and test

```
uv tool install pebble-tool        # or: pip install pebble-tool
pebble sdk install latest
npm install

npm run build                      # both: build/*.pbw and build-app/build/build-app.pbw
npm test                           # all the tests, about a minute; needs one build first, which unpacks Clay
npm run preview                    # after any change in src/c or resources/data
pebble install --emulator emery    # add --vnc on a machine without a display
```

`npm run preview` needs `pip install ziglang`, and the tests of the settings page need `npm install --no-save playwright`. GitHub runs the tests and both builds on every push.

| Tests | What they check |
|---|---|
| `python3 tests/watch/run.py` | The watch program: about 1,900 screens against `expected.txt`, and calculations. Changed screens are saved in `build/watch-tests`. `--accept` once they're right, `--against FOLDER` to see them beside another copy of the source |
| `node tests/phone/run.js` | The phone script with a made-up phone, watch and internet: what it sends, asks for and stores. `--accept` too |
| `node tests/page/run.js` | The settings page in a browser, and that it lists the same rows as the watch draws. With `--against FOLDER` it also compares pictures of the whole page with another copy |

Look at a changed picture before you accept it. A bug fix needs a test that failed before it.

## Rules

- **Keep it tidy as you go.** The author doesn't want a pile of quick fixes and then a big clean-up. With each change: put it in the file whose job it is, take out what it replaces, add its test, and update these documents.
- **Never break an update.** People have settings and data saved by every version since 0.5.1. Don't rename a message key, a resource, a `localStorage` name or an option's value, don't reorder `messageKeys`, don't give a storage number another use, and don't change the table in `backup.js`. New ones go at the end.
- **Keep the UUIDs** in `package.json` and `app/app.json`. With another one, the store and the watches see another program.
- **Privacy.** Only the rounded place goes into a web request, and a request with several points starts from the middle of the cell. No analytics. Every website is in the README's table and in `usesPermissions`.
- **Memory on the watch.** Keep at least 6 KB free after the build ("Free RAM available"). When it runs out, settings stop reaching the watch and nothing says so. Put what only the app needs behind `#if LL_APP`. A saved struct has room for 256 bytes at most.
- **Speed on the watch.** Decimals are slow: whole numbers for anything done per pixel.
- **Names.** Whole words. C has `snake_case`, `UPPER_CASE` for constants, `g_` for what files share and `s_` for what one keeps. JavaScript has `camelCase` and Python follows PEP 8. A name says its unit when it isn't the obvious one: `_x10` is ten times the value, `_e4` ten thousand times, `_q` quarter pixels.
- **Comments** say why. What the code does should show from the code.
- **JavaScript in `src/pkjs` is ES5** (`var`, no arrow functions), because older phones run it. The files that go into the settings page have more limits: see the top of `page.js`.
- **Generated files** aren't edited by hand. The code map says what makes them.
- **What people see** is also in the README: its text and pictures change together with the feature.

## Recipes

**Add a setting**

1. Add its key at the **end** of `pebble.messageKeys` in `package.json`.
2. Add the control to `src/pkjs/config.js`. A select's values are strings.
3. Add the key to `NUMBERS` in `src/pkjs/watch_settings.js`, or it never reaches the watch.
4. Add a field at the **end** of `Settings` in `src/c/settings.h`, name it as `NEWEST_FIELD`, and give it a default and a line in `RULES` in `settings.c`. Older saved settings are shorter, so the new field keeps its default.
5. The page shows it by itself, at the end of the part of the page that its section in `config.js` belongs to. To place it, add it to a list in `page_sections.js` or `page_cards.js`; if it only matters with another setting, add a line to `IS_USED`.
6. Presets, undo and backup codes need nothing.
7. `npm run preview`, then the tests. The saved settings are a byte longer now, so every scenario of the watch reports a change, with no pictures if that's all, and so do the phone's transcripts. Run both with `--accept`.

**Add an item** (a single reading for your own rows, the date row and the pop-ups): a number in `settings.h`, its content in `items.c`, and a line in `ITEM_OPTIONS` in `config.js` and in `GROUPS` in `page_sheets.js`.

**Add a row**: a `ROW_` number in `settings.h`, its drawing in `rows.c`, and lines in `ROW_OPTIONS` in `config.js` and `ROW_NAMES` in `page_controls.js`.

**Add a full screen**: a `VIEW_` number in `settings.h`, a `view_*.c` file, a line where `views.c` draws them and in its `ROTATION`, one in `VIEW_OPTIONS` in `config.js`, and a picture in `pics.js` with its name in `page_sheets.js`.

**Change the order of rows on the face**: `face.c` decides it, and `page_face.js` follows the same rules for the list and the places to tap.

**Release a version**

1. Raise the version in `package.json`. The store refuses one it already has.
2. Give the notes in CHANGELOG.md their version and date.
3. `npm test`, `rm -rf build build-app`, `npm run build`.
4. In the emulator, install the store's version from `download/`, change some settings, install the new one over it, and check that they're still there.
5. After the upload to the store, copy the new files over the ones in `download/` and press Run workflow on "Make a release".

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

The emulator has no compass, so the heading shows as "--".
