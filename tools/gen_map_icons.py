#!/usr/bin/env python3
"""Draws the icons of the map made for this app (romfs/): the chests, the camps, the Lynels, the towers, the Great
Fairies, the locations, the quests, the walls, the Hero's Path and the crosshair. No dependencies.

    python3 tools/gen_map_icons.py <output folder> [<name>...]

They are drawn from shapes written here, with no image of the game as input. All are 240x240, four times the size the
app draws them at, but crosshair.png (128x128, drawn at half). Without names every icon is made; with them, only those
(for example: tower fairy). The output is the same, byte for byte, as the files in romfs/.

Not made here: player.png, and the icons of the original app (hinox, korokseed, molduga, shrine, dlcshrine, talus).
"""
import math
import os
import struct
import sys
import zlib

SIZE = 240
SS = 3  # samples per axis, for smooth edges
DARK = (43, 31, 18)


# ------------------------------------------------------------------------------------------------ PNG
def write_png(path, rows, size=SIZE):
    """rows: one bytes object per line, RGBA."""
    def chunk(tag, data):
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)

    raw = b"".join(b"\x00" + bytes(row) for row in rows)
    with open(path, "wb") as out:
        out.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", size, size, 8, 6, 0, 0, 0)) +
                  chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))


# ------------------------------------------------------------------------------ shapes (signed distances)
def segment_distance(px, py, a, b):
    dx, dy = b[0] - a[0], b[1] - a[1]
    t = max(0.0, min(1.0, ((px - a[0]) * dx + (py - a[1]) * dy) / (dx * dx + dy * dy)))
    return math.hypot(px - a[0] - t * dx, py - a[1] - t * dy)


def polygon_distance(px, py, points):
    """Distance to the edge of the polygon, negative inside."""
    d, inside = float("inf"), False
    for i in range(len(points)):
        a, b = points[i], points[(i + 1) % len(points)]
        d = min(d, segment_distance(px, py, a, b))
        if (a[1] > py) != (b[1] > py) and px < a[0] + (py - a[1]) * (b[0] - a[0]) / (b[1] - a[1]):
            inside = not inside
    return -d if inside else d


def box_distance(px, py, box, r):
    """A box (left, top, right, bottom) with round corners."""
    left, top, right, bottom = box
    cx, cy, hx, hy = (left + right) / 2, (top + bottom) / 2, (right - left) / 2, (bottom - top) / 2
    qx, qy = abs(px - cx) - hx + r, abs(py - cy) - hy + r
    return math.hypot(max(qx, 0), max(qy, 0)) + min(max(qx, qy), 0) - r


def ellipse(cx, cy, rx, ry):
    return lambda x, y: (math.hypot((x - cx) / rx, (y - cy) / ry) - 1.0) * min(rx, ry)


def polygon(points):
    return lambda x, y: polygon_distance(x, y, points)


def segments(lines, half_width):
    return lambda x, y: min(segment_distance(x, y, a, b) for a, b in lines) - half_width


def union(*shapes):
    return lambda x, y: min(shape(x, y) for shape in shapes)


def mirrored(points):
    """The polygon and its reflection."""
    return union(polygon(points), polygon([(240 - x, y) for x, y in points]))


def curve(points, steps):
    """A closed round outline through the points (Catmull-Rom)."""
    out = []
    n = len(points)
    for i in range(n):
        p0, p1, p2, p3 = (points[(i + k - 1) % n] for k in range(4))
        for s in range(steps):
            t = s / steps
            out.append(tuple(0.5 * (2 * p1[a] + (p2[a] - p0[a]) * t + (2 * p0[a] - 5 * p1[a] + 4 * p2[a] - p3[a]) * t * t +
                                    (3 * p1[a] - p0[a] - 3 * p2[a] + p3[a]) * t ** 3) for a in (0, 1)))
    return out


# ------------------------------------------------------------------- flat icons: a colour, a dark outline
OUTLINE = 14.0


def flat(color):
    return lambda x, y: color


def two_tone(colors, split):
    body, light = colors
    return lambda x, y: light if y < split else body


