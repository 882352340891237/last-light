#!/usr/bin/env python3
"""Tap, hold and swipe on the emulated Pebble Time 2 (emery), with no person and no window needed.

pebble-tool has no touch command, but the SDK's QEMU does emulate the touch screen, and it takes
the pointer from QEMU's VNC server. This is a very small VNC client that only sends the pointer.
Start the emulator with --vnc first (every pebble command in the session needs --vnc too, or
pebble-tool restarts the emulator without it):

  pebble install --emulator emery --vnc
  python3 tools/emu_touch.py tap 100 114
  python3 tools/emu_touch.py doubletap 100 114
  python3 tools/emu_touch.py hold 100 114 --ms 900
  python3 tools/emu_touch.py swipe left            (or right, up, down: across the middle)
  python3 tools/emu_touch.py swipe 100 200 100 40  (from x y to x y)
  python3 tools/emu_touch.py drag 100 180 100 60 --hold 700   (hold still, then slide)

Coordinates are watch pixels, 0 0 at the top left. Standard library only.
"""
import argparse
import socket
import struct
import time


class Pointer:
    """A VNC (RFB 3.8) connection that only sends pointer events."""

    def __init__(self, host, port, size):
        self.size = size
        self.connection = socket.create_connection((host, port), timeout=5)
        self.connection.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
        self._read(12)                                  # server version
        self.connection.sendall(b"RFB 003.008\n")
        types = self._read(self._read(1)[0])
        if 1 not in types:
            raise SystemExit("The VNC server wants a password; expected none.")
        self.connection.sendall(b"\x01")                         # security type: none
        if struct.unpack(">I", self._read(4))[0]:
            raise SystemExit("The VNC server refused the connection.")
        self.connection.sendall(b"\x01")                         # shared, so a viewer can stay open
        self.width, self.height = struct.unpack(">HH", self._read(4))
        self._read(16)                                  # pixel format, not used
        self._read(struct.unpack(">I", self._read(4))[0])  # name
        # QEMU only switches this connection to absolute positions once it gets an encodings list.
        # Without it every touch lands on 0,0.
        self.connection.sendall(struct.pack(">BxHi", 2, 1, 0))

    def _read(self, count):
        data = b""
        while len(data) < count:
            part = self.connection.recv(count - len(data))
            if not part:
                raise SystemExit("The VNC server closed the connection.")
            data += part
        return data

    def send(self, down, x, y):
        # VNC's picture is wider than the watch's (rounded up to a multiple of 16: 208 for 200), and
        # QEMU rounds down, so scale and aim at the far edge of the pixel.
        def scale(place, watch, picture):
            return min((min(max(int(place), 0), watch - 1) + 1) * picture // watch, picture - 1)
        x, y = scale(x, self.size[0], self.width), scale(y, self.size[1], self.height)
        self.connection.sendall(struct.pack(">BBHH", 5, 1 if down else 0, x, y))

    def press(self, x, y, ms):
        self.send(False, x, y)
        self.send(True, x, y)
        time.sleep(ms / 1000)
        self.send(False, x, y)

    def slide(self, x0, y0, x1, y1, ms, hold):
        self.send(False, x0, y0)
        self.send(True, x0, y0)
        time.sleep(hold / 1000)
        steps = max(2, int(ms / 20))
        for i in range(1, steps + 1):
            time.sleep(ms / steps / 1000)
            self.send(True, x0 + (x1 - x0) * i / steps, y0 + (y1 - y0) * i / steps)
        self.send(False, x1, y1)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("action", choices=["tap", "doubletap", "hold", "swipe", "drag"])
    parser.add_argument("args", nargs="*", help="x y, or x0 y0 x1 y1, or left/right/up/down for swipe")
    parser.add_argument("--ms", type=int, help="how long the press or slide takes")
    parser.add_argument("--hold", type=int, default=0, help="swipe/drag: keep still this long before sliding (ms)")
    parser.add_argument("--host", default="localhost")
    parser.add_argument("--port", type=int, default=5901, help="VNC port (pebble --vnc uses 5901)")
    parser.add_argument("--size", default="200x228", help="watch screen in pixels (default 200x228, emery)")
    options = parser.parse_args()
    width, height = (int(number) for number in options.size.split("x"))

    try:
        pointer = Pointer(options.host, options.port, (width, height))
    except OSError as error:
        raise SystemExit(f"No emulator on VNC port {options.port} ({error}). Start it with: "
                         "pebble install --emulator emery --vnc")
    is_slide = options.action in ("swipe", "drag")
    left, right, across = width * .2, width * .8, width / 2
    top, bottom, down = height * .2, height * .8, height / 2
    named = {"left": (right, down, left, down), "right": (left, down, right, down),
             "up": (across, bottom, across, top), "down": (across, top, across, bottom)}
    if is_slide and len(options.args) == 1 and options.args[0] in named:
        places = named[options.args[0]]
    else:
        try:
            places = [int(number) for number in options.args]
        except ValueError:
            parser.error("positions must be whole numbers")
        if len(places) != (4 if is_slide else 2):
            parser.error("give x0 y0 x1 y1, or left/right/up/down" if is_slide else "give x y")

    if is_slide:
        pointer.slide(*places, options.ms or 200, options.hold)
    else:
        ms = options.ms or (800 if options.action == "hold" else 60)
        pointer.press(*places, ms)
        if options.action == "doubletap":
            time.sleep(0.12)
            pointer.press(*places, ms)
    time.sleep(0.1)      # let QEMU read the last event before the connection closes


if __name__ == "__main__":
    main()
