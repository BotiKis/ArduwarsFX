# The battle scene's unit sheet for the game.
# usage: python3 tools/battleart.py BATTLEUNITS_48x48.png OUT_DIR [ENEMY_48x48.png]   (needs Pillow)
#        python3 tools/battleart.py --test                         runs its own check
#
# BATTLEUNITS_48x48.png: 19 rows (unit kinds, game order), one 48x48 side view facing right each.
# A unit stands on the cell's bottom row and has its own size inside the cell (soldiers about 32x32,
# tanks about 48x36, big units, planes and ships up to 48x48). Planes sit higher in their cell.
# Writes OUT_DIR/battleUnits_48x48.png, 19 columns x 20 rows, frame = block * 76 + side * 38 + left * 19 + kind: block 0
# under a dark gray checker (the shop's unit the player can not pay), blocks 1-4 the idle steps (the shop draws block 1):
# player 1 as drawn, player 2 one shade darker, each facing right (left half of the scene) and
# mirrored facing left (right half). With ENEMY_48x48.png (same layout, user 2026-12-01) player 2 comes from it as drawn,
# not darker, and a kind without a picture there takes player 1's. Every unit gets a 1 pixel black ring around it (user, 2026-11-29: units stand
# out from the background, white at first, black since 2026-12-01), added after the darkening, and a white ring outside the
# black one: the bad guys since 2026-12-02, the good guys too since 2026-12-03 (user). The art leaves 2 free pixels around
# each unit for the two rings.
# Every unit moves in a 4 step idle loop (user, 2026-12-16), made here from its one picture: soldiers breathe, wheels and
# tracks turn under a bobbing hull, rotors spin, planes float and tip, ships rock. MOVES says how, in cell pixels: redraw a
# unit much differently and its numbers need a look.
# Ships (both armies) sit in dark water with white foam and spray at the bow, drawn over the hull (user, 2026-12-16).
import math, os, sys
from PIL import Image
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from unitsheet import Darker, Kinds, snap

S = 48
G = lambda v: (v, v, v, 255)
Ships = 14   # the first ship kind (FirstShip in Match.h)
ShipEnd = 18 # one past the last ship: kind 18, the Bulwark, walks
Dip = 5      # rows the Lander's cell carries under water
ShipDip = 0  # the other hulls show whole, only the keel row is under water (user, 2026-12-16: the water was too high)
ShipLift = 2 # and they sit this much higher, so the water stays clear of the cell's bottom
Lander = 16  # a small blunt boat: no spray at the bow (user, 2026-12-16)
Swell = (0, 0, 0, 1, 1, 1, 0, 0, 0, -1, -1, -1)

def ring(c, color=(0, 0, 0, 255)):
    # see-through pixels next to the unit turn black (or the given color)
    w, h = c.size
    s = c.load()
    out = c.copy()
    o = out.load()
    for y in range(h):
        for x in range(w):
            if s[x, y][3] == 0 and any(0 <= x + dx < w and 0 <= y + dy < h and s[x + dx, y + dy][3]
                                       for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1))):
                o[x, y] = color
    return out

Steps = 4
Bob = (0, 0, 1, 1)     # hulls, bodies and ships
Nod = (0, 1, 2, 1)     # heads lead the body; planes and helicopters float; gun barrels rise
Tip = (0, 1, 0, -1)    # planes tip nose up and down
K, D, L, W = G(0), G(85), G(170), G(255)

