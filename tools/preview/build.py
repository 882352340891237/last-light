#!/usr/bin/env python3
"""Builds src/pkjs/preview.js: the watch face's C code as WebAssembly, for the pictures on the settings page.

Run it after any change to src/c or resources/data:   python3 tools/preview/build.py
Needs the Pebble SDK (for pebble.h) and the zig compiler:   pip install ziglang
With --check it only says whether preview.js is up to date (it holds a hash of the files it was built from).
"""
import base64
import glob
import hashlib
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, ROOT + '/tests/watch')
import harness  # noqa: E402  (it already knows how to compile the watch program without a watch)

OUTPUT = 'src/pkjs/preview.js'
RESOURCES = ('fonts', 'icons', 'icons3d', 'map_eq', 'map_rb', 'colours', 'cities_eq', 'cities_rb')
LONGEST_LINK_FIXES = 6   # adding a missing function can show that another one is missing


def source_files():
    code = glob.glob('src/c/*.c') + [h for h in glob.glob('src/c/*.h') if not h.endswith('app_mode.h')]
    return sorted(code + glob.glob('resources/data/*.bin') + ['tools/preview/preview.c', 'tools/preview/build.py'])


def hash_of_sources():
    digest = hashlib.sha256()
    for path in source_files():
        with open(path, 'rb') as file:
            digest.update(file.read())
    return digest.hexdigest()[:16]


def is_up_to_date():
    if not os.path.exists(OUTPUT):
        return False
    with open(OUTPUT, encoding='utf8') as file:
        return hash_of_sources() in file.read(2000)


def resource(name):
    with open('resources/data/%s.bin' % name, 'rb') as file:
        data = file.read()
    if name != 'icons':
        return data
    # Without the compass plates, the last and by far the largest icons, which the preview never shows.
    count = data[0]
    starts = [struct.unpack_from('<BBH', data, 1 + 4 * i)[2] for i in range(count)]
    with open('src/c/gen_layout.h', encoding='utf8') as file:
        first_plate = int(re.search(r'#define IC_PLATE (\d+)', file.read()).group(1))
    return data[:1 + 4 * count + starts[first_plate]]


def write_resources(path):
    lines, entries = [], []
    for name in RESOURCES:
        data = resource(name)
        lines.append('static const uint8_t BYTES_%s[] = {%s};' % (name, ','.join(map(str, data))))
        entries.append('[RESOURCE_ID_%s] = {BYTES_%s, %d},' % (name.upper(), name, len(data)))
    lines += ['static const struct {', 'const uint8_t *bytes;', 'size_t size;', '} RESOURCES[] = {'] + entries + ['};', '']
    harness.write(path, '\n'.join(lines))


def compile_preview(folder, stubs):
    harness.write(folder + '/stubs.c', '\n'.join(stubs))
    include = folder + '/include'
    sources = [path for path in sorted(glob.glob('src/c/*.c')) if not path.endswith(('/main.c', '/seconds.c'))]
    command = [sys.executable, '-m', 'ziglang', 'cc', '-target', 'wasm32-wasi', '-mexec-model=reactor', '-Oz', '-flto', '-s', '-w',
               '-std=gnu11', '-fno-strict-aliasing', '-DSETTINGS_PREVIEW', '-DLL_APP=0', '-DPBL_PLATFORM_EMERY', '-DPBL_COLOR',
               '-DPBL_RECT', '-DPBL_HEALTH', '-DPBL_COMPASS', '-DPBL_DISPLAY_WIDTH=200', '-DPBL_DISPLAY_HEIGHT=228',
               '-I' + include, '-Isrc/c', '-include', include + '/fake_time.h', '-Dtime=fake_time', '-Dlocaltime=fake_localtime',
               '-Dmktime=fake_mktime', '-Wl,--gc-sections'] + sources + ['tools/preview/preview.c', folder + '/stubs.c', '-o', folder + '/preview.wasm']
    environment = dict(os.environ, ZIG_GLOBAL_CACHE_DIR=tempfile.gettempdir() + '/zig-cache')
    return subprocess.run(command, env=environment, stderr=subprocess.PIPE, text=True, check=False)


def stub(name, header):
    """A function that does nothing, for something in the Pebble system that the preview has no use for."""
    found = re.search(r'^([A-Za-z_][\w \*]*?\**\s*\**%s\([^;{]*\));' % name, header, re.MULTILINE)
    if not found:
        raise SystemExit('Not in pebble.h, and nowhere else either: ' + name)
    declaration = found.group(1)
    result = declaration[:declaration.index(name)].strip()
    return declaration + (' {}' if result == 'void' else ' { static %s nothing; return nothing; }' % result)


def build_wasm(folder):
    harness.prepare_headers(folder + '/include', ROOT)
    write_resources(folder + '/include/resources.h')
    with open(folder + '/include/pebble.h', encoding='utf8') as file:
        header = file.read()
    stubs = ['#include <pebble.h>']
    for _ in range(LONGEST_LINK_FIXES):
        done = compile_preview(folder, stubs)
        missing = sorted(set(re.findall(r'undefined symbol: (\w+)', done.stderr)))
        if done.returncode == 0 or not missing:
            break
        stubs += [stub(name, header) for name in missing]
    if done.returncode:
        raise SystemExit(done.stderr[-4000:])
    with open(folder + '/preview.wasm', 'rb') as file:
        return file.read()


def main():
    os.chdir(ROOT)
    if '--check' in sys.argv:
        up_to_date = is_up_to_date()
        print('preview.js is up to date' if up_to_date else 'preview.js is OUT OF DATE: run python3 tools/preview/build.py')
        sys.exit(not up_to_date)
    folder = tempfile.mkdtemp()
    wasm = build_wasm(folder)
    shutil.rmtree(folder)
    deflate = zlib.compressobj(9, zlib.DEFLATED, -15)
    # base64 with - and _, because a link would write + and / as three characters each
    text = base64.urlsafe_b64encode(deflate.compress(wasm) + deflate.flush()).decode().rstrip('=')
    harness.write(OUTPUT, '// Generated by tools/preview/build.py: the watch face\'s own drawing code as WebAssembly, deflated, in base64\n'
                  '// with - and _. page.js draws its watch pictures with it. Built from sources with hash %s.\n'
                  "module.exports = '%s';\n" % (hash_of_sources(), text))
    print(OUTPUT, len(text) // 1024, 'KB')


if __name__ == '__main__':
    main()
