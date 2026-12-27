#!/usr/bin/env python3
"""Draw src/common/aero.ico: a plate of blue glass, a band of light, an "A" made of light whose bar is a controller's cross.

Every size is drawn on its own, never scaled down: 16 to 32 pixels are simplified by hand, so the "A" stays clear in the taskbar
and in Explorer's lists. 16-64 are 32-bit bitmaps, 256 is a PNG (Windows 7 and newer read both). Standard library only.

  python tools/make_icon.py                       writes src/common/aero.ico
  python tools/make_icon.py --preview sheet.png   also draws a sheet: every size as it is and enlarged, on light and on dark
"""
import argparse
import math
import os
import struct
import sys
import zlib

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "src", "common", "aero.ico")
SIZES = (16, 20, 24, 32, 40, 48, 64, 256)

NAVY = (10, 38, 98)
GLASS = ((0.0, (126, 200, 252)), (0.45, (52, 146, 232)), (1.0, (18, 72, 160)))
RIM = (214, 238, 255)
GLOW = (120, 226, 255)
LIGHT = ((0.0, (255, 255, 255)), (1.0, (198, 243, 255)))
WHITE = (255, 255, 255)


def design(n):
    """The full drawing for n pixels; lengths in pixels of that size."""
    k = n / 256.0
    return {
        "margin": 0.0 if n <= 48 else 8 * k, "radius": 56 * k, "border": max(1.0, 5 * k), "rim": max(0.8, 4 * k), "rim_a": 0.6,
        "gloss": 0.34, "band": 0.17, "glow": 15 * k, "glow_a": 0.6,
        "apex": (128 * k, 58 * k), "foot": (70 * k, 200 * k), "stroke": max(2.0, 15 * k),
        "cross": (128 * k, 152 * k), "arm": 36 * k, "arm_w": max(1.5, 12 * k), "cut": max(1.1, 5 * k),
    }


# by hand, in pixels: a one-pixel border, a thicker "A", no glow, no rim; the cross only where it has room
SMALL = {
    16: {"radius": 3.5, "apex": (8, 3.9), "foot": (4.3, 12.2), "stroke": 1.15, "cross": (8, 9.5), "arm": 2.6, "arm_w": 0.75, "bar": True},
    20: {"radius": 4.5, "apex": (10, 4.7), "foot": (5.3, 15.3), "stroke": 1.4, "cross": (10, 11.5), "arm": 3.2, "arm_w": 1.0, "bar": True},
    24: {"radius": 5.5, "apex": (12, 5.4), "foot": (6.2, 18.6), "stroke": 1.6, "cross": (12, 14.0), "arm": 3.6, "arm_w": 1.0, "cut": 0.8},
    32: {"radius": 7.0, "apex": (16, 7.0), "foot": (8.0, 25.0), "stroke": 2.1, "cross": (16, 19.0), "arm": 5.0, "arm_w": 1.5, "cut": 1.0},
}


def params(n):
    if n not in SMALL:
        return design(n)
    p = {"margin": 0.0, "border": 1.0, "rim": 0.0, "rim_a": 0.0, "gloss": 0.26, "band": 0.0, "glow": 0.0, "glow_a": 0.0, "cut": 0.0}
    p.update(SMALL[n])
    return p


def box(x, y, cx, cy, hx, hy, r):
    """Signed distance to a rounded rectangle (negative inside)."""
    qx, qy = abs(x - cx) - hx + r, abs(y - cy) - hy + r
    return math.hypot(max(qx, 0.0), max(qy, 0.0)) + min(max(qx, qy), 0.0) - r


def segment(x, y, a, b):
    """Distance to a line from a to b."""
    vx, vy = b[0] - a[0], b[1] - a[1]
    t = max(0.0, min(1.0, ((x - a[0]) * vx + (y - a[1]) * vy) / (vx * vx + vy * vy)))
    return math.hypot(x - a[0] - t * vx, y - a[1] - t * vy)


def cover(d):
    """How much of a pixel is inside, from the distance at its centre."""
    return max(0.0, min(1.0, 0.5 - d))


def ramp(stops, t):
    t = max(0.0, min(1.0, t))
    for (t0, c0), (t1, c1) in zip(stops, stops[1:]):
        if t <= t1:
            f = (t - t0) / (t1 - t0)
            return tuple(a + (b - a) * f for a, b in zip(c0, c1))
    return stops[-1][1]


def over(c, top, a):
    return tuple(x + (y - x) * a for x, y in zip(c, top))