# Per (army, kind) of the kinds that walk or fly (not the ships 14-17); army 1 is the enemy's own picture.
# foot: neck row, head from x, head to x, first leg row, from this x on the gun hangs over the legs
# car: hull line (row at x 4, lowest row), wheels (x, y, radius), track (points along its bottom), barrel (from x, to row, tip x)
# heli: the old rotor goes above this line (x, row), then rotors (hub x, hub y, length)
# plane: how much it tips
def foot(neck, x0, x1, legs=36, gun=99): return ('foot', neck, x0, x1, legs, gun)
def car(top, deep, wheels=(), track=(), barrel=None): return ('car', top, deep, wheels, track, barrel)
def wheelsAt(*w): return w
MOVES = {
    (0, 0): foot(24, 15, 27), (1, 0): foot(24, 15, 27, gun=28),
    (0, 1): foot(23, 14, 27), (1, 1): foot(24, 16, 27, gun=28),
    (0, 2): foot(23, 12, 23), (1, 2): foot(25, 8, 19, 37, gun=23),
    (0, 3): car(33, 38, wheelsAt((11, 37.5, 4.2), (39, 38, 3.8), (26, 41, 4.8))),
    (1, 3): car(34, 38, wheelsAt((10, 39, 4.2), (36.5, 39.5, 3.8), (27, 41, 4.8))),
    (0, 4): car(33, 38, wheelsAt((12, 38, 4.2), (37.5, 38.5, 3.6), (26, 41, 4.8))),
    (1, 4): car(33, 38, wheelsAt((10, 37, 4.2), (37, 39, 3.8), (24.5, 41, 4.6))),
    (0, 5): car(31, 40, wheelsAt((39, 39, 3.6), (8, 35.5, 4), (13, 37.5, 4.2), (19, 39.5, 4.5), (26, 41, 4.8))),
    (1, 5): car(33, 42, wheelsAt((8, 36, 2.6), (12, 38.5, 2.8), (16, 40.5, 2.8), (21, 42, 3)),
                ((5, 37), (9, 42), (15, 45), (22, 46), (27, 45))),
    (0, 6): car(34, 40, track=((4, 38), (10, 42), (18, 45), (26, 45), (31, 42), (37, 41), (43, 39))),
    (1, 6): car(33, 40, wheelsAt((9, 38, 2.8), (14, 40, 2.8), (19, 41.5, 3)),
                ((5, 39), (10, 43), (17, 45), (25, 45), (32, 43), (40, 40))),
    (0, 7): car(48, 48, barrel=(32, 22, 43)),   # towed: only the barrel moves
    (1, 7): car(33, 40, track=((5, 38), (11, 42), (17, 45), (26, 46), (33, 43), (42, 39)), barrel=(29, 18, 45)),
    (0, 8): car(33, 38, wheelsAt((12, 37.5, 4.2), (39.5, 38.5, 3.8), (28.5, 41, 4.6))),
    (1, 8): car(35, 39, wheelsAt((9.5, 40, 4), (39, 40, 3.8), (32, 40.5, 4), (17, 41.5, 4.2))),
    (0, 9): car(32, 38, wheelsAt((10, 37, 4), (38, 39, 3.6), (16, 38, 3.8), (25, 41, 4.8))),
    (1, 9): car(34, 40, wheelsAt((10, 38.5, 2.8), (15, 40.5, 2.8), (20, 41.5, 3)),
                ((5, 39), (11, 43), (19, 45), (27, 46), (34, 43), (41, 40))),
    (0, 10): ('heli', ((0, 0), (12, 0), (13, 21), (18, 21), (19, 18), (23, 18), (24, 15), (27, 15), (28, 19), (47, 19)),
              ((25.5, 15, 17),)),
    (1, 10): ('heli', ((0, 0), (8, 0), (9, 21), (19, 21), (20, 20), (27, 20), (28, 23), (47, 23)), ((24, 19, 19),)),
    (0, 11): ('plane', 0.07), (1, 11): ('plane', 0.07),
    (0, 12): ('plane', 0.045), (1, 12): ('plane', 0.045),
    (0, 18): foot(23, 14, 27), (1, 18): foot(24, 16, 27, gun=28),   # the Bulwark, as the Mech until its own art is in
    (0, 13): ('heli', ((0, 15), (8, 15), (9, 20), (19, 20), (20, 16), (32, 16), (33, 20), (47, 20)),
              ((13, 13, 11), (34, 13, 12))),
    (1, 13): ('heli', ((0, 15), (5, 15), (6, 12), (15, 12), (16, 22), (30, 22), (31, 21), (36, 21), (37, 24), (47, 24)),
              ((12, 11, 11), (34, 20, 12))),
}

