# Draws the Pantry icon: a wooden shelving unit with CD cases, in Haiku's style (black outline,
# bright top, darker side, grey shadow to the right). Writes pantry.svg, pantry.hvif and
# pantry-icon.rdef (the text to paste into Pantry.rdef). Coordinates are on the 64 grid.
# Only filled polygons and solid colours are used, so the HVIF needs no gradients or strokes.
import math, struct
from shapely.geometry import Polygon, box
from shapely import affinity

layers = []   # (polygon, rgba)

def add(poly, color):
    if len(color) == 3:
        color = tuple(color) + (255,)
    layers.append((poly, tuple(color)))

def outlined(poly, color, width=1.4, outline=(0, 0, 0, 255)):
    add(poly.buffer(width / 2, join_style=2, mitre_limit=2), outline)
    add(poly, color)

def rect(x0, y0, x1, y1):
    return box(x0, y0, x1, y1)

def quad(*pts):
    return Polygon(pts)

def ellipse(cx, cy, rx, ry, n=40):
    return Polygon([(cx + rx * math.cos(2 * math.pi * i / n), cy + ry * math.sin(2 * math.pi * i / n)) for i in range(n)])

# shelf unit: front face, side face (right), top face
X0, X1, Y0, Y1 = 9, 50, 12, 55
DX, DY = 6, -5
front = rect(X0, Y0, X1, Y1)
side = quad((X1, Y0), (X1 + DX, Y0 + DY), (X1 + DX, Y1 + DY), (X1, Y1))
top = quad((X0, Y0), (X0 + DX, Y0 + DY), (X1 + DX, Y0 + DY), (X1, Y0))

# shadow to the right and below
shadow = Polygon([(X1 + DX, Y0 + DY + 5), (X1 + DX + 4, Y0 + DY + 9), (X1 + DX + 4, Y1 + DY + 5), (X1 + 2, Y1 + 4), (X1, Y1)])
add(shadow, (0, 0, 0, 70))

outlined(side, (150, 92, 46, 255))
outlined(top, (232, 176, 104, 255))
outlined(front, (196, 132, 70, 255), 1.6)

# the opening: a dark back panel, two shelves
back = rect(X0 + 3, Y0 + 3, X1 - 3, Y1 - 3)
add(back.buffer(0.7, join_style=2), (0, 0, 0, 255))
add(back, (88, 52, 28, 255))
# a lit strip on the back panel's top edge, so it reads as deep
add(rect(X0 + 3, Y0 + 3, X1 - 3, Y0 + 5), (60, 34, 18, 255))

shelf_y = [Y0 + 3 + 19, Y1 - 3 - 3]   # tops of the two board surfaces
for sy in shelf_y:
    board = rect(X0 + 3, sy, X1 - 3, sy + 3)
    outlined(board, (232, 176, 104, 255), 1.0)

# CD cases standing on the shelves: spine width 3.2, gaps 0.5
palette = [
    (226, 58, 52), (245, 160, 28), (252, 214, 54), (86, 184, 72), (52, 150, 220),
    (112, 82, 190), (236, 236, 240), (232, 96, 160), (40, 40, 48),
]
def row(base, heights, start, colors, lean_last=False):
    x = start
    for i, h in enumerate(heights):
        w = 3.4
        c = colors[i % len(colors)]
        poly = rect(x, base - h, x + w, base)
        add(poly.buffer(0.55, join_style=2), (0, 0, 0, 255))
        add(poly, c)
        # a lit left edge and a spine label stripe
        add(rect(x, base - h, x + 0.9, base), tuple(min(255, int(v + 50)) for v in c) + (255,))
        add(rect(x + 0.9, base - h + 2.2, x + w, base - h + 3.6), (255, 255, 255, 170))
        x += w + 1.0
    return x

row(shelf_y[0], [14, 12, 15, 13, 14, 12], X0 + 4.5, palette)
row(shelf_y[1], [12, 14, 11, 14, 13], X0 + 4.5, palette[3:] + palette[:3])

# a CD leaning against the last cases on the lower shelf, seen almost edge-on
cd = ellipse(X1 - 12.5, shelf_y[1] - 7, 5.2, 6.4)
cd = affinity.rotate(cd, 14, origin=(X1 - 12.5, shelf_y[1] - 7))
add(cd.buffer(0.55, join_style=1), (0, 0, 0, 255))
add(cd, (214, 224, 238, 255))
add(ellipse(X1 - 12.5 - 0.3, shelf_y[1] - 7.3, 3.5, 4.4), (244, 248, 255, 255))
add(ellipse(X1 - 12.5, shelf_y[1] - 7, 1.1, 1.4), (88, 52, 28, 255))

# feet
for fx in (X0 + 2, X1 - 8):
    outlined(rect(fx, Y1, fx + 5, Y1 + 2.2), (150, 92, 46, 255), 1.0)

# ---- SVG
def svg_path(poly):
    parts = [poly] if poly.geom_type == 'Polygon' else list(poly.geoms)
    d = ''
    for p in parts:
        for ring in [p.exterior] + list(p.interiors):
            d += 'M' + ' L'.join('%.2f,%.2f' % c for c in ring.coords[:-1]) + ' Z '
    return d

with open('pantry.svg', 'w') as f:
    f.write('<?xml version="1.0" encoding="UTF-8"?>\n<svg xmlns="http://www.w3.org/2000/svg" width="64" height="64" viewBox="0 0 64 64">\n')
    for poly, (r, g, b, a) in layers:
        f.write('<path d="%s" fill="#%02x%02x%02x" fill-opacity="%.3f" fill-rule="evenodd"/>\n' % (svg_path(poly), r, g, b, a / 255))
    f.write('</svg>\n')

# ---- HVIF
styles = []
def style_index(color):
    if color not in styles:
        styles.append(color)
    return styles.index(color)

def coord(v):
    n = int(round((v + 128) * 102))
    n = max(0, min(0x7fff, n))
    return bytes([0x80 | (n >> 8), n & 0xff])

paths = []
shapes = []
for poly, color in layers:
    parts = [poly] if poly.geom_type == 'Polygon' else list(poly.geoms)
    idx = []
    for p in parts:
        for ring in [p.exterior] + list(p.interiors):
            pts = list(ring.coords)[:-1]
            if len(pts) < 3 or len(pts) > 255:
                continue
            paths.append(pts)
            idx.append(len(paths) - 1)
    if idx:
        shapes.append((style_index(color), idx))

out = bytearray(b'ncif')
out.append(len(styles))
for r, g, b, a in styles:
    out += bytes([1, r, g, b, a])
out.append(len(paths))
assert len(paths) < 256 and len(shapes) < 256, (len(paths), len(shapes))
for pts in paths:
    out.append(0x02 | 0x08)          # closed, no curves
    out.append(len(pts))
    for x, y in pts:
        out += coord(x) + coord(y)
out.append(len(shapes))
for style, idx in shapes:
    out += bytes([0x0A, style, len(idx)]) + bytes(idx) + bytes([0])
open('pantry.hvif', 'wb').write(out)

hexed = out.hex().upper()
with open('pantry-icon.rdef', 'w') as f:
    f.write('resource vector_icon array {\n')
    for i in range(0, len(hexed), 64):
        f.write('\t$"%s"\n' % hexed[i:i + 64])
    f.write('};\n')
print(len(styles), 'styles', len(paths), 'paths', len(shapes), 'shapes', len(out), 'bytes')