def draw(n):
    """n x n pixels, rows of (r, g, b, a)."""
    p = params(n)
    m, r, b, half = p["margin"], p["radius"], p["border"], n / 2.0
    side = half - m
    ax, ay = p["apex"]
    left, right = p["foot"], (n - p["foot"][0], p["foot"][1])
    cx, cy = p["cross"]
    arm, w = p["arm"], p["arm_w"]
    rows = []
    for j in range(n):
        y = j + 0.5
        row = []
        for i in range(n):
            x = i + 0.5
            plate = box(x, y, half, half, side, side, r)
            alpha = cover(plate)
            if alpha <= 0:
                row.append((0, 0, 0, 0))
                continue
            t = (y - m - b) / (n - 2 * (m + b))
            c = ramp(GLASS, t)
            # the upper half shines, down to a slow curve
            curve = n * (0.47 - 0.05 * math.sin((x / n - 0.1) * math.pi * 1.1))
            c = over(c, WHITE, p["gloss"] * (1.0 - 0.55 * min(1.0, y / curve)) * cover(y - curve))
            if p["band"]:  # the band of light, corner to corner
                c = over(c, WHITE, p["band"] * cover((abs(x - y) - 0.35 * n) / math.sqrt(2)))
            if p["rim"]:
                ring = max(plate + b, -(plate + b + p["rim"]))
                c = over(c, RIM, p["rim_a"] * cover(ring))
            legs = min(segment(x, y, (ax, ay), left), segment(x, y, (ax, ay), right)) - p["stroke"]
            across = box(x, y, cx, cy, arm, w, min(w, arm) * 0.45)
            cross = across if p.get("bar") else min(across, box(x, y, cx, cy, w, arm, min(w, arm) * 0.45))
            if p["glow"]:
                d = max(0.0, min(legs, cross))
                c = over(c, GLOW, p["glow_a"] * math.exp(-((d / p["glow"]) ** 1.4)))
            light = ramp(LIGHT, (y - ay) / (left[1] - ay))
            if p["cut"]:  # a thin gap around the cross, so it reads in front of the legs
                c = over(c, light, cover(legs) * (1.0 - 0.75 * cover(cross - p["cut"])))
            else:
                c = over(c, light, cover(legs))
            c = over(c, light, cover(cross))
            c = over(c, NAVY, 1.0 - cover(plate + b))
            row.append(tuple(int(round(v)) for v in c) + (int(round(alpha * 255)),))
        rows.append(row)
    return rows


def png(rows):
    h, w = len(rows), len(rows[0])
    raw = b"".join(b"\0" + b"".join(bytes(px) for px in row) for row in rows)

    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))

    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(raw, 9)) +
            chunk(b"IEND", b""))


def bitmap(rows):
    n = len(rows)
    colour = b"".join(bytes((b, g, r, a)) for row in reversed(rows) for r, g, b, a in row)
    mask = bytearray()
    for row in reversed(rows):
        bits = bytearray((n + 31) // 32 * 4)
        for i, px in enumerate(row):
            if px[3] == 0:
                bits[i // 8] |= 0x80 >> (i % 8)
        mask += bits
    return struct.pack("<IiiHHIIiiII", 40, n, 2 * n, 1, 32, 0, len(colour) + len(mask), 0, 0, 0, 0) + colour + bytes(mask)


def ico(pictures):
    head = struct.pack("<HHH", 0, 1, len(pictures))
    offset, entries, body = 6 + 16 * len(pictures), b"", b""
    for n, rows in pictures:
        data = png(rows) if n >= 256 else bitmap(rows)
        entries += struct.pack("<BBBBHHII", n % 256, n % 256, 0, 0, 1, 32, len(data), offset + len(body))
        body += data
    return head + entries + body


def sheet(pictures):
    zoom = {16: 10, 20: 8, 24: 7, 32: 6, 40: 5, 48: 4, 64: 3, 256: 1}
    gap = 16
    width = gap + sum(n * zoom[n] + gap for n, _ in pictures)
    blocks = [((246, 248, 251), 1), ((32, 34, 40), 1), ((246, 248, 251), 0), ((32, 34, 40), 0)]
    out = []
    for ground, plain in blocks:
        height = 2 * gap + max(n * (1 if plain else zoom[n]) for n, _ in pictures)
        area = [[ground + (255,)] * width for _ in range(height)]
        x0 = gap
        for n, rows in pictures:
            z = 1 if plain else zoom[n]
            for y in range(n * z):
                for x in range(n * z):
                    r, g, b, a = rows[y // z][x // z]
                    area[gap + y][x0 + x] = tuple(int(round(v)) for v in over(ground, (r, g, b), a / 255.0)) + (255,)
            x0 += n * zoom[n] + gap
        out += area
    return out


def main():
    ap = argparse.ArgumentParser(description="Draw the launcher's icon.")
    ap.add_argument("--preview", metavar="PNG", help="also write a sheet with every size")
    a = ap.parse_args()
    pictures = [(n, draw(n)) for n in SIZES]
    data = ico(pictures)
    with open(OUT, "wb") as f:
        f.write(data)
    print(f"{os.path.relpath(OUT, ROOT)}: {len(data)} bytes, sizes {', '.join(str(n) for n in SIZES)}")
    if a.preview:
        with open(a.preview, "wb") as f:
            f.write(png(sheet(pictures)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
