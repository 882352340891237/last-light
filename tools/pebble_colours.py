"""Pebble's 64 colours. A colour is a number from 0 to 63, 0bRRGGBB; in a file the top two bits say that it's opaque."""
import json
import os

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OPAQUE = 0b11000000
BLACK = 0

with open(os.path.join(ROOT, 'tools', 'displut.json'), encoding='utf8') as lookup_file:
    DISPLAYED = json.load(lookup_file)   # how each colour looks on the real screen, as (red, green, blue)


def nearest(rgb):
    """The colour that looks most like rgb on the watch."""
    return min(range(64), key=lambda colour: sum((a - b) ** 2 for a, b in zip(DISPLAYED[colour], rgb)))


def displayed(rgb):
    return tuple(DISPLAYED[nearest(rgb)])