def part(c, keep):
    out = Image.new('RGBA', (S, S), (0, 0, 0, 0))
    px, to = c.load(), out.load()
    for y in range(S):
        for x in range(S):
            if keep(x, y): to[x, y] = px[x, y]
    return out

def stack(*layers):   # (picture, pixels down), back to front
    out = Image.new('RGBA', (S, S), (0, 0, 0, 0))
    for p, dy in layers: out.alpha_composite(p.transform((S, S), Image.AFFINE, (1, 0, 0, 0, 1, -dy)))
    return out

def put(c, x, y, col):
    if 0 <= x < S and 0 <= y < S: c.putpixel((x, y), col)

def line(c, x0, y0, x1, y1, col):
    n = max(1, int(2 * max(abs(x1 - x0), abs(y1 - y0))))
    for i in range(n + 1): put(c, int(x0 + (x1 - x0) * i / n + .5), int(y0 + (y1 - y0) * i / n + .5), col)

def wheel(c, cx, cy, r, f):   # a black tire with two light rivets going round, an eighth turn a step
    for y in range(S):
        for x in range(S):
            d = math.hypot((x - cx) / 0.85, y - cy)
            if d <= r: put(c, x, y, K if d > r - 1.3 else D)
    for turn in (0, math.pi):
        a = turn + f * math.pi / Steps
        put(c, round(cx + (r - 2) * 0.85 * math.cos(a)), round(cy + (r - 2) * math.sin(a)), L)
    put(c, round(cx), round(cy), K)

def links(c, path, f):   # 2 light, 2 black along the track's bottom, a pixel further each step
    s = 0.0
    for (x0, y0), (x1, y1) in zip(path, path[1:]):
        n = math.hypot(x1 - x0, y1 - y0)
        for i in range(int(n * 2)):
            t = i / (n * 2)
            x, y = round(x0 + (x1 - x0) * t), round(y0 + (y1 - y0) * t)
            col = L if int(s + i / 2 + f) % 4 < 2 else K
            put(c, x, y, col); put(c, x, y - 1, col)
        s += n

def move(c, how, f):   # step f of the loop for the picture c (no rings yet)
    if how[0] == 'foot':
        _, neck, x0, x1, leg, gun = how
        head = lambda x, y: y < neck and x0 <= x <= x1
        legs = lambda x, y: y >= leg and not (x >= gun and y < 40)
        return stack((part(c, legs), 0), (part(c, lambda x, y: not head(x, y) and not legs(x, y)), Bob[f]), (part(c, head), Nod[f]))
    if how[0] == 'plane':
        out = Image.new('RGBA', (S, S), (0, 0, 0, 0))
        for x in range(S):
            out.alpha_composite(c.crop((x, 0, x + 1, S)), (x, max(0, round((x - 24) * how[1] * Tip[f]) + Nod[f])))
        return out
    if how[0] == 'heli':
        _, cut, rotors = how
        def top(x):
            for (x0, y0), (x1, y1) in zip(cut, cut[1:]):
                if x0 <= x <= x1: return y0 + (y1 - y0) * (x - x0) / max(1, x1 - x0)
            return cut[-1][1]
        out = part(c, lambda x, y: y >= top(x))
        for hx, hy, r in rotors:   # two crossed blades, flat, a quarter of their angle a step
            line(out, hx, hy, hx, hy + 4, D)
            for blade in range(4):
                a = (blade + f / Steps) * math.pi / 2 + .2
                line(out, hx, hy, hx + r * math.cos(a), hy + r * .24 * math.sin(a), D)
                put(out, round(hx + r * math.cos(a)), round(hy + r * .24 * math.sin(a)), W)
        return stack((out, Nod[f]))
    _, top, deep, wheels, track, barrel = how
    hull = lambda x, y: y < min(deep, top + (x - 4) * 0.36) + 1
    body = part(c, hull)
    if barrel:   # it rises from its root
        bx, by, tip = barrel
        gun = lambda x, y: x >= bx and y <= by
        raised = part(body, lambda x, y: not gun(x, y))
        for x in range(bx, S):
            raised.alpha_composite(part(body, gun).crop((x, Nod[f], x + 1, S)), (x, Nod[f] - round(Nod[f] * min(1, (x - bx) / (tip - bx)))) )
        body = raised
    out = stack((part(c, lambda x, y: not hull(x, y)), 0), (body, Bob[f] if wheels or track else 0))
    for w in wheels: wheel(out, *w, f)
    if track: links(out, track, f)
    return out

