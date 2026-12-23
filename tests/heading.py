#!/usr/bin/env python3
"""Checks the steadied compass heading, and that an old phone battery reading goes away. Takes the code
straight from src/c/main.c and compiles it for this computer. Needs a C compiler: python3 tests/heading.py"""
import ctypes, os, subprocess, tempfile

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
src = open(os.path.join(ROOT, 'src/c/main.c'), encoding='utf8').read()

def cut(start, end):
    a = src.index(start)
    return src[a:src.index(end, a)]

code = '''
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#define TRIG_MAX_ANGLE 0x10000
typedef struct { int32_t magnetic_heading; int compass_status; } CompassHeadingData;
typedef struct AppTimer AppTimer;
enum { A_NONE, A_BIGCOMPASS, A_SKYMAP };
static CompassHeadingData s_heading;
static bool s_have_heading, s_compass_on = true;
static int s_head_x10 = -1, s_view, s_canvas, draws;
static void (*due)(void *);
static AppTimer *app_timer_register(uint32_t ms, void (*f)(void *), void *c) { due = f; return (AppTimer *)&due; }
static void app_timer_cancel(AppTimer *t) { due = 0; }
static void layer_mark_dirty(int l) { draws++; }
''' + cut('#define TURNS(a)', 'static void compass_off(') + '''
void turn(int x10) { CompassHeadingData h = {(3600 - x10) % 3600 * TRIG_MAX_ANGLE / 3600, 2}; compass_handler(h); }
int run(void) { int n = 0; while (due && n < 100) { void (*f)(void *) = due; due = 0; f(0); n++; } return n; }
int shown(void) { return s_head_x10; }
int drawn(void) { int n = draws; draws = 0; return n; }
void on(int v) { s_compass_on = v; }
'''
with tempfile.TemporaryDirectory() as d:
    open(d + '/h.c', 'w').write(code)
    subprocess.run(['cc', '-shared', '-fPIC', '-o', d + '/h.so', d + '/h.c'], check=True)
    c = ctypes.CDLL(d + '/h.so')

def off(a, b): return abs((a - b + 1800) % 3600 - 1800)

def check(ok, what):
    if not ok: raise SystemExit('FAIL ' + what)

for start in range(0, 3600, 75):
    for by in range(-1790, 1791, 35):
        c.turn(start); c.run(); c.drawn()
        before, to = c.shown(), (start + by) % 3600
        c.turn(to)   # one reading, then the watch is still and the system sends no more
        steps = c.run()
        check(off(c.shown(), to) <= 31, 'a turn from %d to %d tenths stopped at %d' % (start, to, c.shown()))
        check(steps < 10, 'the timer kept running')
        if off(before, to) < 28: check(c.drawn() == 0, 'a change under 3 degrees was drawn')
c.turn(0); c.run(); c.turn(150); c.on(0)
check(c.run() == 1, 'the timer went on after the compass closed')

line = next(l for l in cut('static void tick(', '\n}').split('\n') if 's_phone_pct' in l)
code = '''
#include <stdbool.h>
#include <time.h>
static bool s_bt, s_phone_chg; static int s_phone_pct, s_phone_left; static time_t s_bt_lost, now;
#define time(x) now
int left(int bt, int away) { s_bt = bt; s_phone_pct = 80; now = 1800000000; s_bt_lost = now - away;
''' + line + '\n  return s_phone_pct; }\n'
with tempfile.TemporaryDirectory() as d:
    open(d + '/p.c', 'w').write(code)
    subprocess.run(['cc', '-shared', '-fPIC', '-o', d + '/p.so', d + '/p.c'], check=True)
    p = ctypes.CDLL(d + '/p.so')
check(p.left(0, 3599) == 80 and p.left(0, 3600) == -1 and p.left(1, 9999) == 80, 'phone battery after an hour away')
print('ok  heading, phone battery')
