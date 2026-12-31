"""The scripts that the watch tests run (see fake_pebble.c for the commands).

Each function returns one script. Together they show every screen, row and item, with full data, with
none, and with values wide enough to run out of room, and use every button, tap and buzz.
"""
import struct

NOW = 1797944280   # 22 December 2026, 12:58 UTC: 09:58 in the Falkland Islands, the usual test place
HOUR = 3600
DAY = 86400

# numbers of the screens, as saved in settings (enum in the watch code)
WEEKS, SMALL_COMPASS, WORLD, SUN, WEATHER, HEALTH, TIDES, CALENDAR, APPS, COMPASS, NEXT, SKY, FEEL, STOPWATCH, TIMER, SKY_MAP = range(1, 17)
FACE_VIEWS = [WEEKS, SMALL_COMPASS, WORLD, SUN, WEATHER, HEALTH, TIDES, CALENDAR, COMPASS, SKY, SKY_MAP]
APP_VIEWS = FACE_VIEWS + [APPS, STOPWATCH, TIMER]
LAST_ITEM = 48
PLUGIN_ITEM = 200


def packed(layout, *values):
    return 'hex:' + struct.pack('<' + layout, *values).hex()


def message(**values):
    return 'message ' + ' '.join('%s=%s' % (key, str(value).replace(' ', '_')) for key, value in values.items())


def city(code, name, latitude, longitude, offset, later_offset=None, change=0):
    later_offset = offset if later_offset is None else later_offset
    return struct.pack('<4s12shhhhi', code.encode(), name.encode(), round(latitude * 100), round(longitude * 100), offset, later_offset, change)


OWN_CITIES = [
    city('STY', 'Stanley', -51.69, -57.86, -180), city('LON', 'London', 51.51, -0.13, 0, 60, 1806195600),
    city('NYC', 'New York', 40.71, -74.01, -300, -240, 1805007600), city('KTM', 'Kathmandu', 27.72, 85.32, 345),
    city('TYO', 'Tokyo', 35.68, 139.69, 540), city('HNL', 'Honolulu', 21.31, -157.86, -600)]
MORE_CITIES = [
    city('PAR', 'Paris', 48.86, 2.35, 60), city('DEL', 'Delhi', 28.61, 77.21, 330), city('LON', 'London', 51.51, -0.13, 0),
    city('RIO', 'Rio', -22.91, -43.17, -180), city('SIN', 'Singapore', 1.35, 103.82, 480), city('PPG', 'Pago Pago', -14.28, -170.7, -660)]


def place(latitude=-51.6938, longitude=-57.8536, declination=48):
    return message(LAT=round(latitude * 1e4), LON=round(longitude * 1e4), DECL=declination, ELEV=24, ELEV_GAIN=180)


