#!/usr/bin/env python3
"""Checks the watch's unit conversions against exact arithmetic. Takes the functions straight from
src/c/main.c and compiles them for this computer. Needs a C compiler: python3 tests/units.py"""
import ctypes, os, re, subprocess, tempfile
from fractions import Fraction as F
from math import floor

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
src = open(os.path.join(ROOT, 'src/c/main.c'), encoding='utf8').read()
code = 'static struct { int units, wind_unit; } s_set;\nvoid set(int u, int w) { s_set.units = u; s_set.wind_unit = w; }\n'
for name in ('rdiv10', 'tdeg', 'cdeg', 'wind_u', 'wspd'):
    code += re.search(r'^static int %s\(.*$' % name, src, re.M).group(0).replace('static ', '', 1) + '\n'
with tempfile.TemporaryDirectory() as d:
    open(d + '/u.c', 'w').write(code)
    subprocess.run(['cc', '-shared', '-fPIC', '-o', d + '/u.so', d + '/u.c'], check=True)
    c = ctypes.CDLL(d + '/u.so')

def near(v):   # nearest whole number, halves away from zero
    return floor(v + F(1, 2)) if v >= 0 else -floor(-v + F(1, 2))

def check(what, got, want):
    if got != want: raise SystemExit('FAIL %s: %d, should be %d' % (what, got, want))

c.set(0, 0)
for t in range(-600, 600): check('%d tenths C' % t, c.tdeg(t), near(F(t, 10)))
for f in range(-60, 141):   # a whole degree F must survive the trip through C, both ways it is sent
    c.set(1, 0)
    exact = F(f - 32) * 5 / 9
    check('%d F now' % f, c.tdeg(near(exact * 10)), f)
    if abs(exact) < 63: check('%d F hourly' % f, c.cdeg(near(exact * 2)), f)
for unit, metres in ((1, F(1000)), (2, F(1609344, 1000)), (3, F(1852)), (4, F(3600))):
    c.set(0, unit)
    for k in range(0, 301):
        check('%d km/h in unit %d' % (k, unit), c.wspd(k), near(k * 1000 / metres))
print('ok  units')
