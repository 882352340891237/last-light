#!/usr/bin/env python3
"""Builds src/pkjs/preview.js: the watch face's C code as WebAssembly, for the settings page's preview.

Run it after any change to src/c or resources/data:   python3 tools/preview/build.py
Needs the Pebble SDK (for pebble.h), one finished `pebble build` (for the generated ids) and the zig
compiler:   pip install ziglang
With --check it only says whether preview.js is up to date (it holds a hash of the files it was built from).
"""
import base64, glob, hashlib, json, os, re, shutil, struct, subprocess, sys, tempfile, zlib
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
os.chdir(ROOT)
OUT = 'src/pkjs/preview.js'
# The app mode and test headers are local files that must not change the result.
FILES = sorted(glob.glob('src/c/*.c') + ['src/c/' + h for h in ('astro.h', 'gfx.h', 'map.h', 'gen_layout.h', 'gen_icons3d.h', 'gen_tzmap.h')] +
               glob.glob('resources/data/*.bin') + ['tools/preview/preview.c', 'tools/preview/build.py'])
digest = hashlib.sha256(b''.join(open(f, 'rb').read() for f in FILES)).hexdigest()[:16]
if '--check' in sys.argv:
    ok = os.path.exists(OUT) and digest in open(OUT).read(2000)
    print('preview.js is up to date' if ok else 'preview.js is OUT OF DATE: run python3 tools/preview/build.py')
    sys.exit(not ok)

tmp = tempfile.mkdtemp()
inc = tmp + '/inc'
os.makedirs(inc + '/src')
sdk = sorted(glob.glob(os.path.expanduser('~/.local/share/pebble-sdk/SDKs/*/sdk-core/pebble/emery/include')))[-1]
for f in glob.glob(sdk + '/*.h'): shutil.copy(f, inc)
shutil.copy('build/emery/src/resource_ids.auto.h', inc + '/src/')
shutil.copy('build/include/message_keys.auto.h', inc)
s = open(inc + '/pebble.h').read()   # the C library has its own time functions
a = s.index('struct tm {'); s = s[:a] + s[s.index('uint16_t time_ms(', a):]
open(inc + '/pebble.h', 'w').write(s)
open(inc + '/pebble_warn_unsupported_functions.h', 'w').write('')
open(inc + '/pre.h', 'w').write('''#include <time.h>
time_t h_time(time_t *); struct tm *h_localtime(const time_t *); time_t h_mktime(struct tm *);
''')
keys = json.load(open('package.json'))['pebble']['messageKeys']
open(inc + '/keys.h', 'w').write(''.join('K(%s)\n' % re.sub(r'\[.*', '', k) for k in keys))

def once(s, a, b):
    assert s.count(a) == 1, a
    return s.replace(a, b)
m = open('src/c/main.c').read()
m = once(m, 'int main(void) {', 'int watch_main(void) {')
m = once(m, 'static void draw_view(void) {', 'static void draw_view(void) {\n  return;   // full screens are not part of the preview')
m = once(m, 'static void pop_text(int id, const RowItem *it, int l, int cap) {', 'static void pop_text(int id, const RowItem *it, int l, int cap) {\n  extern uint8_t h_pops[8][4]; extern int h_npops;\n  uint8_t box[4] = {id, l, cap, item_w(id, it)}; memcpy(h_pops[h_npops++ & 7], box, 4);')
m = re.sub(r'#if __has_include\("(app_mode|test_\w+)\.h"\)', '#if 0', m)
open(tmp + '/main_h.c', 'w').write('#line 1 "src/c/main.c"\n' + m)

# ---- resources
def res(n): return open('resources/data/%s.bin' % n, 'rb').read()
def small_map(n):   # the snow table: only the pixels with snow on the sample day (build_snow() in map.c)
    d = res(n); w, h, ns = struct.unpack_from('<3H', d); base = 6 + 3 * w * h
    x = ((355 - 15) * 25600) // 3044; m0 = (x >> 8) % 12; f = x & 255; out = b''; k = 0
    for i in range(ns):
        e = d[base + 14 * i: base + 14 * i + 14]
        if (e[2 + m0] * (256 - f) + e[2 + (m0 + 1) % 12] * f) * 100 >= 35 * 16 * 256: out += e[:2]; k += 1
    return struct.pack('<3H', w, h, k) + d[6:base] + out
