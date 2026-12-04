# The continent of story mode with the battle map's sun glints on its sea, baked once per wave step.
#   python3 tools/continentwater.py CONTINENT.png OUT.png    (run.sh runs it, then graysprite.py on OUT.png)
#   python3 tools/continentwater.py --test
# OUT.png holds Steps copies of the continent one under the other, so in frames of 128x128 step s is frames
# s * 8 to s * 8 + 7 (drawStory). Water: light gray areas of at least MinWater pixels (the sea and the lakes,
# not the light gray of land or clouds), its pixels without dark gray or black around them (not the striped land
# outside the story, light gray rows and dark gray dots, nor the pixel along a coast line). Glints as mapconv.py's, every other step.
import os, sys
from PIL import Image
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from mapconv import glintsAt, cell, WaveSteps, LG, WH
DG, BK = (85, 85, 85, 255), (0, 0, 0, 255)

Steps, MinWater = 8, 120

def waterPixels(im):
    w, h = im.size; p = im.load(); seen = set(); water = []
    def wet(x, y):   # light gray without dark gray or black around it (the striped land has dark gray next to every
                     # pixel, and land patches of light gray hang on the sea through gaps in their black lines)
        return p[x, y] == LG and not any(0 <= x + a < w and 0 <= y + b < h and p[x + a, y + b] in (DG, BK)
                                         for a in (-1, 0, 1) for b in (-1, 0, 1))
    for y0 in range(h):
        for x0 in range(w):
            if (x0, y0) in seen or not wet(x0, y0): continue
            area, todo = [], [(x0, y0)]; seen.add((x0, y0))
            while todo:
                x, y = todo.pop(); area.append((x, y))
                for a, b in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                    q = (x + a, y + b)
                    if 0 <= q[0] < w and 0 <= q[1] < h and q not in seen and wet(*q):
                        seen.add(q); todo.append(q)
            if len(area) >= MinWater: water += area
    return water

def bake(im):
    im = im.convert('RGBA'); w, h = im.size; water = waterPixels(im)
    out = Image.new('RGBA', (w, h * Steps))
    for s in range(Steps):
        lit, step = glintsAt(s * WaveSteps // Steps), im.copy()
        for x, y in water:
            if cell(x, y) in lit: step.putpixel((x, y), WH)
        out.paste(step, (0, h * s))
    return out

if __name__ == '__main__':
    if sys.argv[1:] == ['--test']:
        sea = Image.new('RGBA', (96, 48), LG)
        for x in range(10): sea.putpixel((x, 0), (0, 0, 0, 255))   # land: never lit
        out = bake(sea)
        assert out.size == (96, 48 * Steps)
        lit = [sum(out.getpixel((x, y + 48 * s)) == WH for x in range(96) for y in range(48)) for s in range(Steps)]
        assert lit[0] > 0 and len(set(lit)) > 1, lit   # glints there and changing
        assert all(out.getpixel((x, 0))[0] == 0 for x in range(10))
        small = Image.new('RGBA', (10, 10), LG)
        assert bake(small).getcolors() == [(100 * Steps, LG)]   # too small to be water
        stripes = Image.new('RGBA', (40, 40), LG)
        for y in range(0, 40, 2):
            for x in range(0, 40, 2): stripes.putpixel((x, y), DG)
        assert bake(stripes).getcolors() == [(400 * Steps, DG), (1200 * Steps, LG)]   # striped land: no glints
        print('continentwater: ok')
    else:
        bake(Image.open(sys.argv[1])).save(sys.argv[2])