def compose(layers):
    """Layers from the bottom up: (distance, fill, outline). Each draws its outline over what is under it."""
    def sample(x, y):
        color = None
        for distance, fill, outline in layers:
            d = distance(x, y)
            if d <= 0.0:
                color = fill(x, y)
            elif d <= outline:
                color = DARK
        return color
    return sample


def render(sample):
    """sample(x, y): the colour of a point, None where the icon is transparent."""
    rows = []
    for py in range(SIZE):
        row = bytearray()
        for px in range(SIZE):
            total, covered = [0, 0, 0], 0
            for sy in range(SS):
                for sx in range(SS):
                    color = sample(px + (sx + 0.5) / SS, py + (sy + 0.5) / SS)
                    if color is not None:
                        covered += 1
                        for i in range(3):
                            total[i] += color[i]
            if covered:
                row += bytes([round(c / covered) for c in total] + [round(covered * 255 / (SS * SS))])
            else:
                row += b"\x00\x00\x00\x00"
        rows.append(row)
    return rows


# The chests, by what they hold: a tunic (kept for good), a sword (rare weapons), a gem (rare materials)
TUNIC = [(96, 34), (120, 56), (144, 34), (178, 40), (216, 80), (194, 114), (172, 98), (172, 206), (68, 206), (68, 98),
         (46, 114), (24, 80), (62, 40)]
SWORD = [(120, 12), (146, 44), (146, 140), (188, 140), (188, 166), (138, 166), (138, 190), (152, 190), (152, 226),
         (88, 226), (88, 190), (102, 190), (102, 166), (52, 166), (52, 140), (94, 140), (94, 44)]
GEM = [(78, 52), (162, 52), (210, 98), (120, 212), (30, 98)]
# The dark lines inside: the opening of the tunic, the edge of the sword, the facets of the gem
TUNIC_LINES = [((120, 56), (120, 150))]
SWORD_LINES = [((120, 30), (120, 140))]
GEM_LINES = [((30, 98), (210, 98)), ((78, 52), (100, 98)), ((162, 52), (140, 98)), ((100, 98), (120, 212)),
             ((140, 98), (120, 212))]


def chest(shape, lines, colors):
    top, bottom = min(p[1] for p in shape), max(p[1] for p in shape)
    body, line = polygon(shape), segments(lines, OUTLINE * 0.35)
    fill = two_tone(colors, top + (bottom - top) * 0.42)
    return compose([(body, lambda x, y: DARK if line(x, y) <= 0.0 else fill(x, y), OUTLINE)])


# The camps: a chest with a skull, locked until the camp is defeated
BONE = ((214, 204, 178), (246, 240, 220))


def skull(cx, cy, s, outline):
    """The layers of a skull, its center at (cx, cy)."""
    def at(x, y):
        return cx + (x - 120) * s, cy + (y - 120) * s
    sockets = [ellipse(*at(82, 122), 25 * s, 29 * s), ellipse(*at(158, 122), 25 * s, 29 * s)]
    cranium = ellipse(*at(120, 104), 94 * s, 82 * s)
    jaw = polygon([at(76, 160), at(164, 160), at(158, 212), at(82, 212)])
    teeth = segments([(at(104, 190), at(104, 212)), (at(120, 190), at(120, 212)), (at(136, 190), at(136, 212))], 3.0 * s)
    nose = polygon([at(120, 148), at(131, 172), at(109, 172)])
    return [
        (union(cranium, jaw), two_tone(BONE, cy - 12 * s), outline),
        (union(*sockets), flat(DARK), 0.0),
        (nose, flat(DARK), 0.0),
        (teeth, flat(DARK), 0.0),
    ]


def camp():
    lid = polygon([(28, 112), (36, 66), (60, 46), (180, 46), (204, 66), (212, 112)])
    box = polygon([(28, 112), (212, 112), (204, 204), (36, 204)])
    bands = segments([((66, 52), (66, 200)), ((174, 52), (174, 200))], 7.0)
    return compose([
        (box, flat((112, 72, 120)), OUTLINE),
        (lid, flat((150, 104, 160)), OUTLINE),
        (bands, flat((62, 44, 74)), 0.0),
    ] + skull(120, 124, 0.50, 10.0))