def small_icons():   # without the compass plates (the last icons), which the preview never shows
    d = res('icons'); n = d[0]; hd = [struct.unpack_from('<BBH', d, 1 + 4 * i) for i in range(n)]
    plate = int(re.search(r'#define IC_PLATE (\d+)', open('src/c/gen_layout.h').read()).group(1))
    return d[:1 + 4 * n + hd[plate][2]]
names = {'fonts': res('fonts'), 'icons': small_icons(), 'icons3d': res('icons3d'), 'map_eq': small_map('map_eq'), 'map_rb': small_map('map_rb'),
         'colours': res('colours'), 'cities_eq': res('cities_eq'), 'cities_rb': res('cities_rb')}
r = ''.join('static const uint8_t R_%s[] = {%s};\n' % (k, ','.join(map(str, v))) for k, v in names.items())
r += 'static const struct { const uint8_t *p; size_t n; } RES[] = {{0, 0}, %s};\n' % ', '.join('[RESOURCE_ID_%s] = {R_%s, sizeof R_%s}' % (k.upper(), k, k) for k in names)
open(inc + '/res.h', 'w').write(r)

# ---- compile; Pebble services the preview has no use for become functions that do nothing
def cc(stubs):
    open(tmp + '/stubs.c', 'w').write('\n'.join(stubs))
    env = dict(os.environ, ZIG_GLOBAL_CACHE_DIR=tempfile.gettempdir() + '/zig-cache')
    return subprocess.run([sys.executable, '-m', 'ziglang', 'cc', '-target', 'wasm32-wasi', '-mexec-model=reactor', '-Oz', '-flto', '-s', '-w', '-std=gnu11',
        '-fno-strict-aliasing', '-DPBL_PLATFORM_EMERY', '-DPBL_COLOR', '-DPBL_RECT', '-DPBL_HEALTH', '-DPBL_COMPASS', '-DPBL_DISPLAY_WIDTH=200',
        '-DPBL_DISPLAY_HEIGHT=228', '-I' + inc, '-I' + tmp, '-Isrc/c', '-include', inc + '/pre.h', '-Dtime=h_time', '-Dlocaltime=h_localtime', '-Dmktime=h_mktime',
        '-Wl,--gc-sections', 'src/c/gfx.c', 'src/c/map.c', 'src/c/astro.c', 'tools/preview/preview.c', tmp + '/stubs.c', '-o', tmp + '/p.wasm'],
        env=env, stderr=subprocess.PIPE, text=True)
STUBS = '''accel_tap_service_subscribe accel_tap_service_unsubscribe app_timer_cancel layer_mark_dirty light_enable persist_delete touch_service_subscribe
touch_service_unsubscribe vibes_short_pulse window_stack_push'''.split()
head = open(inc + '/pebble.h').read()
stubs = []
for _ in range(6):
    p = cc(stubs)
    miss = sorted(set(re.findall(r'undefined symbol: (\w+)', p.stderr)))
    if p.returncode == 0 or not miss: break
    have = [x.split('(')[0].split()[-1].strip('*') for x in stubs if '(' in x]
    if not stubs: stubs = ['#include <pebble.h>']
    for f in miss:   # a do-nothing function with the header's own declaration
        d = re.search(r'^([A-Za-z_][\w \*]*?\**\s*\**%s\([^;{]*\));' % f, head, re.M)
        assert d, f
        void = d.group(1).startswith('void ') and not d.group(1).startswith('void *')
        ret = d.group(1)[:d.group(1).index(f)].strip()
        stubs.append(d.group(1) + (' {}' if void else ' { static %s z; return z; }' % ret))
if p.returncode: sys.exit(p.stderr[-4000:])
w = open(tmp + '/p.wasm', 'rb').read()
z = zlib.compressobj(9, zlib.DEFLATED, -15)
b = base64.b64encode(z.compress(w) + z.flush()).decode().replace('+', '-').replace('/', '_').rstrip('=')
open(OUT, 'w').write("// Generated by tools/preview/build.py (don't edit): the watch face's own drawing code as WebAssembly, deflated,\n// in base64 with - and _ (a link would write + and / as three characters).\n"
                     "// Built from sources with hash " + digest + ". page.js draws its watch pictures with it.\nmodule.exports = '" + b + "';\n")
print(OUT, len(b) // 1024, 'KB')
shutil.rmtree(tmp)