def water(c, art, f, spray=True, dip=Dip):
    # The ship c (facing right, rings on) goes into the water: everything below a swelling line that follows the keel
    # is cut off, then dark water and foam. `art` is the same ship without rings, not rocked. The swell runs on with f.
    a = art.load()
    x0, _, x1, _ = art.getbbox()
    pa, pb = x0 + (x1 - x0) // 4, x0 + (x1 - x0) * 3 // 4
    ya, yb = (max(y for y in range(S) if a[x, y][3] >= 128) for x in (pa, pb))   # the keel
    px = c.load()
    for x in range(max(0, x0 - 3), min(S, x1 + 3)):
        u = x + 3 * f   # the swell is 12 long: 4 steps make one wave
        y = round(ya + (yb - ya) * (min(max(x, x0), x1 - 1) - pa) / (pb - pa)) - dip + Swell[u % 12]
        for yy in range(y, S): px[x, yy] = (0, 0, 0, 0)
        rows = {0: 255, 1: 255 if u % 5 < 3 else 85, 2: 85, 3: 85}   # row below the line: shade
        if u % 2: rows[-1] = 85
        if x0 - 2 < x < x1 + 1: rows[4], rows[5] = 85 if u % 2 else 170, 170
        bow = x - (x1 - 10)
        if spray and 0 <= bow < 10:   # spray at the bow
            for k in range(1, 1 + min(bow, 10 - bow)): rows[-k] = 255 if (x + k + f) % 3 else 170
        for dy, v in rows.items():
            if 0 <= y + dy < S: px[x, y + dy] = G(v)

def gameSheet(src, enemy=None):
    steps = [Image.new('RGBA', (S * Kinds, S * 4), (0, 0, 0, 0)) for f in range(Steps)]
    for kind in range(Kinds):
        cell = src.crop((0, kind * S, S, kind * S + S))
        for side in range(2):
            c, army = cell, 0
            if side and enemy:
                e = enemy.crop((0, kind * S, S, kind * S + S))
                if e.getbbox(): c, army = e, 1
            elif side:
                c = c.copy()
                c.putdata([(Darker[r],) * 3 + (a,) if a >= 128 else (0, 0, 0, 0) for r, g, b, a in c.getdata()])
            if Ships <= kind < ShipEnd and kind != Lander: c = stack((c, -ShipLift))
            for f, out in enumerate(steps):
                art = c
                if c.getbbox():
                    art = stack((c, Bob[f])) if Ships <= kind < ShipEnd else move(c, MOVES[army, kind], f)
                p = ring(ring(art), (255, 255, 255, 255))
                if Ships <= kind < ShipEnd and c.getbbox(): water(p, c, f, kind != Lander, Dip if kind == Lander else ShipDip)
                for left in range(2):
                    out.alpha_composite(p.transpose(Image.FLIP_LEFT_RIGHT) if left else p, (kind * S, (side * 2 + left) * S))
    # rows 0-3: step 0 with a dark gray checker on the unit's own pixels (the shop: a unit the player can not pay)
    dim = steps[0].copy()
    px = dim.load()
    for y in range(dim.height):
        for x in range(dim.width):
            if px[x, y][3] >= 128 and (x + y) & 1: px[x, y] = (85, 85, 85, 255)
    blocks = [dim] + steps
    full = Image.new('RGBA', (S * Kinds, S * 4 * len(blocks)), (0, 0, 0, 0))
    for i, b in enumerate(blocks): full.paste(b, (0, S * 4 * i))
    return full

