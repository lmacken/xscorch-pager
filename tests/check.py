#!/usr/bin/env python3
"""check.py - what tests/run cannot see with grep

    check.py barrel LOG PICTURE STEP LINE   the gun of the player whose turn it is
                points where the game says (the state after .PICTURE in a log of
                --hash -1), and the dotted aiming line goes on from it (LINE 1)
                or is not there (0)
    check.py quiet FILE SECONDS             a WAV ends with that much silence, and is not all silence
    check.py wav FILE                       "peak rms limited": the loudest, how
                loud, and how much of it is at the limit, in 1/1000
    check.py damage CONFIG N                CONFIG with something wrong in it, on
                standard output; N says what
    check.py press PIPE BUTTON..            button presses as the Pager sends them
    check.py docs ROOT                      what the READMEs link to is there, and
                UPSTREAM lists the files that were changed

It ends with status 0 if all is well, and says on standard error what is not.

Copyright (C) 2026 Luke Macken. GNU General Public License, version 2 or later.
"""
import array
import math
import random
import re
import struct
import sys
import time
from pathlib import Path

FIELD_H = 200           # under it is the bar
RATE = 16000            # of the WAV: SND_RATE in pager.h


def ppm(path):
    data = Path(path).read_bytes()
    head = data.split(b"\n", 3)
    w, h = map(int, head[1].split())
    pixels = head[3]
    return w, h, lambda x, y: tuple(pixels[3 * (y * w + x):3 * (y * w + x) + 3])


def barrel(log, picture, name, line):
    # the state of the game when that picture was written
    at = [t for t in Path(log).read_text().splitlines() if re.match(rf"step \d+ at \S+ s \.{name} ", t)]
    if len(at) != 1:
        sys.exit(f"no single step .{name} in {log}")
    x, y, turret = map(int, re.search(r" 0:(\d+),(-?\d+),\d+,\$-?\d+,(\d+)/", at[0]).groups())
    _, _, pixel = ppm(picture)

    def ring(r1, r2, wanted):
        """the directions, in degrees, of the dots so far from the tank that are wanted"""
        found = []
        for dy in range(0, int(r2) + 1):
            for dx in range(-int(r2), int(r2) + 1):
                if r1 <= math.hypot(dx, dy) <= r2 and 0 <= x + dx < 480 and y + dy < FIELD_H:
                    if wanted(*pixel(x + dx, FIELD_H - 1 - y - dy)):
                        found.append(math.degrees(math.atan2(dy, dx)))
        return found

    def straight(what, found, least):
        if len(found) < least:
            sys.exit(f".{name}: no {what} at {turret} degrees")
        mean = sum(found) / len(found)
        if abs(mean - turret) > 7:
            sys.exit(f".{name}: the {what} points to {mean:.0f} degrees, not {turret}")

    # (player 0 is red; the body reaches 9 dots from the middle and the barrel 13)
    straight("barrel", ring(11, 13.4, lambda r, g, b: r > 150 and g < 90 and b < 90), 2)
    dots = ring(16, 36, lambda r, g, b: min(r, g, b) > 240)
    if int(line):
        straight("aiming line", dots, 8)
    elif dots:
        sys.exit(f".{name}: an aiming line, and it is switched off")
    print(turret)


def quiet(path, seconds):
    s = array.array("h", Path(path).read_bytes()[44:])
    n = RATE * int(seconds)
    sys.exit(len(s) < 2 * n or not any(s[:-n]) or any(s[-n:]))


def wav(path):
    data = Path(path).read_bytes()
    if data[:4] != b"RIFF" or struct.unpack("<I", data[40:44])[0] != len(data) - 44:
        sys.exit("not a whole WAV")
    s = array.array("h", data[44:])
    peak = max(map(abs, s))
    print(peak, int(math.sqrt(sum(v * v for v in s) / len(s))),
          1000 * sum(abs(v) >= peak for v in s) // len(s) if peak else 0)


def damage(path, n):
    r, data = random.Random(int(n)), Path(path).read_bytes()
    lines = data.splitlines(keepends=True)
    values = [i for i, t in enumerate(lines) if b" = " in t and b"_class" not in t]
    how = int(n) % 8
    if how == 0:                                                # bytes
        data = bytearray(data)
        for _ in range(1 + r.randrange(40)):
            data[r.randrange(len(data))] = r.randrange(256)
    elif how == 1:                                              # the end is missing
        data = data[:r.randrange(len(data))]
    elif how == 2:                                              # lines are
        data = b"".join(t for t in lines if r.random() > .2)
    elif how == 3:                                              # or have changed places
        r.shuffle(lines)
        data = b"".join(lines)
    elif how == 4:                                              # not that file at all
        data = r.randbytes(5000)
    else:                                                       # values that cannot be
        odd = [b"-1", b"0", b"99999999999999999999", b"-2147483648", b"1e308", b"-1e308", b"nan", b"inf", b'""', b'"' + b"x" * 3000 + b'"',
               b'"%s%n%s"', b"True", b"", b"= = ;", b'"', b"{"]
        for i in r.sample(values, len(values) if how == 7 else 1 + r.randrange(12)):
            lines[i] = lines[i].split(b" = ")[0] + b" = " + r.choice(odd) + b";\n"
        data = b"".join(lines)
    sys.stdout.buffer.write(data)


def press(pipe, *buttons):
    codes = dict(up=103, down=108, left=105, right=106, red=304, green=305, power=116)
    with open(pipe, "wb", buffering=0) as f:
        for b in buttons:
            for down in 1, 0:
                # struct input_event of a 32-bit machine, and the one that ends a report
                f.write(struct.pack("<IIHHi", 0, 0, 1, codes[b], down) + struct.pack("<IIHHi", 0, 0, 0, 0, 0))
                time.sleep(.3)
        time.sleep(1)


def docs(root):
    root, bad = Path(root), []
    for f in ("README.md", "tests/README.md"):
        text = (root / f).read_text()
        for to in re.findall(r"\]\(([^)\s]+)\)", text) + re.findall(r'(?:src|href)="([^"]+)"', text):
            to, _, part = to.partition("#")
            if re.match(r"https?:", to):
                continue
            at = (root / f).parent / to if to else root / f
            if not at.exists():
                bad.append(f"{f}: no {to}")
            elif part and at.suffix == ".md":
                # as GitHub makes them: lower case, no signs, - for each space
                if part not in [re.sub(r"[^\w\- ]", "", h.lower()).replace(" ", "-")
                                for h in re.findall(r"^#+ (.*)$", at.read_text(), re.M)]:
                    bad.append(f"{f}: no heading #{part}")
    # version 2 of the GPL wants changed files to say so; and we want them listed
    engine = root / "engine"
    says = {str(p.relative_to(engine)) for p in engine.rglob("*.[ch]")
            if not {"build", "pager"} & set(p.relative_to(engine).parts)
            and "Changed for the WiFi Pineapple Pager" in p.read_text(encoding="latin-1")}
    listed = set(re.findall(r"^(\S+\.[ch])  ", (engine / "UPSTREAM").read_text(), re.M))
    bad += [f"engine/UPSTREAM does not list {p}" for p in sorted(says - listed)]
    bad += [f"{p} does not say that it was changed" for p in sorted(listed - says)]
    sys.exit("\n".join(bad) or 0)


if __name__ == "__main__":
    {f.__name__: f for f in (barrel, quiet, wav, damage, press, docs)}[sys.argv[1]](*sys.argv[2:])
