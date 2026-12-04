# The start screen's layers: turns Assets/Gamesprites/menus/title-NN-*-160x64.png into FX data, back to front in name order.
# usage: python3 tools/titlelayers.py FXDATA_DIR LAYER.png ...   (needs Pillow; run.sh runs it on each build)
#        python3 tools/titlelayers.py --test                  runs its own check
#
# Each layer is a see-through picture of the whole 160x64 scene, the screen shows the middle 128 columns.
# It is cut to its pixels (whole pages of 8 rows). A layer without see-through pixels has no mask.
# A layer with few pixels over a large area is kept as a list of its pixels instead (kind 2): drawing it
# as a picture cost more than 1 ms per layer. Each pixel is 2 bytes: x, then y * 4 + shade. 0xFF ends the list.
# Output: titleLayers.txt (FX data, pictures with 2 frames, one per gray layer) and titleLayers.h
# (place in the scene, size, start in titleLayers, kind: 0 no mask, 1 mask, 2 pixel list).
import os, sys
from PIL import Image
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from graysprite import shade, lit, LAYERS

def convert(im):
    im = im.convert('RGBA')
    box = im.split()[3].point(lambda a: 255 if a >= 128 else 0).getbbox()
    assert box, 'title layer is empty'
    y0 = box[1] // 8 * 8
    h = (box[3] - y0 + 7) // 8 * 8
    masked = any(im.getpixel((x, y))[3] < 128 for y in range(y0, y0 + h) for x in range(box[0], box[2])
                 if y < im.height)
    points = [(x, y) for y in range(im.height) for x in range(im.width) if im.getpixel((x, y))[3] >= 128]
    if len(points) * 4 < (box[2] - box[0]) * h // 8:
        data = [v for x, y in points for v in (x, y * 4 + shade(*im.getpixel((x, y))[:3]))] + [0, 0xFF]
        return (box[0], y0, box[2] - box[0], h, 2), data
    data = []
    for layer in range(LAYERS):
        for page in range(h // 8):
            for x in range(box[0], box[2]):
                pixels = mask = 0
                for bit in range(8):
                    y = y0 + page * 8 + bit
                    if y >= im.height: continue
                    r, g, b, a = im.getpixel((x, y))
                    if a < 128: continue
                    mask |= 1 << bit
                    if lit(shade(r, g, b), layer): pixels |= 1 << bit
                data += [pixels, mask] if masked else [pixels]
    return (box[0], y0, box[2] - box[0], h, int(masked)), data

def main(fxDir, files):
    data, table = [], []
    for f in files:
        (x, y, w, h, masked), d = convert(Image.open(f))
        table.append((x, y, w, h, len(data), masked, os.path.basename(f)))
        data += d
    with open(os.path.join(fxDir, 'titleLayers.txt'), 'w') as f:
        f.write('// The start screen\'s layers. Made from Assets/Gamesprites/menus/title-NN-*.png\n'
                '// with tools/titlelayers.py. Do not edit. Each layer cut to its pixels, see titleLayers.h.\n'
                'titleLayers = uint8_t\n%s\n' %
                ',\n'.join(', '.join('0x%02x' % v for v in data[i:i + 32]) for i in range(0, len(data), 32)))
    with open(os.path.join(fxDir, 'titleLayers.h'), 'w') as f:
        f.write('// Made by tools/titlelayers.py. Do not edit.\n'
                '// The start screen\'s layers in titleLayers on the FX chip, back to front: place in the 160x64 scene,\n'
                '// size, start in titleLayers, kind (0 no mask, 1 mask, 2 pixel list).\n'
                'struct AWTitleLayer { uint8_t x, y, w, h; uint16_t start; uint8_t kind; };\n'
                'constexpr uint8_t TitleLayers = %d;\n'
                'const AWTitleLayer titleTable[] PROGMEM = {\n%s\n};\n' %
                (len(table), '\n'.join('  { %d, %d, %d, %d, %d, %d },   // %s' % t for t in table)))
    print('title layers:', len(data), 'bytes')

def test():
    im = Image.new('RGBA', (160, 64), (0, 0, 0, 0))
    im.putpixel((5, 10), (255, 255, 255, 255))
    (x, y, w, h, kind), d = convert(im)
    assert (x, y, w, h, kind) == (5, 8, 1, 8, 1) and d == [4, 4, 4, 4], (x, y, w, h, kind, d)
    im.putpixel((150, 60), (85, 85, 85, 255))   # 2 pixels far apart: a pixel list
    (x, y, w, h, kind), d = convert(im)
    assert kind == 2 and d == [5, 10 * 4 + 3, 150, 60 * 4 + 1, 0, 0xFF], (kind, d)
    (x, y, w, h, masked), d = convert(Image.new('RGBA', (160, 64), (85, 85, 85, 255)))
    assert (x, y, w, h, masked) == (0, 0, 160, 64, 0) and len(d) == 160 * 8 * 2 and d[0] == 255 and d[-1] == 0
    print('ok')

if __name__ == '__main__':
    test() if sys.argv[1] == '--test' else main(sys.argv[1], sys.argv[2:])