# The Lynels: a mane around the whole head, the horns inside it, a small dark face
def lynel():
    mane = ((186, 52, 40), (226, 86, 62))
    fur = polygon([(120, 16), (138, 30), (160, 22), (170, 46), (196, 48), (196, 76), (222, 90), (208, 114), (226, 138),
                   (204, 152), (206, 180), (180, 182), (170, 208), (148, 200), (120, 224), (92, 200), (70, 208),
                   (60, 182), (34, 180), (36, 152), (14, 138), (32, 114), (18, 90), (44, 76), (44, 48), (70, 46),
                   (80, 22), (102, 30)])
    strands = segments([((120, 34), (120, 78)), ((98, 46), (106, 80)), ((142, 46), (134, 80)),
                        ((88, 186), (96, 176)), ((152, 186), (144, 176)), ((120, 206), (120, 188))], 3.0)
    horns = mirrored(curve([(98, 124), (70, 130), (44, 112), (42, 78), (66, 50), (64, 84), (78, 98), (98, 100)], 8))
    face = polygon(curve([(120, 88), (154, 98), (158, 130), (144, 166), (120, 180), (96, 166), (82, 130), (86, 98)], 8))
    brows = segments([((90, 108), (113, 122)), ((150, 108), (127, 122))], 4.5)
    eyes = mirrored([(91, 120), (113, 130), (96, 136)])
    nose = polygon([(106, 142), (134, 142), (126, 156), (114, 156)])
    mouth = segments([((106, 166), (134, 166))], 3.0)
    return compose([
        (fur, two_tone(mane, 118), OUTLINE),
        (strands, flat(mane[0]), 0.0),
        (horns, flat((236, 224, 196)), 9.0),
        (face, flat((112, 84, 72)), 9.0),
        (eyes, flat((255, 222, 90)), 3.0),
        (brows, flat(DARK), 0.0),
        (nose, flat(DARK), 0.0),
        (mouth, flat(DARK), 0.0),
    ])


# The locations: a map pin
def location():
    cx, cy, r, tip = 120.0, 92.0, 70.0, (120.0, 214.0)
    cos_a = r / (tip[1] - cy)
    sin_a = math.sqrt(1.0 - cos_a * cos_a)
    tail = polygon([(cx - r * sin_a, cy + r * cos_a), (cx + r * sin_a, cy + r * cos_a), tip])
    return compose([
        (union(lambda x, y: math.hypot(x - cx, y - cy) - r, tail), two_tone(((212, 62, 140), (240, 112, 178)), 58), OUTLINE),
        (lambda x, y: math.hypot(x - cx, y - cy) - 27.0, flat((255, 255, 255)), 8.0),
    ])


# The towers: a ball, a spire, a deck, a stem and the open V of the base, in light blue with a navy outline
def tower():
    navy, outline = (0, 55, 129), 12.0
    shape = union(polygon([(120, 40), (148, 96), (92, 96)]), polygon([(64, 98), (176, 98), (152, 130), (88, 130)]),
                  polygon([(108, 128), (132, 128), (132, 196), (108, 196)]),
                  lambda x, y: math.hypot(x - 120.0, y - 30.0) - 13.0,
                  segments([((62, 146), (120, 204)), ((120, 204), (178, 146))], 11.0))

    def sample(x, y):
        d = shape(x, y)
        if d > outline:
            return None
        if d > 0.0:
            return navy
        return (176, 224, 242) if y < 100 else (130, 200, 229)
    return sample


# The Great Fairies: a ball of light with three leaves for wings
def leaf(cx, cy, length, width, angle):
    a = math.radians(angle)
    points = []
    for i in range(32):
        t = 2 * math.pi * i / 32
        px, py = length * math.cos(t), width * math.sin(t) * (1 - 0.3 * math.cos(t))
        points.append((cx + px * math.cos(a) - py * math.sin(a), cy + px * math.sin(a) + py * math.cos(a)))
    return points


