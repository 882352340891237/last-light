#!/bin/sh
# Builds the app version (Last Light App) from the watchface's source: sh app/build.sh, from any folder.
# The result is build-app/build/build-app.pbw.
#
# It's a copy of the source in build-app/ with four things changed: package.json (make_package.js), the menu icon, and
# app_mode.h and app_mode.js, by which the code on the watch and on the phone know that they're the app.
set -e
cd "$(dirname "$0")/.."
rm -rf build-app
mkdir -p build-app
cp -r src resources wscript build-app/
if [ -d node_modules ]; then cp -r node_modules build-app/; fi
node app/make_package.js > build-app/package.json
cp app/app_mode.h build-app/src/c/
cp app/app_mode.js build-app/src/pkjs/
mkdir -p build-app/resources/images
cp app/menu_icon.png build-app/resources/images/
cd build-app
pebble build
