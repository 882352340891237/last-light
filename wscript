#
# Pebble wscript build configuration
#
# This file should be placed in the root of your watchface project.
# Usually no modifications are needed.
#
import os.path

top = '.'
out = 'build'


def options(ctx):
    ctx.load('pebble_sdk')


def configure(ctx):
    ctx.load('pebble_sdk')


def build(ctx):
    ctx.load('pebble_sdk')

    build_worker = os.path.exists('worker_src')
    binaries = []

    cached_env = ctx.env
    for platform in ctx.env.TARGET_PLATFORMS:
        ctx.env = ctx.all_envs[platform]
        ctx.set_group(ctx.env.PLATFORM_NAME)
        app_elf = '{}/pebble-app.elf'.format(ctx.env.BUILD_DIR)
        ctx.pbl_build(source=ctx.path.ant_glob('src/c/**/*.c'),
                      target=app_elf, bin_type='app')

        if build_worker:
            worker_elf = '{}/pebble-worker.elf'.format(ctx.env.BUILD_DIR)
            binaries.append({'platform': platform, 'app_elf': app_elf,
                             'worker_elf': worker_elf})
            ctx.pbl_build(source=ctx.path.ant_glob('worker_src/c/**/*.c'),
                          target=worker_elf, bin_type='worker')
        else:
            binaries.append({'platform': platform, 'app_elf': app_elf})
    ctx.env = cached_env

    ctx.set_group('bundle')
    ctx.pbl_bundle(binaries=binaries,
                   js=ctx.path.ant_glob(['src/pkjs/**/*.js',
                                         'src/pkjs/**/*.json']),
                   js_entry_file='src/pkjs/index.js')

    # Leave webpack's source map out of the pbw. The phone never reads it, and it is as big as the
    # script itself (it carries a copy of every source file, the coastline and place data included).
    ctx.add_post_fun(drop_js_source_map)


def drop_js_source_map(ctx):
    import zipfile
    for pbw in ctx.path.get_bld().ant_glob('*.pbw'):
        path = pbw.abspath()
        with zipfile.ZipFile(path) as old:
            names = old.namelist()
            if 'pebble-js-app.js.map' not in names:
                continue
            items = [(info, old.read(info.filename)) for info in old.infolist() if info.filename != 'pebble-js-app.js.map']
        with zipfile.ZipFile(path + '.tmp', 'w', zipfile.ZIP_DEFLATED) as new:
            for info, data in items:
                new.writestr(info, data, compress_type=zipfile.ZIP_DEFLATED)
        os.replace(path + '.tmp', path)