def main(src, outDir, enemy=None):
    src = snap(Image.open(src))
    enemy = enemy and snap(Image.open(enemy))
    for im in (src, enemy):
        if im and im.size != (S, S * Kinds): sys.exit(f'{im.size}: a battle unit sheet must be 48x{S * Kinds} ({Kinds} kinds facing right)')
    os.makedirs(outDir, exist_ok=True)
    gameSheet(src, enemy).save(os.path.join(outDir, 'battleUnits_48x48.png'))

def test():
    src = Image.new('RGBA', (S, S * Kinds), (0, 0, 0, 0))
    src.putpixel((5, S * 3 + 10), (255, 255, 255, 255))   # kind 3
    def frames(*a):   # steps and checker apart: the checker block first, then step 0 from row 0
        full = gameSheet(*a)
        dim, rest = full.crop((0, 0, full.width, S * 4)), full.crop((0, S * 4, full.width, full.height))
        return full, dim, rest
    _, dim, out = frames(src)
    assert out.getpixel((3 * S + 5, 10)) == (255, 255, 255, 255)              # player 1, facing right
    assert out.getpixel((3 * S + S - 1 - 5, S + 10)) == (255, 255, 255, 255)  # player 1, mirrored
    assert out.getpixel((3 * S + 5, 2 * S + 10)) == (170, 170, 170, 255)      # player 2, darker
    assert out.getpixel((3 * S + S - 1 - 5, 3 * S + 10)) == (170, 170, 170, 255)
    assert out.getpixel((3 * S + 6, 2 * S + 10)) == (0, 0, 0, 255)              # black ring, also for player 2
    assert out.getpixel((3 * S + 7, 2 * S + 10)) == (255, 255, 255, 255)      # player 2: a white ring outside the black one
    assert out.getpixel((3 * S + 6, 10)) == (0, 0, 0, 255)                     # player 1: the same two rings
    assert out.getpixel((3 * S + 7, 10)) == (255, 255, 255, 255) and out.getpixel((3 * S + 8, 10))[3] == 0
    assert out.getpixel((3 * S + 6, 11)) == (255, 255, 255, 255)              # the black ring skips the diagonal, the white one fills it
    assert dim.getpixel((3 * S + 5, 10)) == (85, 85, 85, 255)                   # the checker (5 + 10 is odd)
    enemy = Image.new('RGBA', (S, S * Kinds), (0, 0, 0, 0))
    enemy.putpixel((7, S * 4 + 10), (255, 255, 255, 255))   # kind 4 drawn for the enemy, kind 3 not
    _, _, out = frames(src, enemy)
    ship = Image.new('RGBA', (S, S * Kinds), (0, 0, 0, 0))
    for kind in (Ships - 1, Ships): ship.paste(G(170), (8, kind * S + 20, 40, kind * S + 46))   # a block as land unit and as ship
    full, _, wet = frames(ship)
    assert wet.getpixel(((Ships - 1) * S + 20, 46)) == (0, 0, 0, 255)          # land unit: its ring under it
    assert wet.getpixel((Ships * S + 20, 46)) == G(85)                         # ship: water over the hull
    assert wet.getpixel((Ships * S + 20, 43)) == (255, 255, 255, 255)          # foam on the line
    assert wet.getpixel((Ships * S + 20, 30)) == G(170)
    assert full.height == S * 4 * (Steps + 1)
    step = lambda n: wet.crop((Ships * S, S * 4 * n, Ships * S + S, S * 4 * n + S))   # step n of the ship
    assert step(0).tobytes() != step(1).tobytes()                              # it moves
    assert out.getpixel((4 * S + 7, 2 * S + 10)) == (255, 255, 255, 255)      # enemy sheet, as drawn
    assert out.getpixel((3 * S + 5, 2 * S + 10)) == (255, 255, 255, 255)      # no enemy picture: player 1's, not darker
    print('battleart: test ok')

if __name__ == '__main__':
    if sys.argv[1:] == ['--test']: test()
    else: main(*sys.argv[1:4])
