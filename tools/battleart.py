# The battle scene's unit sheet for the game.
# usage: python3 tools/battleart.py BATTLEUNITS_48x48.png OUT_DIR [ENEMY_48x48.png]   (needs Pillow)
#        python3 tools/battleart.py --test                         runs its own check
#
# BATTLEUNITS_48x48.png: 16 rows (unit kinds, game order), one 48x48 side view facing right each.
# A unit stands on the cell's bottom row and has its own size inside the cell (soldiers about 32x32,
# tanks about 48x36, big units, planes and ships up to 48x48). Planes sit higher in their cell.
# Writes OUT_DIR/battleUnits_48x48.png, 16 columns x 8 rows, frame = side * 32 + left * 16 + kind (+ 64: under a dark gray checker,
# the shop's unit the player can not pay):
# player 1 as drawn, player 2 one shade darker, each facing right (left half of the scene) and
# mirrored facing left (right half). With ENEMY_48x48.png (same layout, user 2026-12-01) player 2 comes from it as drawn,
# not darker, and a kind without a picture there takes player 1's. Every unit gets a 1 pixel black ring around it (user, 2026-11-29: units stand
# out from the background, white at first, black since 2026-12-01), added after the darkening, and a white ring outside the
# black one: the bad guys since 2026-12-02, the good guys too since 2026-12-03 (user). The art leaves 2 free pixels around
# each unit for the two rings.
import os, sys
from PIL import Image
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from unitsheet import Darker, Kinds, snap

S = 48
G = lambda v: (v, v, v, 255)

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

def gameSheet(src, enemy=None):
    out = Image.new('RGBA', (S * Kinds, S * 4), (0, 0, 0, 0))
    for kind in range(Kinds):
        cell = src.crop((0, kind * S, S, kind * S + S))
        for side in range(2):
            c = cell.copy()
            if side and enemy:
                e = enemy.crop((0, kind * S, S, kind * S + S))
                if e.getbbox(): c = e
            elif side: c.putdata([(Darker[r],) * 3 + (a,) if a >= 128 else (0, 0, 0, 0) for r, g, b, a in c.getdata()])
            c = ring(ring(c), (255, 255, 255, 255))
            for left in range(2):
                out.alpha_composite(c.transpose(Image.FLIP_LEFT_RIGHT) if left else c, (kind * S, (side * 2 + left) * S))
    # rows 4-7, frame + 64: the same with a dark gray checker on the unit's own pixels (the shop: a unit the player can not pay)
    dim = out.crop((0, 0, S * Kinds, S * 4))
    px = dim.load()
    for y in range(dim.height):
        for x in range(dim.width):
            if px[x, y][3] >= 128 and (x + y) & 1: px[x, y] = (85, 85, 85, 255)
    full = Image.new('RGBA', (S * Kinds, S * 8), (0, 0, 0, 0)); full.paste(out, (0, 0)); full.paste(dim, (0, S * 4))
    return full

def main(src, outDir, enemy=None):
    src = snap(Image.open(src))
    enemy = enemy and snap(Image.open(enemy))
    for im in (src, enemy):
        if im and im.size != (S, S * Kinds): sys.exit(f'{im.size}: a battle unit sheet must be 48x768 (16 kinds facing right)')
    os.makedirs(outDir, exist_ok=True)
    gameSheet(src, enemy).save(os.path.join(outDir, 'battleUnits_48x48.png'))

def test():
    src = Image.new('RGBA', (S, S * Kinds), (0, 0, 0, 0))
    src.putpixel((5, S * 3 + 10), (255, 255, 255, 255))   # kind 3
    out = gameSheet(src)
    assert out.getpixel((3 * S + 5, 10)) == (255, 255, 255, 255)              # player 1, facing right
    assert out.getpixel((3 * S + S - 1 - 5, S + 10)) == (255, 255, 255, 255)  # player 1, mirrored
    assert out.getpixel((3 * S + 5, 2 * S + 10)) == (170, 170, 170, 255)      # player 2, darker
    assert out.getpixel((3 * S + S - 1 - 5, 3 * S + 10)) == (170, 170, 170, 255)
    assert out.getpixel((3 * S + 6, 2 * S + 10)) == (0, 0, 0, 255)              # black ring, also for player 2
    assert out.getpixel((3 * S + 7, 2 * S + 10)) == (255, 255, 255, 255)      # player 2: a white ring outside the black one
    assert out.getpixel((3 * S + 6, 10)) == (0, 0, 0, 255)                     # player 1: the same two rings
    assert out.getpixel((3 * S + 7, 10)) == (255, 255, 255, 255) and out.getpixel((3 * S + 8, 10))[3] == 0
    assert out.getpixel((3 * S + 6, 11)) == (255, 255, 255, 255)              # the black ring skips the diagonal, the white one fills it
    assert out.getpixel((3 * S + 5, 4 * S + 10)) == (85, 85, 85, 255)          # + 64: the checker (5 + 10 is odd)
    enemy = Image.new('RGBA', (S, S * Kinds), (0, 0, 0, 0))
    enemy.putpixel((7, S * 4 + 10), (255, 255, 255, 255))   # kind 4 drawn for the enemy, kind 3 not
    out = gameSheet(src, enemy)
    assert out.getpixel((4 * S + 7, 2 * S + 10)) == (255, 255, 255, 255)      # enemy sheet, as drawn
    assert out.getpixel((3 * S + 5, 2 * S + 10)) == (255, 255, 255, 255)      # no enemy picture: player 1's, not darker
    print('battleart: test ok')

if __name__ == '__main__':
    if sys.argv[1:] == ['--test']: test()
    else: main(*sys.argv[1:4])
