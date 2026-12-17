# Turns the two 8-step unit sheets into the game's unit sheets, then tools/graysprite.py converts them.
# usage: python3 tools/unitsheet.py ALDREN_24x24.png ENEMY_24x24.png OUT_DIR   (needs Pillow)
#        python3 tools/unitsheet.py --stills SHEET_24x24.png OUT.png       the Map Builder's units.png and unitsEnemy.png
#        python3 tools/unitsheet.py --test                                runs its own check
#
# Each sheet: 19 rows (unit kinds, game order), 16 columns of 24x24: front-right steps 0-7, back-right steps 0-7.
# The left facings are their mirrors. Player 1 is the Aldren sheet, player 2 the enemy sheet.
# Writes into OUT_DIR, frames left to right, top to bottom, frame = kind * 32 + facing * 8 + step:
# - unitsA_24x24.png, unitsB_24x24.png: 8 idle steps, kinds 0-7. unitsA2, unitsB2: kinds 8-15. unitsA3, unitsB3: kinds 16-23
#   (groups of 8, so a frame number fits in a byte: frame = (kind & 7) * 32 + facing * 8 + step).
# - still/...: the same with step 0 in all 8 steps, for the units that are done.
# Facing order is the game's step order (pathDir): front-right (+column), front-left (+row),
# back-left (-column), back-right (-row).
# --stills: 4 columns front-right, back-right, front-left, back-left of step 0 (the Map Builder's layout).
import os, sys
from PIL import Image, ImageOps

S, Kinds, Steps = 24, 19, 8
Darker = {0: 0, 85: 0, 170: 85, 255: 170}   # one shade darker (tools/battleart.py uses it)

def snap(im):   # 4 grays, clear or opaque (the sheets' few dark navy pixels become black)
    im = im.convert('RGBA')
    im.putdata([(round(r / 85) * 85,) * 3 + (255,) if a >= 128 else (0, 0, 0, 0) for r, g, b, a in im.getdata()])
    return im

def load(path):
    im = snap(Image.open(path))
    if im.size != (S * Steps * 2, S * Kinds): sys.exit(f'{path} {im.size}: a unit sheet must be 384x{S * Kinds} (2 facings x 8 steps, {Kinds} kinds)')
    return im

def cell(src, kind, f, step):   # facing f's step, the left facings mirrored
    x = ((f in (2, 3)) * Steps + step) * S
    c = src.crop((x, kind * S, x + S, kind * S + S))
    return ImageOps.mirror(c) if f in (1, 2) else c

def gameSheet(src, idle):
    out = Image.new('RGBA', (S * 4 * Steps, S * Kinds), (0, 0, 0, 0))
    for kind in range(Kinds):
        for f in range(4):
            for step in range(Steps):
                out.alpha_composite(cell(src, kind, f, step if idle else 0), ((f * Steps + step) * S, kind * S))
    return out

def stills(src):
    out = Image.new('RGBA', (S * 4, S * Kinds), (0, 0, 0, 0))
    for kind in range(Kinds):
        for col, f in enumerate((0, 3, 1, 2)): out.alpha_composite(cell(src, kind, f, 0), (col * S, kind * S))
    return out

def main(aldren, enemy, outDir):
    os.makedirs(os.path.join(outDir, 'still'), exist_ok=True)
    for name, path in (('unitsA', aldren), ('unitsB', enemy)):
        src = load(path)
        for sub, idle in (('', True), ('still', False)):
            sheet, h = gameSheet(src, idle), S * 8
            for g, tag in enumerate(('', '2', '3')):   # rows past the last kind come out see-through
                sheet.crop((0, g * h, sheet.width, (g + 1) * h)).save(os.path.join(outDir, sub, name + tag + '_24x24.png'))

def test():
    src = Image.new('RGBA', (S * Steps * 2, S * Kinds), (0, 0, 0, 0))
    src.putpixel(((Steps + 2) * S + 5, S * 3 + 10), (255, 255, 255, 255))   # kind 3, back-right, step 2
    src.putpixel((5, S * 3 + 10), (85, 85, 85, 255))                         # kind 3, front-right, step 0
    a, b = gameSheet(src, True), gameSheet(src, False)
    assert a.getpixel(((3 * Steps + 2) * S + 5, 3 * S + 10)) == (255, 255, 255, 255)   # back-right step 2
    assert a.getpixel(((2 * Steps + 2) * S + 18, 3 * S + 10)) == (255, 255, 255, 255)  # back-left step 2: its mirror
    assert a.getpixel(((3 * Steps + 3) * S + 5, 3 * S + 10))[3] == 0                    # step 3 empty
    assert b.getpixel(((1 * Steps + 6) * S + 18, 3 * S + 10)) == (85, 85, 85, 255)     # still: front-left step 6 is step 0 mirrored
    assert stills(src).getpixel((2 * S + 18, 3 * S + 10)) == (85, 85, 85, 255)         # Map Builder: front-left column
    print('unitsheet: test ok')

if __name__ == '__main__':
    if sys.argv[1:] == ['--test']: test()
    elif sys.argv[1:2] == ['--stills']: stills(load(sys.argv[2])).save(sys.argv[3])
    else: main(*sys.argv[1:4])