def fairy():
    edge, radius = (22, 70, 50), 44.0
    wings = [(leaf(150, 84, 52, 18, -70), (64, 160, 110)), (leaf(170, 116, 48, 17, -35), (40, 132, 96)),
             (leaf(168, 152, 42, 16, 5), (92, 182, 120))]

    def sample(x, y):
        glow = math.hypot(x - 92.0, y - 150.0)
        if glow <= radius:  # white at the center, a warm pink at the rim
            f = glow / radius
            return 255, round(255 - 40 * f * f), round(240 - 60 * f * f)
        distances = [polygon_distance(x, y, points) for points, _ in wings]
        for d, (_, color) in zip(distances, wings):
            if d <= 0.0:
                return color if d < -6.0 else edge
        if glow <= radius + 14.0:
            return 255, 196, 210
        return edge if min(distances) <= 4.0 else None
    return sample


# -------------------------------- stamps: two tones, a thin dark outline and a soft shadow, as the map's own
HI = SIZE * SS
STAMP_OUTLINE = (34, 43, 31)


def mask_of(distance):
    return [[distance((x + 0.5) / SS, (y + 0.5) / SS) <= 0.0 for x in range(HI)] for y in range(HI)]


def distance_outside(mask):
    """Chamfer distance, in samples, from each point outside the mask to it; 0 inside."""
    inf = 10 ** 9
    d = [[0 if inside else inf for inside in row] for row in mask]
    for y in range(HI):
        row, up = d[y], d[y - 1] if y else None
        for x in range(HI):
            v = row[x]
            if v:
                if x:
                    v = min(v, row[x - 1] + 3)
                if up:
                    v = min(v, up[x] + 3, up[x - 1] + 4 if x else inf, up[x + 1] + 4 if x + 1 < HI else inf)
                row[x] = v
    for y in range(HI - 1, -1, -1):
        row, down = d[y], d[y + 1] if y + 1 < HI else None
        for x in range(HI - 1, -1, -1):
            v = row[x]
            if v:
                if x + 1 < HI:
                    v = min(v, row[x + 1] + 3)
                if down:
                    v = min(v, down[x] + 3, down[x + 1] + 4 if x + 1 < HI else inf, down[x - 1] + 4 if x else inf)
                row[x] = v
    return [[v / 3.0 for v in row] for row in d]


def render_stamp(shape, detail, colors):
    """detail: the marks inside the shape, or None. colors: body, the lighter top, the marks."""
    body, light, mark = colors
    marks = mask_of(detail) if detail else None
    dist = distance_outside(mask_of(shape))
    outline, shadow = 8.0 * SS, 7.0 * SS
    rows = []
    for py in range(SIZE):
        row = bytearray()
        for px in range(SIZE):
            total, alpha = [0.0, 0.0, 0.0], 0.0
            for y in range(py * SS, py * SS + SS):
                for x in range(px * SS, px * SS + SS):
                    d = dist[y][x]
                    if d == 0:
                        c, a = (mark if marks and marks[y][x] else light if y < HI * 0.42 else body), 1.0
                    elif d <= outline:
                        c, a = STAMP_OUTLINE, 1.0
                    elif d <= outline + shadow:
                        c, a = (0, 0, 0), 0.38 * (1 - (d - outline) / shadow)
                    else:
                        continue
                    for i in range(3):
                        total[i] += c[i] * a
                    alpha += a
            if alpha > 0:
                row += bytes([round(c / alpha) for c in total] + [round(255 * alpha / (SS * SS))])
            else:
                row += b"\x00\x00\x00\x00"
        rows.append(row)
    return rows


# The quests: a speech bubble with "!" (to be taken; grey while it waits for something else) or dots (in progress)
def bubble(x, y):
    return min(box_distance(x, y, (40, 40, 200, 168), 38), polygon_distance(x, y, [(70, 150), (114, 150), (60, 210)]))


def exclamation(x, y):
    return min(polygon_distance(x, y, [(106, 60), (134, 60), (127, 122), (113, 122)]), math.hypot(x - 120, y - 144) - 13)


def dots(x, y):
    return min(math.hypot(x - cx, y - 104) - 14 for cx in (82, 120, 158))


