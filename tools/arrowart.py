# The movement arrow as a tile set: turns the sheet Assets/Gamesprites/map/arrow_48x24.png into FX data.
# usage: python3 tools/arrowart.py SHEET.png FXDATA_DIR   (needs Pillow; run.sh runs it on each build)
#   python3 tools/arrowart.py --make SHEET.png            draws the placeholder sheet
#   python3 tools/arrowart.py --test                      runs its own check
#
# The sheet: 16 slots of 48x24, 4 across. A slot is one ground tile, the tile center at (24, 12).
# The game lays one tile per step of the path, in path order, later tiles over earlier ones:
#   row 1: starts, under the unit, leaving in grid direction 0-3 (c+1, r+1, c-1, r-1:
#          on screen down right, down left, up left, up right)
#   row 2: straights along c (down right / up left), along r (down left / up right), 2 empty slots
#   row 3: corners, by the two neighbors they join: 0+1 (both below), 1+2 (both left), 2+3 (both above), 3+0 (both right)
#   row 4: heads, arriving in direction 0-3, the tip at the tile center
# A tile may reach over its own diamond into the neighbors (the head does).
# Shades as in tools/graysprite.py, see-through pixels are left out.
#
# Output: arrowTiles.txt (FX data: each tile cut to its pixels, 2 frames per tile, one per gray layer,
# with mask) and arrowTiles.h (place in the 48x24 tile, size and start of each of the 14 tiles).
import math, os, sys
from PIL import Image, ImageDraw
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from graysprite import shade, lit, LAYERS

SLOTS = [0, 1, 2, 3, 4, 5, 8, 9, 10, 11, 12, 13, 14, 15]   # slots 6 and 7 are empty

