#!/usr/bin/env python3
"""Drive the display engine's serial commands on a bring-up build, and take screenshots of the real device.

Halo (components/halo) accepts line commands on the console: `help` lists them, `tap X Y`, `press X Y MS`,
`swipe up|down|left|right [edge]` and `back` work the touch screen without a finger, `shot` sends the frame as the
panel would show it, `sys` prints tasks and heap. They are only accepted by a build made with
CONFIG_TAPTALK_ENABLE_HID=n, where the console stays on the USB-Serial-JTAG port; the shipping build takes no input.

  tools/halo.py shot out.png                 one screenshot
  tools/halo.py do "tap 184 224" "shot a.png" "back"   several steps in order (wait S = pause S seconds)
  tools/halo.py log 10                       print the console for 10 seconds
  tools/halo.py demo on|off|status           demo mode (main/ui/ui_debug.h): what the screen does goes nowhere
  tools/halo.py -p /dev/cu.usbmodem101 ...   pick the port (default: the first /dev/cu.usbmodem*)

A tap or press is a real one: on the talk button it records, transcribes and types into the paired computer, in
Settings it changes stored settings. On a board that is someone's real device, `demo on` first: the screens then
play as usual and nothing leaves them (`demo off` to end it). tools/video/ records videos that way.

Needs pyserial, and Pillow for `shot`:  python3 -m pip install pyserial pillow
"""
import glob
import sys
import time

import serial

W, H = 368, 448


def open_port(port):
    ser = serial.Serial()
    ser.port = port
    ser.baudrate = 115200
    ser.timeout = 0.2
    # On the USB-Serial-JTAG port RTS high with DTR low is "reset". The OS raises both lines when the port opens, so
    # they have to come down RTS first: lowering DTR first passes through exactly that combination and reboots the board
    ser.dtr = True
    ser.rts = False
    ser.open()
    ser.dtr = False
    return ser


def send(ser, line):
    ser.write((line + "\n").encode())
    ser.flush()


def pump(ser, seconds, out=sys.stdout):
    end = time.time() + seconds
    while time.time() < end:
        data = ser.read(4096)
        if data:
            out.write(data.decode("utf-8", "replace"))
            out.flush()


def shot(ser, path):
    from PIL import Image

    ser.reset_input_buffer()
    send(ser, "shot")
    buf = b""
    end = time.time() + 20
    head = b"SHOT %d %d\n" % (W, H)
    need = None
    while time.time() < end:
        buf += ser.read(65536)
        if need is None:
            i = buf.find(head)
            if i < 0:
                continue
            buf = buf[i + len(head):]
            need = W * H * 2
        if len(buf) >= need:
            break
    if need is None or len(buf) < need:
        sys.exit("no screenshot: is this a bring-up build (CONFIG_TAPTALK_ENABLE_HID=n), and is the screen on?")
    raw = buf[:need]
    # The device closes the picture with "\nSHOT END <sum of its pixels>\n": bytes lost on the way must not pass
    # for a picture
    tail = buf[need:]
    while tail.count(b"\n") < 2 and time.time() < end:
        tail += ser.read(256)
    words = tail.split()
    want = int(words[2]) if len(words) >= 3 and words[:2] == [b"SHOT", b"END"] and words[2].isdigit() else None
    have = sum(raw[i] | (raw[i + 1] << 8) for i in range(0, need, 2)) & 0xFFFFFFFF
    if want != have:
        sys.exit("the screenshot arrived damaged (its checksum does not match); try again")
    img = Image.new("RGB", (W, H))
    px = img.load()
    for y in range(H):
        row = y * W * 2
        for x in range(W):
            v = raw[row + 2 * x] | (raw[row + 2 * x + 1] << 8)  # RGB565, low byte first
            px[x, y] = ((v >> 11) * 255 // 31, ((v >> 5) & 63) * 255 // 63, (v & 31) * 255 // 31)
    img.save(path)
    print(f"saved {path}")


def main():
    args = sys.argv[1:]
    port = None
    if args[:1] == ["-p"]:
        port, args = args[1], args[2:]
    if not args:
        sys.exit(__doc__)
    if port is None:
        ports = sorted(glob.glob("/dev/cu.usbmodem*"))
        if not ports:
            sys.exit("no /dev/cu.usbmodem* port")
        port = ports[0]
    ser = open_port(port)
    try:
        if args[0] == "shot":
            shot(ser, args[1] if len(args) > 1 else "shot.png")
        elif args[0] == "log":
            pump(ser, float(args[1]) if len(args) > 1 else 5)
        elif args[0] == "demo":
            # Taken at the start of the next frame, so the clock must run (resume) for it to come on or off
            arg = args[1] if len(args) > 1 else "status"
            if arg not in ("on", "off", "status"):
                sys.exit("demo on | off | status")
            if arg in ("on", "off"):
                send(ser, "ui demo " + ("1" if arg == "on" else "0"))
                send(ser, "resume")
                pump(ser, 0.3)
            send(ser, "ui")
            pump(ser, 0.6)
        elif args[0] == "do":
            for step in args[1:]:
                word = step.split()
                if word[0] == "shot":
                    shot(ser, word[1] if len(word) > 1 else "shot.png")
                elif word[0] == "wait":
                    pump(ser, float(word[1]))
                else:
                    send(ser, step)
                    pump(ser, 0.6)
        else:
            sys.exit(__doc__)
    finally:
        ser.close()


if __name__ == "__main__":
    main()
