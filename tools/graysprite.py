# Converts 4-shade art into FX data for the grayscale game.
# usage: python3 tools/graysprite.py ART.png OUT.txt   (needs Pillow)
#   python3 tools/graysprite.py --done ART.png OUT.txt  the same art with a dark gray checker, named ...Done
#   python3 tools/graysprite.py --mask ART.png OUT.txt  always with a mask, also for art without see-through pixels
#   python3 tools/graysprite.py --blink ART.png OUT.txt the frames, then the same with black and white swapped
#   python3 tools/graysprite.py --test                runs its own check
#
# The file name gives the name and the frame size, like the FX data tool:
# graytest_32x40.png is the picture "graytest", frames of 32x40 pixels,
# read left to right, top to bottom. Without a size the whole picture is one frame.
#
# Shades: black, dark gray, light gray, white. Each pixel takes the nearest
# by brightness (0, 85, 170, 255). See-through pixels (alpha below 128) are
# left out: then a mask byte follows each picture byte, draw with MODE_PLUSMASKFX.
#
# ArduboyG shows a picture in 2 layers (mode L4_Contrast): layer 0 at half
# brightness, layer 1 at full brightness. Dark gray is lit in layer 0 only,
# light gray in layer 1 only, white in both.
# Each frame is stored as 2 frames, one per layer: draw frame*2 + currentPlane().
import os, re, sys
from PIL import Image

LAYERS = 2

def lit(s, layer):
    # shade 0-3 in layer 0 or 1: the shade's bit of that layer
    return s >> layer & 1

def shade(r, g, b):
    # brightness 0-255 to the nearest shade 0-3
    return ((r * 299 + g * 587 + b * 114) // 1000 * 3 + 127) // 255

def convert(im, fw, fh, mask=False):
    im = im.convert('RGBA')
    masked = mask or any(p[3] < 128 for p in im.getdata())
    data = []
    for fy in range(0, im.height - fh + 1, fh):
        for fx in range(0, im.width - fw + 1, fw):
            for layer in range(LAYERS):
                # per 8-row page, one byte per column, top pixel in bit 0
                for page in range((fh + 7) // 8):
                    for x in range(fw):
                        pixels = mask = 0
                        for bit in range(8):
                            y = page * 8 + bit
                            if y >= fh: continue
                            r, g, b, a = im.getpixel((fx + x, fy + y))
                            if a < 128: continue
                            mask |= 1 << bit
                            if lit(shade(r, g, b), layer): pixels |= 1 << bit
                        data.append(pixels)
                        if masked: data.append(mask)
    return data, masked

def done(im):
    # units that are done for the turn: every other pixel lighter than dark gray turns dark gray
    im = im.convert('RGBA')
    for y in range(im.height):
        for x in range(im.width):
            r, g, b, a = im.getpixel((x, y))
            if a >= 128 and (x + y) % 2 == 0 and shade(r, g, b) > 1: im.putpixel((x, y), (85, 85, 85, 255))
    return im

def blink(im):
    # the frames, then a copy below with black and white swapped (the map cursor's blink)
    im = im.convert('RGBA')
    out = Image.new('RGBA', (im.width, im.height * 2))
    out.paste(im, (0, 0))
    out.paste(im.point(lambda v: 255 - v if v in (0, 255) else v).convert('RGB'), (0, im.height), im)
    return out

def main(art, out, isDone=False, mask=False, isBlink=False):
    base = os.path.splitext(os.path.basename(art))[0]
    m = re.match(r'(.+?)_(\d+)x(\d+)$', base)
    im = Image.open(art)
    name, fw, fh = (m.group(1), int(m.group(2)), int(m.group(3))) if m else (base, im.width, im.height)
    if isDone: im, name = done(im), name + 'Done'
    if isBlink: im = blink(im)
    if fh % 8: sys.exit('%s: frame height %d must be a multiple of 8 (SpritesU draws whole 8-row pages)' % (art, fh))
    data, masked = convert(im, fw, fh, mask)
    rows = [', '.join('0x%02x' % b for b in data[i:i + 32]) for i in range(0, len(data), 32)]
    with open(out, 'w') as f:
        f.write('// %s in 4 shades. Made from %s with tools/graysprite.py.\n'
                '// Do not edit. %d frames per picture, one per gray layer%s.\n'
                % (name, os.path.basename(art), LAYERS, ', with mask' if masked else '') +
                'uint16_t %s = %d, %d\nuint8_t\n' % (name, fw, fh) + ',\n'.join(rows) + '\n')
    print('wrote', out, len(data) + 4, 'bytes')

def test():
    # 4 opaque pixels in a column, one of each shade, and one see-through pixel
    im = Image.new('RGBA', (1, 5))
    for y, v in enumerate((0, 85, 170, 255)): im.putpixel((0, y), (v, v, v, 255))
    im.putpixel((0, 4), (255, 255, 255, 0))
    data, masked = convert(im, 1, 5)
    assert masked
    # (pixels, mask) per layer: layer 0 lights dark gray and white (rows 1 and 3), layer 1 light gray and white (rows 2-3)
    assert data == [0b1010, 0b1111, 0b1100, 0b1111], data
    # done(): white and light gray get the checker, dark gray, black and see-through stay
    im = Image.new('RGBA', (2, 2), (255, 255, 255, 255))
    im.putpixel((1, 1), (0, 0, 0, 255))
    d = done(im)
    assert [d.getpixel(p)[0] for p in ((0, 0), (1, 0), (0, 1), (1, 1))] == [85, 255, 255, 0]
    # --mask: opaque art gets a full mask
    assert convert(Image.new('RGBA', (1, 1), (255, 255, 255, 255)), 1, 1, True) == ([1, 1, 1, 1], True)
    # --blink: black and white swap in the copy below, see-through stays
    im = Image.new('RGBA', (3, 1), (0, 0, 0, 0))
    im.putpixel((0, 0), (0, 0, 0, 255)); im.putpixel((1, 0), (255, 255, 255, 255))
    b = blink(im)
    assert [b.getpixel((x, 1)) for x in range(3)] == [(255, 255, 255, 255), (0, 0, 0, 255), (0, 0, 0, 0)]
    print('ok')

if __name__ == '__main__':
    if sys.argv[1:] == ['--test']: test()
    elif sys.argv[1] == '--done': main(sys.argv[2], sys.argv[3], True)
    elif sys.argv[1] == '--mask': main(sys.argv[2], sys.argv[3], mask=True)
    elif sys.argv[1] == '--blink': main(sys.argv[2], sys.argv[3], isBlink=True)
    else: main(sys.argv[1], sys.argv[2])
