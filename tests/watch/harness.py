"""Builds the watch program (src/c) for this computer with fake_pebble.c in place of the watch, and runs scripts on it.

Needs a C compiler and the Pebble SDK (only its pebble.h).
"""
import glob
import json
import os
import re
import shutil
import subprocess
import tempfile
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
SCREEN_WIDTH, SCREEN_HEIGHT = 200, 228
SCREEN_BYTES = SCREEN_WIDTH * SCREEN_HEIGHT


def sdk_include():
    found = glob.glob(os.path.expanduser('~/.local/share/pebble-sdk/SDKs/*/sdk-core/pebble/emery/include/pebble.h'))
    if not found:
        raise SystemExit('The Pebble SDK is missing: pebble sdk install latest')
    return os.path.dirname(sorted(found)[-1])


def write(path, text):
    with open(path, 'w', encoding='utf8') as file:
        file.write(text)


def prepare_headers(folder, root):
    """The SDK's headers, and the ones a Pebble build would generate, changed so they compile on a computer."""
    os.makedirs(folder + '/src')
    for header in glob.glob(sdk_include() + '/*.h'):
        shutil.copy(header, folder)
    with open(folder + '/pebble.h', encoding='utf8') as file:
        text = file.read()
    start = text.index('struct tm {')   # the computer's C library has its own time functions
    write(folder + '/pebble.h', text[:start] + text[text.index('uint16_t time_ms(', start):])
    write(folder + '/pebble_warn_unsupported_functions.h', '')
    write(folder + '/fake_time.h', '#include <time.h>\ntime_t fake_time(time_t *);\n'
          'struct tm *fake_localtime(const time_t *);\ntime_t fake_mktime(struct tm *);\n')
    with open(root + '/package.json', encoding='utf8') as file:
        pebble = json.load(file)['pebble']
    media = list(enumerate(pebble['resources']['media'], 1))
    write(folder + '/src/resource_ids.auto.h', ''.join('#define RESOURCE_ID_%s %d\n' % (m['name'], i) for i, m in media))
    write(folder + '/message_keys.auto.h', '#include <stdint.h>\n' + ''.join('extern uint32_t MESSAGE_KEY_%s;\n' % k for k in pebble['messageKeys']))
    write(folder + '/keys.h', ''.join('KEY(%s)\n' % k for k in pebble['messageKeys']) +
          ''.join('RESOURCE(%d, "%s/resources/%s")\n' % (i, root, m['file']) for i, m in media))


def build(output, is_app, root=ROOT, extra_flags=(), test=None):
    """Compiles the face (is_app False) or the app version of the program in root/src/c to the file output.

    test: a C file with a main() of its own, to run instead of a script."""
    folder = tempfile.mkdtemp()
    prepare_headers(folder + '/include', root)
    flags = ['-std=gnu11', '-w', '-g', '-O1', '-fno-strict-aliasing', '-DPBL_PLATFORM_EMERY', '-DPBL_COLOR', '-DPBL_RECT',
             '-DPBL_HEALTH', '-DPBL_COMPASS', '-DPBL_SPEAKER', '-DPBL_TOUCH', '-DPBL_DISPLAY_WIDTH=200', '-DPBL_DISPLAY_HEIGHT=228',
             '-DLL_APP=%d' % is_app, '-I' + folder + '/include', '-I' + root + '/src/c', '-include', folder + '/include/fake_time.h',
             '-Dtime=fake_time', '-Dlocaltime=fake_localtime', '-Dmktime=fake_mktime'] + list(extra_flags)
    sources = sorted(glob.glob(root + '/src/c/*.c')) + [HERE + '/fake_pebble.c'] + ([test] if test else [])

    def compile_one(source):
        built = folder + '/' + re.sub(r'\W', '_', source) + '.o'
        is_watch_code = source.startswith(root + '/src/c')
        rename = ['-Dmain=watch_main'] if is_watch_code else ['-Utime', '-Ulocaltime', '-Umktime']
        if test and source.endswith('/fake_pebble.c'):
            rename.append('-Dmain=run_script')
        subprocess.run(['cc', '-c'] + flags + rename + [source, '-o', built], check=True)
        return built
    with ThreadPoolExecutor() as pool:
        objects = list(pool.map(compile_one, sources))
    subprocess.run(['cc'] + list(extra_flags) + objects + ['-lm', '-o', output], check=True)
    shutil.rmtree(folder)


def run(program, script, saved=None):
    """Runs a script. Returns what the watch did (a list of lines) and the pictures (bytes, one a screen)."""
    folder = tempfile.mkdtemp()
    saved = saved or folder + '/saved'
    done = subprocess.run([program, folder + '/pictures', saved], input=script, capture_output=True, text=True, check=False)
    with open(folder + '/pictures', 'rb') as file:
        data = file.read()
    shutil.rmtree(folder)
    lines = done.stdout.splitlines()
    if done.returncode:
        lines.append('PROBLEM: the program stopped with %d: %s' % (done.returncode, done.stderr[-2000:].strip()))
    return lines, [data[i:i + SCREEN_BYTES] for i in range(0, len(data), SCREEN_BYTES)]


def save_picture(screen, path, scale=2):
    from PIL import Image
    levels = (0, 85, 170, 255)
    pixels = b''.join(bytes((levels[(c >> 4) & 3], levels[(c >> 2) & 3], levels[c & 3])) for c in screen)
    picture = Image.frombytes('RGB', (SCREEN_WIDTH, SCREEN_HEIGHT), pixels)
    picture.resize((SCREEN_WIDTH * scale, SCREEN_HEIGHT * scale), 0).save(path)