def slot(sheet, i):
    return sheet.crop((i % 4 * 48, i // 4 * 24, i % 4 * 48 + 48, i // 4 * 24 + 24))

def convert(sheet):
    sheet = sheet.convert('RGBA')
    data, table = [], []
    for i in SLOTS:
        tile = slot(sheet, i)
        box = tile.split()[3].point(lambda a: 255 if a >= 128 else 0).getbbox()
        assert box, 'arrow sheet: slot %d is empty' % i
        y0 = box[1] // 8 * 8                      # whole pages of 8 rows
        h = (box[3] - y0 + 7) // 8 * 8
        w = box[2] - box[0]
        table.append((box[0], y0, w, h, len(data)))
        for layer in range(LAYERS):
            for page in range(h // 8):
                for x in range(box[0], box[2]):
                    pixels = mask = 0
                    for bit in range(8):
                        y = y0 + page * 8 + bit
                        if y >= 24: continue
                        r, g, b, a = tile.getpixel((x, y))
                        if a < 128: continue
                        mask |= 1 << bit
                        if lit(shade(r, g, b), layer): pixels |= 1 << bit
                    data += [pixels, mask]
    return data, table

def main(sheet, fxDir):
    data, table = convert(Image.open(sheet))
    with open(os.path.join(fxDir, 'arrowTiles.txt'), 'w') as f:
        f.write('// The movement arrow\'s tiles. Made from Assets/Gamesprites/map/%s\n'
                '// with tools/arrowart.py. Do not edit. Each tile cut to its pixels, see arrowTiles.h.\n'
                'arrowTiles = uint8_t\n%s\n' % (os.path.basename(sheet),
                    ',\n'.join(', '.join('0x%02x' % v for v in data[i:i + 32]) for i in range(0, len(data), 32))))
    with open(os.path.join(fxDir, 'arrowTiles.h'), 'w') as f:
        f.write('// Made by tools/arrowart.py. Do not edit.\n'
                '// The arrow\'s tiles in arrowTiles on the FX chip: 4 starts, 2 straights, 4 corners, 4 heads.\n'
                '// Place in the 48x24 tile, size, start in arrowTiles. 2 frames (one per layer), with mask.\n'
                'const AWTop arrowTable[] PROGMEM = {\n%s\n};\n' % '\n'.join('  { %d, %d, %d, %d, %d },' % t for t in table))
    print('arrow tiles:', len(data), 'bytes')

# ---- The placeholder sheet ----
# A white line 3 pixels thick through the tile centers with a black outline, one stair rule per axis
# for both directions, so every tile joins its neighbor at the tile edge (12 columns from the center).
Round, Ext, HeadScale = 10, 3, 0.6   # bends are rounded from 10 columns out, the head stays clear of them
N = 64

def lineY(x, d): return x // 2 if d in (0, 2) else (-x) // 2
def cols(d, a, b): return range(a, b + 1) if d in (0, 3) else range(-b, -a + 1)   # columns a..b out from the center
def half(d, a=0, b=12 + Ext): return {(x, lineY(x, d) + j) for x in cols(d, a, b) for j in (-1, 0, 1)}

def corner(a, b):
    W = set()
    xa, xb = (Round if a in (0, 3) else -Round), (Round if b in (0, 3) else -Round)
    p0, p2 = (xa, lineY(xa, a)), (xb, lineY(xb, b))
    for i in range(401):   # a curve from arm to arm, bent toward the tile center
        t = i / 400
        x, y = (1 - t) ** 2 * p0[0] + t * t * p2[0], (1 - t) ** 2 * p0[1] + t * t * p2[1]
        for i2 in (-1, 0, 1):
            for j2 in (-1, 0, 1): W.add((math.floor(x + .5) + i2, math.floor(y + .5) + j2))
    return {p for p in W if abs(p[0]) < Round} | half(a, Round) | half(b, Round)   # the arms keep the straight rule

def headMask(d):
    # the head on the ground plane (grid units), corners rounded, drawn 4x larger and shrunk
    L, Wd, tipR, backR, S = 14 / 24, 10 / 24, 3 / 24, 4 / 24, 4
    gc, gr = [(1, 0), (0, 1), (-1, 0), (0, -1)][d]
    ga, gb = (gc, gr), (-gr, gc)
    def proj(u, v):
        c, r = ga[0] * u + gb[0] * v, ga[1] * u + gb[1] * v
        return 24 * (c - r) * HeadScale, 12 * (c + r) * HeadScale
    verts = [(0.0, 0.0, tipR), (-L, Wd, backR), (-L, -Wd, backR)]
    poly = []
    for i, (px, py, rad) in enumerate(verts):
        ax, ay, _ = verts[i - 1]
        bx, by, _ = verts[(i + 1) % 3]
        def toward(qx, qy):
            n = ((qx - px) ** 2 + (qy - py) ** 2) ** .5
            return px + (qx - px) * rad / n, py + (qy - py) * rad / n
        p0, p2 = toward(ax, ay), toward(bx, by)
        for k in range(9):
            t = k / 8
            poly.append(((1 - t) ** 2 * p0[0] + 2 * (1 - t) * t * px + t * t * p2[0],
                         (1 - t) ** 2 * p0[1] + 2 * (1 - t) * t * py + t * t * p2[1]))
    m = Image.new('L', (2 * N * S, 2 * N * S), 0)
    ImageDraw.Draw(m).polygon([((N + x) * S, (N + y) * S) for x, y in (proj(u, v) for u, v in poly)], fill=255)
    m = m.resize((2 * N, 2 * N), Image.BOX)
    return {(x - N, y - N) for y in range(2 * N) for x in range(2 * N) if m.getpixel((x, y)) >= 128}

def piece(W, lo, hi):
    # black = the white grown by 1 pixel, both cut to columns lo..hi (the open ends of the line)
    B = {(x + i, y + j) for x, y in W for i in (-1, 0, 1) for j in (-1, 0, 1)}
    return {p for p in B if lo <= p[0] <= hi}, {p for p in W if lo <= p[0] <= hi}

def openSide(d, n=12): return (-99, n) if d in (0, 3) else (-n, 99)

def makeSheet():
    pieces = [None] * 16
    for d in range(4): pieces[d] = piece(half(d), *openSide(d))
    for axis in range(2): pieces[4 + axis] = piece(half(axis) | half(axis + 2), -12, 12)
    for a in range(4): pieces[8 + a] = piece(corner(a, (a + 1) & 3), -12, 12)
    for d in range(4):
        H = headMask(d)
        back = max(abs(x) for x, y in H)
        pieces[12 + d] = piece(H | half(d ^ 2, 0, back + Ext), *openSide(d ^ 2, back + 1))
    im = Image.new('RGBA', (192, 96), (0, 0, 0, 0))
    for i, p in enumerate(pieces):
        if not p: continue
        for S, color in ((p[0], (0, 0, 0, 255)), (p[1], (255, 255, 255, 255))):
            for x, y in S: im.putpixel((i % 4 * 48 + 24 + x, i // 4 * 24 + 12 + y), color)
    return im

def tileFor(path, i):
    # the sheet slot of step i of a path of grid directions, as drawArrow in Rules.h picks it
    if i == 0: return path[0]
    if i == len(path): return 12 + path[-1]
    if path[i] == path[i - 1]: return 4 + (path[i] & 1)
    a, b = path[i - 1] ^ 2, path[i]
    return 8 + (a if (a + 1) & 3 == b else b)

def test():
    sheet = makeSheet()
    # every path lays without a seam: where two tiles overlap, their pixels agree, except under a head
    DC, DR = [1, 0, -1, 0], [0, 1, 0, -1]
    paths = [[a, b, c] for a in range(4) for b in range(4) for c in range(4) if b != a ^ 2 and c != b ^ 2]
    for path in paths:
        seen = {}
        c = r = 0
        for i in range(len(path) + 1):
            tile = slot(sheet, tileFor(path, i))
            ox, oy = (c - r) * 24, (c + r) * 12
            for y in range(24):
                for x in range(48):
                    p = tile.getpixel((x, y))
                    if p[3] < 128: continue
                    old = seen.get((ox + x, oy + y))
                    assert old is None or old == p or (i == len(path) and p[0] == 255), (path, i, x, y)
                    seen[(ox + x, oy + y)] = p
            if i < len(path): c, r = c + DC[path[i]], r + DR[path[i]]
    data, table = convert(sheet)
    assert len(table) == 14 and all(h % 8 == 0 and x + w <= 48 and y + h <= 24 for x, y, w, h, s in table)
    assert len(data) == sum(w * h // 8 * 2 * LAYERS for x, y, w, h, s in table)
    print('ok')

if __name__ == '__main__':
    if sys.argv[1:] == ['--test']: test()
    elif sys.argv[1] == '--make': makeSheet().save(sys.argv[2])
    else: main(sys.argv[1], sys.argv[2])