# The walls: a round bomb with a glowing band and an eye
def bomb(x, y):
    return min(math.hypot(x - 120, y - 128) - 82, box_distance(x, y, (100, 34, 140, 54), 6))


def bomb_marks(x, y):
    r = math.hypot(x - 120, y - 128)
    return min(abs(y - 128) - 9 if abs(x - 120) < 80 else 1.0, abs(r - 26) - 6, r - 9)


# The Hero's Path: two footprints
def footprints(px, py):
    def foot(cx, cy, angle):
        a = math.radians(angle)
        x, y = (px - cx) * math.cos(a) + (py - cy) * math.sin(a), -(px - cx) * math.sin(a) + (py - cy) * math.cos(a)
        return min((math.hypot(x / 26, y / 44) - 1) * 22, (math.hypot(x / 20, (y - 58) / 20) - 1) * 18)
    return min(foot(86, 96, -12), foot(158, 132, 10))


# ------------------------------------------------------------------------------------------ the crosshair
def crosshair(path):
    """A white ring, four ticks and a dot, over a dark outline."""
    size, samples, center = 128, 4, 64.0
    white, dark = (255, 255, 255), (20, 28, 33)

    def shape(x, y, grow):
        dx, dy = x - center, y - center
        r = math.hypot(dx, dy)
        return (abs(r - 22.0) <= 2.5 + grow or r <= 3.5 + grow or
                any(abs(b) <= 2.5 + grow and 30.0 - grow <= abs(a) <= 46.0 + grow for a, b in ((dx, dy), (dy, dx))))

    rows = []
    for py in range(size):
        row = bytearray()
        for px in range(size):
            inside = around = 0
            for sy in range(samples):
                for sx in range(samples):
                    x, y = px + (sx + 0.5) / samples, py + (sy + 0.5) / samples
                    if shape(x, y, 0.0):
                        inside += 1
                    elif shape(x, y, 3.0):
                        around += 1
            n = samples * samples
            aw, ao = inside / n, (around / n) * 0.85
            a = aw + ao * (1 - aw)
            color = [round((white[i] * aw + dark[i] * ao * (1 - aw)) / a) for i in range(3)] if a > 0 else [0, 0, 0]
            row += bytes(color + [round(a * 255)])
        rows.append(row)
    write_png(path, rows, size)


FLAT = {
    "camp": camp,
    "chestarmor": lambda: chest(TUNIC, TUNIC_LINES, ((150, 98, 196), (196, 150, 236))),
    "chestmaterial": lambda: chest(GEM, GEM_LINES, ((236, 184, 44), (255, 222, 110))),
    "chestweapon": lambda: chest(SWORD, SWORD_LINES, ((204, 70, 56), (240, 120, 100))),
    "fairy": fairy,
    "location": location,
    "lynel": lynel,
    "tower": tower,
}
STAMPS = {
    "heropath": (footprints, None, ((90, 210, 140), (150, 240, 180), (40, 120, 70))),
    "quest": (bubble, exclamation, ((240, 140, 40), (255, 184, 96), (255, 255, 255))),
    "questactive": (bubble, dots, ((70, 168, 84), (124, 208, 128), (255, 255, 255))),
    "questlater": (bubble, exclamation, ((150, 150, 146), (186, 186, 182), (236, 236, 232))),
    "wall": (bomb, bomb_marks, ((40, 150, 210), (120, 210, 245), (130, 240, 255))),
}


def main(out_dir, names):
    every = sorted([*FLAT, *STAMPS, "crosshair"])
    unknown = [name for name in names if name not in every]
    if unknown:
        sys.exit("unknown: " + ", ".join(unknown) + "; the icons are: " + ", ".join(every))
    os.makedirs(out_dir, exist_ok=True)
    for name in names or every:
        path = os.path.join(out_dir, name + ".png")
        if name == "crosshair":
            crosshair(path)
        else:
            write_png(path, render(FLAT[name]()) if name in FLAT else render_stamp(*STAMPS[name]))
        print(path)


if __name__ == "__main__":
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    main(sys.argv[1], sys.argv[2:])