def weather(now=NOW, temperature=94, feels=61, uv=6, wind=34, wind_from=250, rain=35, sky=2, first_hour=18, step=1):
    hours = [round(first_hour + 6 * ((i * step) % 24 / 12 - 1) * (1 if i % 24 < 12 else -1)) for i in range(48)]
    rains = [(i * 13) % 101 if i % 5 else 0 for i in range(48)]
    return message(WX_TIME=now - 600, WX_TEMP=temperature, WX_FEELS=feels, WX_UV=uv, WX_WIND=wind, WX_WDIR=wind_from, WX_RAIN=rain,
                   WX_COND=sky, WX_HI=128, WX_LO=52, WX_HUM=71,
                   WX_HOURLY=packed('i48b48B', now // HOUR * HOUR, *hours, *rains))


def tides(now=NOW, count=28, high=155, low=35, first=-9 * HOUR):
    times = [now + first + round(i * 6.21 * HOUR) for i in range(count)]
    heights = [(high if i % 2 else low) + (i % 4) * 7 for i in range(count)]
    return message(TIDE_TIMES=packed('%di' % count, *times), TIDE_KINDS=0xAAAAAAA & ((1 << count) - 1), TIDE_STALE=0, TIDE_BRG=75,
                   TIDE_CM=packed('%dh' % count, *heights), TIDE_KM10=23)


def extras(rain_at=NOW + 3 * HOUR, rain_end=NOW + 5 * HOUR, **changes):
    values = dict(SEA_T10=83, WAVE_CM=140, PRESS10=9987, PTREND10=-14, HUM=71, DEW10=45, AQI=28, RAIN_AT=rain_at, RAIN_END=rain_end)
    values.update(changes)
    return message(**values)


def clouds():
    grid = [(x * 7 + y * 11 + x * y) % 256 for y in range(14) for x in range(36)]
    return message(CLOUD_GRID='hex:' + bytes(grid).hex())


def holidays():
    entries = [(26, 12, 25, 'XMAS'), (26, 12, 28, 'BOXINGDY'), (27, 1, 1, 'NEW YR'), (27, 3, 26, 'GOOD FRI')]
    data = struct.pack('<IIB', 20261201, 20271130, len(entries)) + b''.join(struct.pack('<BBB8s', y, m, d, name.encode()) for y, m, d, name in entries)
    return message(HOLS='hex:' + data.hex())


def plugins():
    readings = [(200, 'BTC', '104,250'), (201, 'KP', '3'), (210, 'PLUG5', 'ELEVENCHARS')]
    return message(PLUGS='hex:' + b''.join(struct.pack('<B5s11sxx', i, label.encode(), text.encode()) for i, label, text in readings).hex())


def phone(level=62, minutes_left=1130):
    return message(PHONE_BAT=level, PHONE_LEFT=minutes_left)


def everything(now=NOW):
    """All the phone's data, as after a normal start."""
    return [place(), weather(now), tides(now), extras(now + 3 * HOUR, now + 5 * HOUR), clouds(), holidays(), plugins(), phone(),
            message(WORLD='hex:' + b''.join(OWN_CITIES).hex(), SECOND_OFF=0, SECOND_OFF2=60, SECOND_NEXT=1806195600),
            message(CASIO='hex:' + (bytes([0, 6]) + b''.join(MORE_CITIES[:3])).hex()),
            message(CASIO='hex:' + (bytes([3, 6]) + b''.join(MORE_CITIES[3:])).hex()),
            message(LAUNCH_NAMES='text:Torch|Music|Timer|#4Weather|Alarms|Long app name|||Last')]


def launch(*before):
    return list(before) + ['has_touch 1', 'start', 'advance 1', message(APP_QUIT=0)]


def start(*before):
    """Starts, and closes the compass that the app opens on (Back does nothing on the face)."""
    return launch(*before) + ['press back']


def show(view, name):
    """Opens a screen by a flick, takes a picture and closes it."""
    return [message(FLICK1=view), 'flick', 'shot ' + name, 'press back']


def views(is_app):
    return APP_VIEWS if is_app else FACE_VIEWS


# ---------------------------------------------------------------- the scripts
def empty_start(is_app):
    """Before the phone has answered: dashes everywhere, and the watch asks again more and more slowly."""
    script = launch() + ['shot opened', 'press back', 'shot face', 'advance 300', 'shot later']
    for view in views(is_app):
        script += show(view, 'view%d' % view)
    return script + [message(ROW1=5, ROW2=6, ROW3=7, ROW4=8), 'shot weeks', message(ROW1=9, ROW2=10, ROW3=3, ROW4=8), 'shot graph']


def all_views(is_app):
    script = start() + everything() + ['shot face']
    for view in views(is_app):
        script += show(view, 'view%d' % view)
    us = message(UNITS=1, CLOCK24=0, FEELS=1, DAY_FMT=1)
    for view in views(is_app):
        script += [us] + show(view, 'us%d' % view)
    for units in range(1, 5):
        script += [message(UNITS=0, CLOCK24=1, WIND_UNIT=units, PRESS_UNIT=units, TEMP_UNIT=units % 3, DAY_FMT=units, HEALTH_CHART=units % 2, MAP_PROJ=units % 2)]
        for view in (WEATHER, HEALTH, SKY, SUN, WORLD, TIDES):
            script += show(view, 'units%d-%d' % (units, view))
    return script


def views_around_the_world(is_app):
    """Northern summer, polar day and night, the date line, half-hour zones."""
    script = start() + everything()
    for number, (latitude, longitude, offset, days) in enumerate(((51.5, 0, 60, -170), (71, 25, 60, 0), (71, 25, 120, -180), (-17.8, 178, 720, 30),
                                                                (28, 85, 345, 100), (21, -158, -600, 200), (0, 0, 0, 90), (-85, 40, 0, 10), (84, -40, -180, 190))):
        now = NOW + days * DAY + number * 5 * HOUR
        script += ['time %d' % now, 'utc_offset %d' % offset, place(latitude, longitude, -30 + number * 9), weather(now), tides(now), extras(now + HOUR, now + 2 * HOUR), 'advance 660']
        script += ['shot face%d' % number]
        for view in (WORLD, SUN, WEATHER, TIDES, CALENDAR, SKY, SKY_MAP):
            script += show(view, 'place%d-view%d' % (number, view))
    return script


def rows(is_app):
    script = start() + everything()
    for clock24 in (1, 0):
        script += [message(CLOCK24=clock24, UNITS=1 - clock24, TIDE_GRAPH=clock24, SUN_MID=1 - clock24)]
        for row in range(15):
            script += [message(ROW1=row, ROW2=(row + 5) % 15, ROW3=(row + 9) % 15, ROW4=(row + 12) % 15), 'shot rows%d-%d' % (clock24, row)]
    for shown in range(14):
        script += [message(ROW1=8, ROW2=1, ROW3=3, ROW4=4, STATUS_X=shown, TIDE_HTS=shown % 2, SUN_MID=shown // 2 % 2), 'shot status%d' % shown]
    for left in range(4):
        script += [message(TLA=left, TLB=3 - left), 'shot topleft%d' % left]
    for position in range(6):
        script += [message(POS_MAP=position, POS_TIME=5 - position), 'shot order%da' % position,
                   message(POS_MAP=(position * 3 + 1) % 6, POS_TIME=(position * 2) % 6), 'shot order%db' % position]
    return script


def items(is_app):
    """Every item in a custom row, in the date row and in a pop-up."""
    script = start() + everything() + ['alarm %d' % (9 * HOUR + 1800), 'battery 80 0']
    ids = list(range(1, LAST_ITEM + 1)) + [PLUGIN_ITEM, PLUGIN_ITEM + 1, PLUGIN_ITEM + 10, PLUGIN_ITEM + 30]
    for clock24 in (1, 0):
        script += [message(CLOCK24=clock24, UNITS=1 - clock24, GREY_LBL=1 - clock24, ICON_STYLE=1 - clock24)]
        for first in range(0, len(ids), 4):
            group = (ids[first:first + 4] + [0] * 4)[:4]
            custom = bytes(group + [group[0], 0, group[1], 0] + [group[2], group[3], 0, 0] + [0, 0, 0, group[0]])
            script += [message(ROW1=11, ROW2=12, ROW3=13, ROW4=14, CUSTOM='hex:' + custom.hex()), 'shot row%d-%d' % (clock24, first)]
        for item in ids[:LAST_ITEM]:
            script += [message(DATE_L=100 + item, DATE_R=100 + (item * 7) % LAST_ITEM + 1), 'shot date%d-%d' % (clock24, item)]
    for piece in range(12):
        script += [message(DATE_L=piece, DATE_R=11 - piece), 'shot piece%d' % piece]
    return script


def map_items(is_app):
    script = start() + everything()
    ids = list(range(1, LAST_ITEM + 1)) + [PLUGIN_ITEM + 1]
    for big in range(4):
        for projection in range(2):
            for order in range(6):
                number = big * 12 + projection * 6 + order
                group = bytes(ids[(number * 5 + k * 3) % len(ids)] for k in range(8))
                script += [message(BIG_MAP=big, MAP_PROJ=projection, POP_ORDER=order, POP_STYLE=number % 3, POP_BOX=number // 3 % 3, POP_CORNER=number % 2,
                                   ICON_STYLE=number // 2 % 2, MAP_ITEMS='hex:' + group.hex(), BIG_STATUS=number // 4 % 2, TLA=number % 4), 'shot map%d-%d-%d' % (big, projection, order)]
    for first in range(0, len(ids), 8):
        group = bytes((ids[first:first + 8] + [0] * 8)[:8])
        for style in range(3):
            script += [message(BIG_MAP=2, MAP_PROJ=1, POP_ORDER=4, POP_STYLE=style, POP_BOX=style, MAP_ITEMS='hex:' + group.hex()), 'shot items%d-%d' % (first, style)]
    script += [message(BIG_MAP=0, POP_STYLE=0, POP_JOIN=1), 'shot joined', message(CORNERS='hex:01020304', OCEAN='hex:050607'), 'shot corners']
    return script


def map_settings_one_by_one(is_app):
    """Each setting has to redraw the map by itself."""
    script = start() + everything() + ['time %d' % (NOW + 270 * DAY), 'advance 60', message(MAP_ROUND=1, POP_STYLE=0), 'shot before']
    for change in ({'SEASONS': 0}, {'SNOW': 0}, {'POP_CORNER': 1}, {'MAP_ROUND': 0}, {'MAP_BORDER': 1}, {'RELIEF': 0}, {'NIGHT': 1}, {'TWILIGHT_LINE': 0}, {'CROSS': 0}):
        script += [message(**change), 'shot ' + next(iter(change)).lower()]
    return script


def places_past_the_map(is_app):
    """The flat map ends before the poles: an arrow at its edge says which way."""
    script = start() + everything() + [message(MAP_PROJ=0)]
    for latitude in (89, -89):
        script += [place(latitude, 0), 'shot latitude%d' % latitude]
    return script


def flat_map_with_antarctica(is_app):
    """The huge flat map goes on past 60 south: its ice, sea ice by month, and places down there."""
    script = start() + everything() + [message(MAP_PROJ=0, BIG_MAP=2, MAP_ITEMS='hex:' + '00' * 8)]
    for style in range(4):
        script += [message(MAP_STYLE=style, CLOUDS=style % 2, MAP_BORDER=style % 3), 'shot style%d' % style]
    for change in ({'MAP_STYLE': 2, 'CLOUDS': 0, 'SNOW': 0}, {'SEASONS': 0}, {'SNOW': 1}, {'SEASONS': 1}):
        script += [message(**change), 'shot ' + '-'.join('%s%d' % pair for pair in change.items()).lower()]
    script += show(WORLD, 'world')  # without Antarctica, and back
    for month in range(0, 12, 2):
        script += ['time %d' % (NOW + month * 30 * DAY), 'advance 60', 'shot month%d' % month]
    for latitude in (-59, -61, -78, -86, -88, 82):
        script += [place(latitude, 40), 'shot latitude%d' % latitude]
    return script


def map_looks(is_app):
    script = start() + everything()
    for style in range(4):
        for projection in range(2):
            number = style * 2 + projection
            script += [message(MAP_STYLE=style, MAP_PROJ=projection, MAP_BORDER=number % 3, MAP_ROUND=number // 2 % 2, POP_CORNER=number // 4, RELIEF=number % 3, SNOW=number % 2,
                               TWILIGHT_LINE=number % 3, NIGHT=number % 6, CLOUDS=number // 2 % 2, CLOUD_STYLE=number % 4, CROSS=number % 3), 'shot look%d' % number]
            script += show(WORLD, 'world%d' % number)
    script += [message(MAP_STYLE=2, MAP_PROJ=0)]
    for night in range(6):
        script += [message(NIGHT=night, CLOUDS=1, CLOUD_STYLE=night % 4, CROSS=night % 3), 'shot night%d' % night]
    for month in range(12):
        script += ['time %d' % (NOW + month * 30 * DAY), 'advance 60', message(MAP_PROJ=month % 2), 'shot month%d' % month]
    return script


def colours(is_app):
    script = start() + everything()
    for paper in range(10):
        script += [message(BOX_COL=paper % 8, BOX_INK=(paper * 3) % 8, FACE_COL=paper, FACE_INK=(paper * 5) % 8, GREY_LBL=paper % 2, ICON_STYLE=paper // 2 % 2, BIG_MAP=paper % 4), 'shot paper%d' % paper]
        script += [message(BOX_INK=0, FACE_INK=0), 'shot ink%d' % paper]
    script += [message(BOX_SUN=1, FACE_COL=1, BIG_MAP=0)]
    for hour in range(0, 24, 2):
        script += ['time %d' % (NOW + hour * HOUR), 'advance 60', 'shot sun%d' % hour]
    for view in (SMALL_COMPASS, WEEKS, SUN, WORLD):
        script += show(view, 'view%d' % view)
    return script


def wide_values(is_app):
    """The widest values each place can be given."""
    now = NOW + 11 * HOUR
    script = start('time %d' % now, 'utc_offset -210') + everything(now)
    script += ['steps 98765', 'sleep 40140 12000', 'heart 188', 'walk 78450 4321 42000', 'still 119', 'alarm 50000', 'battery 100 1',
               weather(now, temperature=-385, feels=-498, uv=13, wind=188, rain=100, sky=8, first_hour=-70, step=3), tides(now, high=1245, low=-105),
               extras(now + 11 * HOUR, now + 20 * HOUR, SEA_T10=-18, WAVE_CM=1280, PRESS10=10487, PTREND10=55, HUM=100, DEW10=-402, AQI=486),
               message(ELEV=8848, ELEV_GAIN=12345, CD_DATE=20271231, CD_NAME='text:HOLIDAY'), phone(228, 29000)]
    ids = list(range(1, LAST_ITEM + 1)) + [PLUGIN_ITEM + 10]
    for units in (0, 1):
        script += [message(UNITS=units, CLOCK24=1 - units, DAY_FMT=0, DATE_L=8, DATE_R=9)]
        for view in views(is_app):
            script += show(view, 'view%d-%d' % (units, view))
        script += [message(ROW1=1, ROW2=2, ROW3=3, ROW4=4, TIDE_HTS=1), 'shot rows%da' % units, message(ROW1=8, ROW2=9, ROW3=10, ROW4=4, TIDE_HTS=0), 'shot rows%db' % units]
        for first in range(0, len(ids), 4):
            group = (ids[first:first + 4] + [0] * 4)[:4]
            script += [message(ROW4=11, CUSTOM='hex:' + bytes(group * 4).hex(), BIG_MAP=first // 4 % 4, MAP_ITEMS='hex:' + bytes((ids * 2)[first:first + 8]).hex(), POP_STYLE=first // 4 % 3), 'shot items%d-%d' % (units, first)]
    return script


def health_states(is_app):
    script = start() + everything()
    for number, (steps, sleep, deep, heart) in enumerate(((0, 0, 0, 0), (4000, 14400, 3600, 48), (8000, 28800, 9000, 120), (25000, 39000, 15000, 205))):
        script += ['steps %d' % steps, 'sleep %d %d' % (sleep, deep), 'heart %d' % heart, message(HEALTH_CHART=number % 2, STEP_GOAL=8000 + number * 1000, SLEEP_GOAL=480 - number * 30), 'shot face%d' % number]
        script += show(HEALTH, 'view%d' % number)
    return script + ['advance %d' % (15 * HOUR), 'shot tomorrow'] + show(HEALTH, 'tomorrow-view')


def old_data(is_app):
    """Data that has gone stale: hours without the phone, then days."""
    script = start() + everything() + ['connected 0', 'advance 5', 'shot lost', 'advance 20', 'connected 1', 'advance 2', 'connected 0', 'advance 3', 'connected 1', 'advance 30']
    script += ['connected 0', message(ROW1=8, ROW2=9, ROW3=3, ROW4=4, CUSTOM='hex:' + bytes([IT for IT in range(38, 46)] * 2).hex())]
    for hours in (1, 2, 4, 7, 20, 60, 200):
        script += ['advance %d' % (hours * HOUR), 'shot after%d' % hours, message(ROW2=11, ROW3=12), 'shot items%d' % hours, message(ROW2=9, ROW3=3)]
        for view in (WEATHER, TIDES, SUN, SKY):
            script += show(view, 'view%d-%d' % (hours, view))
    return script + [message(TIDE_STALE=1), 'shot stale-tide', message(TIDE_STALE=2), 'shot no-sea'] + show(TIDES, 'no-sea-view') + [message(PHONE_BAT=-1, PHONE_LEFT=-1, ELEV=-32768), 'shot unknown']


def weather_kinds(is_app):
    """Every kind of weather by day and night, in 3D and flat, and rain now, soon, stopping and none."""
    script = start() + everything() + [message(ROW4=11, CUSTOM='hex:' + bytes([41, 9, 48, 7] * 4).hex(), ELEV=100)]
    for hour in (0, 14):
        now = NOW + hour * HOUR
        script += ['time %d' % now, 'advance 60']
        for kind in range(-1, 9):
            script += [message(WX_TIME=now, WX_COND=kind, ICON_STYLE=(kind + hour // 14) % 2), 'shot sky%d-%d' % (hour, kind)] + show(WEATHER, 'view%d-%d' % (hour, kind))
        for rain_at, rain_end in ((now - HOUR, now + 2 * HOUR), (now - HOUR, 0), (0, 0), (now + 600, 0)):
            script += [extras(rain_at, rain_end), 'steps %d' % (12000 + hour * 100), 'alarm %d' % (30 * HOUR), 'shot rain%d-%d-%d' % (hour, rain_at > 0, rain_end > 0)]
    script += [message(CLOCK24=0), 'shot alarm-12h', message(TIDE_CM='hex:', TIDE_KM10=457), 'shot no-heights'] + show(TIDES, 'far-tides')
    return script + [message(TIDE_GRAPH=0, UNITS=1), 'shot wave-icons'] + show(TIDES, 'far-tides-us')


def battery(is_app):
    """The estimate of the time left, over a week of use and a charge."""
    script = start() + [message(ROW1=8)]
    for level in list(range(100, 0, -10)) + [5, 1]:
        script += ['battery %d 0' % level, 'shot level%d' % level, 'advance %d' % (15 * HOUR), 'shot later%d' % level]
    script += ['battery 40 1', 'shot charging', 'advance 7200', 'battery 100 1', 'shot full', 'battery 100 0', 'shot unplugged', 'advance %d' % (30 * HOUR), 'battery 70 0', 'shot estimate']
    return script


def world_time(is_app):
    script = start() + everything() + [message(FLICK1=WORLD, G_UP=WORLD), 'swipe 100 180 100 40', 'shot open']
    if is_app:
        for step in range(40):
            script += ['press %s' % ('up' if step < 34 else 'down'), 'shot step%d' % step]
        script += ['press select', 'shot utc', 'press down', 'shot after-utc', 'press select', 'press select', 'shot utc-again', 'press back']
    for zone in range(4):
        script += [message(WZONE=zone, MAP_PROJ=zone % 2, WROW1=[20, 21, 22, 23][zone], WROW2=[23, 1, 2, 21][zone], WROW3=[8, 22, 4, 0][zone])]
        script += show(WORLD, 'zone%da' % zone) + ['flick', 'press up', 'press up', 'press up', 'shot zone%db' % zone, 'press back']
    return script + ['time 1806195000', 'advance 1200', 'flick', 'shot after-change']


def touch_and_views(is_app):
    """What taps, swipes, flicks and buttons open, and how screens close."""
    script = start() + everything() + [message(VIEW_SECS=5), 'shot face']
    for x, y, name in ((120, 40, 'map'), (100, 120, 'time'), (20, 72, 'row1'), (100, 185, 'row2'), (100, 200, 'row3'), (100, 220, 'row4'), (10, 20, 'topleft')):
        script += ['tap %d %d' % (x, y), 'shot tap-' + name, 'tap 100 114', 'shot after-' + name, 'advance 16']
    script += [message(VIEW_SECS=60)]
    for x0, y0, x1, y1, name in ((100, 180, 100, 60, 'up'), (100, 60, 100, 180, 'down'), (180, 100, 40, 100, 'left'), (40, 100, 180, 100, 'right')):
        script += ['swipe %d %d %d %d' % (x0, y0, x1, y1), 'shot swipe-' + name, 'swipe 40 100 180 100', 'shot back-' + name]
    for number in range(14):
        script += ['swipe 180 100 40 100', 'shot next%d' % number]
    for number in range(14):
        script += ['swipe 40 100 180 100', 'shot previous%d' % number]
    script += [message(FLICK1=NEXT, VIEW_SECS=10)] + [line for number in range(13) for line in ('flick', 'shot flick%d' % number)]
    script += ['advance 9', 'shot still-open', 'advance 3', 'shot closed', message(VIEW_LIGHT=0), 'flick', 'advance 12', 'shot dark']
    script += [message(FLICK1=WEEKS), 'flick', 'shot weeks', 'advance 5', 'flick', 'shot weeks-closed', 'flick', 'advance 30', 'shot weeks-timeout']
    return script + [message(TAP_ROWS=0, G_TAPMAP=0, G_TAPTIME=0, G_UP=0, G_DOWN=0, G_LEFT=0, G_RIGHT=0, FLICK1=0), 'tap 100 185', 'shot nothing']


def taps_on_rows(is_app):
    """A tap opens the screen of what's drawn there, which isn't always the row that was picked for the place."""
    script = start() + everything() + [message(VIEW_SECS=5, ROW1=3, ROW2=2, ROW3=4, ROW4=8, FLICK1=WEEKS)]
    for y in (185, 202, 219):
        script += ['flick', 'shot weeks', 'tap 100 %d' % y, 'shot week-tap%d' % y, 'advance 40']
    script += [message(ROW2=10, ROW3=3), 'shot tall-graph', 'tap 100 185', 'shot graph-top', 'advance 16', 'tap 100 202', 'shot graph-bottom', 'advance 16']
    return script + [message(ROW1=10, POS_TIME=5), 'shot tall-first', 'flick', 'shot tall-with-weeks']


def compass(is_app):
    script = start() + everything() + [message(FLICK1=SMALL_COMPASS, COMPASS_SECS=10), 'flick', 'shot no-reading']
    for heading in range(0, 360, 30):
        script += ['compass %d 2' % heading, 'advance 2', 'shot small%d' % heading, 'flick' if heading % 90 == 60 else 'advance 1', 'flick' if heading % 90 == 60 else 'advance 0']
    script += ['compass 10 1', 'advance 1', 'shot calibrating', 'tap 20 20', 'shot tapped', 'press back', 'flick', 'compass 10 0', 'shot invalid', 'advance 20', 'shot closed']
    script += [message(FLICK1=COMPASS), 'flick', 'shot big-no-reading']
    for heading in range(5, 360, 40):
        script += ['compass %d 2' % heading, 'advance 3', 'shot big%d' % heading]
    script += ['compass 200 1', 'advance 2', 'shot big-calibrating', 'compass 200 0', 'advance 3', 'shot guide', 'tilt 500 0 -800 1', 'advance 1', 'shot guide-tilt', 'tilt 0 -500 -800 1', 'advance 1', 'tilt -500 -300 -700 1', 'advance 1', 'shot guide-more']
    for x, y in ((400, 400), (400, -400), (-400, 400), (-400, -400), (-600, 0), (0, 600), (600, 200), (200, 600), (-200, 600), (-600, 200), (-600, -200), (-200, -600), (200, -600), (600, -200)):
        script += ['tilt %d %d -700 1' % (x, y), 'advance 1']
    script += ['shot guide-done', 'compass 201 2', 'advance 5', 'shot guide-gone', 'tap 100 114', 'shot guide-asked', 'tap 100 114', 'shot guide-off', 'compass 203 2', 'advance 1', 'compass 202 2', 'advance 1', 'shot steady', 'press back', 'shot face']
    return script


def sky_map(is_app):
    script = start() + everything() + [message(FLICK1=SKY_MAP), 'flick', 'shot no-compass']
    for name, tilt in (('flat', '0 0 -1000 8'), ('ahead', '0 -950 -100 8'), ('over', '0 0 1000 8')):
        script += ['tilt ' + tilt, 'advance 1']
        for heading in (0, 100, 215, 300):
            script += ['compass %d 2' % heading, 'advance 3', 'shot %s%d' % (name, heading)]
    script += ['press back', 'time %d' % (NOW + 14 * HOUR), 'advance 60', 'tilt 0 0 -1000 8', 'flick']
    for name, tilt in (('flat', '0 0 -1000 8'), ('ahead', '0 -950 -100 8'), ('over', '0 0 1000 8')):
        script += ['tilt ' + tilt, 'advance 1']
        for heading in (0, 100, 215, 300):
            script += ['compass %d 2' % heading, 'advance 3', 'shot night-%s%d' % (name, heading)]
    return script + ['tap 100 100', 'shot sky', 'tap 100 100', 'shot sky-map', place(60, 20), 'shot north', 'press back']


def chimes(is_app):
    """Buzzes and tunes: each setting over an hour, quiet time, and the reminder to move."""
    script = start('time %d' % (NOW + 60)) + [message(HOUR_BUZZ=0)]
    for kind in range(5):
        script += [message(HOUR_BUZZ=kind, CHIME_TUNE=kind, CHIME_VOL=20 + 10 * kind, BUZZ_LEN=kind % 3, BUZZ_SPEED=(kind + 1) % 3), 'advance 3660']
    script += [message(HOUR_BUZZ=4, CHIME_TUNE=2), 'quiet 1', 'advance 7200', 'quiet 0', message(HOUR_BUZZ=0, CHIME_TUNE=0, FLICK1=FEEL), 'flick', 'advance 420', 'flick', message(BUZZ_LEN=2, BUZZ_SPEED=2), 'flick']
    for kind in range(1, 6):
        script += [message(MOVE_BUZZ=kind), 'still 10', 'advance 120', 'still %d' % (kind * 25 + 10), 'advance 3700', 'asleep 1', 'advance 3700', 'asleep 0']
    return script + [message(MOVE_BUZZ=1, VIBE_BT=0), 'quiet 1', 'still 100', 'advance 2400', 'connected 0', 'advance 30', message(VIBE_BT=1), 'connected 1', 'advance 30', 'quiet 0', 'connected 0', 'advance 30']


def clocks(is_app):
    """The stopwatch and the timer (app only)."""
    script = start() + everything() + [message(FLICK1=STOPWATCH, APP_QUIT=0, VIEW_SECS=120), 'flick', 'shot zero', 'press select', 'advance 12.3', 'shot running', 'press select', 'shot paused']
    script += ['advance 5', 'press select', 'advance 4000', 'shot over-an-hour', 'press up', 'shot up', 'press down', 'shot down', 'press select', 'press down', 'shot reset']
    for x in (30, 100, 170):
        for y in (60, 120, 190, 215):
            script += ['tap %d %d' % (x, y), 'advance 1.5', 'shot tap%d-%d' % (x, y)]
    script += ['press back', message(FLICK1=TIMER), 'flick', 'shot timer', 'press up', 'shot timer-up', 'press down', 'press down', 'shot timer-down', 'press select', 'advance 2', 'shot timer-runs', 'press select', 'shot timer-paused']
    for x in (20, 60, 100, 140, 180):
        for y in (60, 100, 130, 170, 200, 218):
            script += ['tap %d %d' % (x, y), 'advance 0.5', 'shot timer%d-%d' % (x, y)]
    script += ['press up'] * 30 + ['shot timer-more', 'press select', 'advance 5', 'shot timer-long', 'press back', 'shot timer-behind']
    script += ['flick', 'advance 90000', 'shot timer-done', message(FLICK1=STOPWATCH), 'flick']
    for lap in range(8):
        script += ['tap 50 200', 'advance %d' % (lap * 700 + 5), 'tap 150 200', 'advance 3', 'shot lap%d' % lap, 'tap 150 200', 'advance 2', 'tap 50 200', 'shot stopped%d' % lap]
    return script + ['tap 150 200', 'shot cleared', message(CLOCK24=0), 'shot stopwatch-12h']


def timer_wakeup(is_app):
    script = start() + [message(FLICK1=TIMER), 'flick', 'tap 50 200', 'press select', 'press select', 'advance 2', 'press back', 'press down']
    return script + ['advance 3600', 'wakeup', 'shot woken']


def timer_after_restart(is_app):
    """The app is closed while the timer runs; the wakeup opens it again."""
    return start() + [message(FLICK1=TIMER, APP_QUIT=30), 'flick', 'tap 50 200', 'advance 40']


def closing_time(is_app):
    """The face closes a view after VIEW_SECS. In the app APP_QUIT decides, and a view stays until the app closes."""
    script = start() + everything() + [message(VIEW_SECS=5, APP_QUIT=20, FLICK1=SUN), 'flick', 'advance 6', 'shot view-time-over', 'advance 13', 'shot nearly']
    return script + (['advance 2'] if is_app else ['flick', 'shot opened-again'])


def seconds(is_app):
    """The ticks each second must only run while the seconds can be seen."""
    script = start() + everything() + [message(FLICK1=0, APP_QUIT=0), 'flick', message(SECONDS=1), 'advance 5']
    script += ['flick', 'advance 7', 'flick', 'advance 7', 'shot flicked', 'advance 2', 'backlight 1', 'advance 70', 'flick', 'backlight 0', 'advance 9', 'shot dark']
    script += [message(FLICK1=SUN), 'flick', 'shot view-opened', 'backlight 1', 'advance 3', 'flick', 'shot view-closed', 'backlight 0', 'advance 9']
    # a chime on the hour, once, whether the watch ticks by the second or the minute
    script += [message(SECONDS=2, HOUR_BUZZ=1), 'advance 7300', 'flick', 'advance 3', 'flick', message(SECONDS=0), 'advance 3600', 'flick', 'flick']
    return script


def ampm(is_app):
    script = start() + everything() + [message(CLOCK24=0, AMPM_RIGHT=1), 'shot narrow', 'time %d' % (NOW + 3 * HOUR), 'advance 60', 'shot wide', message(CLOCK24=1), 'shot 24-hour']
    script += [message(CLOCK24=0, TIME_SIZE=1, SECONDS=2)]   # the time must not move at 10:00 or at noon
    for hour in (-1, 0, 1, 2):
        script += ['time %d' % (NOW + hour * HOUR + 60), 'advance 60', 'shot steady%d' % hour]
    return script + [message(CLOCK24=0)] + show(WORLD, 'world')


def time_sizes(is_app):
    """Every size of the time with every size of the seconds, on both clocks, and what the extra row does to the rest."""
    script = start() + everything()
    for hour in (3, 12):   # 12:58 and 21:58
        script += ['time %d' % (NOW + hour * HOUR + 3)]
        for clock24 in (0, 1):
            for size in range(3):
                for shown in range(3):   # none, and the two sizes
                    script += [message(CLOCK24=clock24, TIME_SIZE=size, SECONDS=2 if shown else 0, SECONDS_SIZE=max(shown - 1, 0), AMPM_RIGHT=1 - hour % 2, ROW5=8),
                               'shot size%d-%d-%d-%d' % (hour, clock24, size, shown)]
    script += [message(TIME_SIZE=1, SECONDS=0, ROW5=6)]
    for size in range(4):
        script += [message(BIG_MAP=size, MAP_PROJ=1), 'shot map%d' % size]
    for position in range(7):
        script += [message(POS_MAP=position, POS_TIME=6 - position, BIG_MAP=0), 'shot order%d' % position]
    return script + [message(BOX_COL=7, BOX_INK=4, POS_MAP=0, POS_TIME=2), 'swipe 100 200 100 100', 'shot weeks', 'tap 100 200', 'shot tapped']


def seconds_drawn_alone(is_app):
    """Each second only the digits of the seconds are drawn. That must give the same picture as drawing it all, whichever
    digits were there before. run.py compares each picture aloneN with allN."""
    script = start() + everything() + [message(BOX_COL=3, BOX_INK=5, APP_QUIT=0, SECONDS=2, ROW2=0)]
    for size in range(3):
        for seconds_size in range(2):
            script += [message(TIME_SIZE=size, SECONDS_SIZE=seconds_size), 'shot start%d%d' % (size, seconds_size)]
            for second in range(11):
                name = '%d%d-%d' % (size, seconds_size, second)
                script += ['advance 1', 'shot alone' + name, message(SECONDS=2), 'shot all' + name]
    return script


def app_grid(is_app):
    script = start() + everything() + [message(FLICK1=APPS, APP_QUIT=20), 'flick', 'shot grid']
    for x, y in ((30, 30), (100, 30), (170, 100), (100, 190)):
        script += ['tap %d %d' % (x, y), 'advance 1', 'shot after%d-%d' % (x, y)]
    script += ['tap 30 100', 'shot own-screen', 'press back', 'flick']
    return script + [message(CFG_OPEN=1), 'advance 100', 'shot settings-open', message(CFG_OPEN=0), 'advance 25']


def odd_messages(is_app):
    """Damaged or out-of-range messages must be refused, not drawn."""
    keys = 'ROW1 ROW2 MAP_STYLE MAP_PROJ BIG_MAP FLICK1 G_UP DATE_L DATE_R BOX_COL FACE_COL STEP_GOAL SLEEP_GOAL VIEW_SECS NIGHT WZONE WROW1 POS_MAP POS_TIME STATUS_X TLA CROSS MOVE_BUZZ CHIME_VOL'.split()
    script = start() + everything()
    for value in (-1, 99, 255, 70000):
        script += [message(**{key: value for key in keys}), 'shot value%d' % value]
    script += [message(RESET=1), 'shot reset', message(LAT=99999999, LON=0), message(TIDE_TIMES='hex:0102'), message(WX_HOURLY='hex:01020304ff'), 'shot short',
               message(CUSTOM='hex:01'), message(CUSTOM='hex:' + 'fe' * 16), message(MAP_ITEMS='hex:' + '96' * 8), message(HOLS='hex:00'), message(PLUGS='hex:c8'), 'shot ignored',
               message(WORLD='hex:' + 'ff' * 56, CASIO='hex:0063' + 'ff' * 28), 'shot cities'] + show(WORLD, 'world')
    return script + [message(WX_TIME=NOW, WX_TEMP=9999, WX_UV=99, WX_WIND=9999, WX_WDIR=999, WX_RAIN=500, WX_COND=77), 'shot weather', message(RESET='1', UNITS='text:1'), 'shot text-number']


def saved_state(is_app):
    """Run twice with the same storage: the second start must show everything from the first."""
    return start() + everything() + [message(ROW1=8, ROW2=9, ROW3=11, ROW4=3, MAP_PROJ=1, BOX_COL=3, CD_DATE=20270101, CD_NAME='text:TRIP', BIG_MAP=1, MAP_ITEMS='hex:' + bytes([5, 6, 7, 47, 48, 200, 38, 39]).hex()), 'battery 70 0', 'shot saved']


def reopened(is_app):
    script = launch('time %d' % (NOW + 1800), 'woken %d' % is_app) + ['shot again', 'press back', 'shot face']
    for view in views(is_app):
        script += show(view, 'view%d' % view)
    return script


def older_settings(is_app):
    """Settings saved by an older version are shorter: what it didn't have gets its default, and the rest stays."""
    return ['cut_settings 100 1'] + launch('time %d' % (NOW + 60)) + ['shot face']


def oldest_settings(is_app):
    return ['cut_settings 56 0'] + launch('time %d' % (NOW + 60)) + ['shot face']


def reopened_timer_running(is_app):
    return launch('time %d' % (NOW + 100)) + ['press back', 'flick', 'shot running', 'advance 400', 'shot done']


def reopened_after_timer(is_app):
    return launch('time %d' % (NOW + 900)) + ['press back', 'flick', 'shot done']


SCENARIOS = [empty_start, all_views, views_around_the_world, rows, items, map_items, map_settings_one_by_one, places_past_the_map, flat_map_with_antarctica, map_looks, colours, wide_values, health_states, old_data, weather_kinds, battery,
             world_time, touch_and_views, taps_on_rows, compass, sky_map, chimes, clocks, timer_wakeup, closing_time, seconds, seconds_drawn_alone, time_sizes, ampm, app_grid, odd_messages]
# pairs that share the watch's storage: the first leaves something behind for the second
RESTARTS = [(saved_state, reopened), (saved_state, older_settings), (saved_state, oldest_settings), (timer_after_restart, reopened),
            (timer_after_restart, reopened_timer_running), (timer_after_restart, reopened_after_timer)]
