#!/bin/sh
# Builds the companion watch app (Last Light App) from the same source as the face.
# It copies src/ and resources/, swaps in app/package.json (its own name and UUID, watchface false)
# and adds app_mode.h (LL_APP 1 in main.c) and app_mode.js (the phone side knows it's the app).
# Run from the repository root: sh app/build.sh
# The result is build-app/build/build-app.pbw
set -e
rm -rf build-app && mkdir build-app
cp -r src resources wscript build-app/
cp app/package.json build-app/package.json
cp app/app_mode.h build-app/src/c/app_mode.h
cp app/app_mode.js build-app/src/pkjs/app_mode.js
mkdir -p build-app/resources/images && cp app/menu_icon.png build-app/resources/images/menu_icon.png
[ -d node_modules ] && cp -r node_modules build-app/ || true
cd build-app && pebble build
