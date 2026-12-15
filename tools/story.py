# Turns the story script into FX data for story mode.
# usage: python3 tools/story.py STORY_DIR ART_DIR MAPS_DIR FXDATA_DIR OUT_DIR   (needs Pillow)
#   python3 tools/story.py --make STORY_DIR ART_DIR   draws stand-ins for a missing continent or portrait sheet
#   python3 tools/story.py --test             runs its own check
#
# STORY_DIR holds story.txt (the script, see its header), ART_DIR portraits_48x48.png (a row per CAST name in
# CAST order, 3 columns: NORMAL, EXCITED, ATTACK, each facing right) and continentIso_128x128.png (512x256).
# Writes FXDATA_DIR/story.txt: storyText (names each followed by its goal line, scenes, one block right after loca.txt,
# so the game reaches it with 16-bit text numbers; it starts with the end credits roll, storyScenes follows it) and storyMissions
# (count, the first story map, then MissionSize bytes per mission, see Match.h). storyScenes starts with the intro, storyLost (the LOST scene) follows it. OUTRO (steps as in the intro) is added to the last mission's AFTER scene.
# Writes OUT_DIR/portraits_48x48.png: each picture as it is (left side) and
# mirrored (right side), 6 columns per row. run.sh turns it and the continent into FX pictures.
#
# A scene in storyText, step by step:
#   0x10 + side, portrait     who stands on a side: (cast * 3 + face), 255 nobody. Side 0 left, 1 right.
#   0x20 + side, tab, name, 0, text, 0   a box: the speaker on that side, the name tab's x in the box,
#                            lines split by 10. Side 2: a card (the intro), white letters on black, no name.
#   0x40, mission             the camera jumps to that mission's spot (the intro).
#   0                        the end.
# Each mission's map comes from MAPS_DIR/Story (story maps come after the other maps, the map list of
# 1 PLAYER and 2 PLAYER ends before them). Its money, start units and reinforcements are the map's own, as on every map
# (tools/mapconv.py). Here: for GOAL TAKE the building whose Name is GOAL, for GOAL ESCORT the goal tile (a point named
# GOAL in the object layer "Goal", or a building named GOAL) and the player1 unit whose Name is ESCORT. A map needs no
# HQ, but GOAL HQ needs player2's.
import os, sys, tempfile
import xml.etree.ElementTree as ET
from PIL import Image, ImageDraw, ImageOps
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import mapconv

Faces = ['NORMAL', 'EXCITED', 'ATTACK']
Goals = ['HQ', 'DAYS', 'TAKE', 'ESCORT', 'DESTROY']   # as Match.h
GoalLetters = 21   # the confirm box's goal line (showBox in Turn.h: 5 pixels a letter, 16 of frame, 128 wide)
LineLetters, BoxLines, RollLines, CardLetters = 24, 3, 36, 14   # RollLines: the end credits roll, 7 pixels a line, its height fits a byte (Story.h). CardLetters: the menu's credits card (Title.h)
MaxMissions = 16   # storyWon's bits (Match.h)
BoxW, Notch = 126, 5          # the scene's box in Story.h, the box's cut corner in Turn.h
class Fail(Exception): pass

def checkText(s, where):
    bad = [ch for ch in s if not ' ' <= ch <= '_']
    if bad: raise Fail(f'{where}: the font has no {"".join(sorted(set(bad)))} (upper case, space to _)')

def boxes(text, where):
    # words into lines of LineLetters, lines into boxes of BoxLines
    checkText(text, where)
    lines, line = [], ''
    for word in text.split():
        if len(word) > LineLetters: raise Fail(f'{where}: the word {word} is longer than {LineLetters} letters')
        if line and len(line) + 1 + len(word) > LineLetters: lines.append(line); line = word
        else: line = f'{line} {word}' if line else word
    if line: lines.append(line)
    if not lines: raise Fail(f'{where}: no text')
    return ['\n'.join(lines[i:i + BoxLines]) for i in range(0, len(lines), BoxLines)]

def parse(text, lost=None):
    # returns cast, missions: dict with number, name, map, spot, needs, goal, value, before, after (lists of steps)
    # LOST's steps go into the list `lost` (a scene like BEFORE and AFTER)
    cast, missions, scene, credits, intro, outro = None, [], None, [], [], []
    lost = [] if lost is None else lost
    for n, raw in enumerate(text.split('\n'), 1):
        line = raw.split('#')[0].strip()
        if not line: continue
        where = f'story.txt line {n}'
        word, _, rest = line.partition(' ')
        rest = rest.strip()
        if word == 'CAST':
            cast = rest.split()
            continue
        if word == 'CREDITS':
            if missions: raise Fail(f'{where}: CREDITS comes before the first MISSION')
            scene = credits
            continue
        if word == 'INTRO':
            if missions: raise Fail(f'{where}: INTRO comes before the first MISSION')
            scene = intro
            continue
        if word == 'OUTRO':   # after the last mission's AFTER scene, steps as in the intro
            if not missions: raise Fail(f'{where}: OUTRO comes after the last MISSION')
            scene = outro
            continue
        if scene is outro and word == 'LOOK':
            outro.append(('look', int(rest), where))
            continue
        if scene is outro:
            if ':' not in line: raise Fail(f'{where}: an outro box is NAME: TEXT')
            who, _, said = line.partition(':')
            outro.append(('tell', who.strip(), said.strip(), where))
            continue
        if word == 'LOST':
            if missions: raise Fail(f'{where}: LOST comes before the first MISSION')
            scene = lost
            continue
        if scene is intro and word == 'LOOK':   # the camera jumps to a mission's spot
            intro.append(('look', int(rest), where))
            continue
        if scene is intro and word != 'MISSION':   # a narrator box: NAME: TEXT, nobody stands
            if ':' not in line: raise Fail(f'{where}: an intro box is NAME: TEXT')
            who, _, said = line.partition(':')
            intro.append(('tell', who.strip(), said.strip(), where))
            continue
        if scene is credits and word != 'MISSION':
            if word != 'ROLL:': raise Fail(f'{where}: the credits are ROLL: LINE|LINE')
            lines = [l.strip() for l in rest.split('|')]   # one group of lines, a free line before the next group
            if credits: credits[0][1].extend([''] + lines)
            else: credits.append(('roll', lines, where))
            continue
        if scene is lost and word != 'MISSION':
            if word in ('LEFT', 'RIGHT'): lost.append(('stand', word == 'RIGHT', rest.split(), where))
            elif word == 'CARD:': lost.append(('tell', 'CARD', rest, where))   # a black card, as in the intro
            elif ':' in line:
                who, _, said = line.partition(':')
                lost.append(('say', who.split(), said.strip(), where))
            else: raise Fail(f'{where}: a scene line is LEFT, RIGHT or NAME: TEXT')
            continue
        if word == 'MISSION':
            num, _, name = rest.partition(' ')
            if num != str(len(missions) + 1): raise Fail(f'{where}: missions count up from 1, this one must be {len(missions) + 1}')
            checkText(name.strip(), where)
            missions.append({'name': name.strip(), 'needs': [], 'goal': None, 'before': [], 'after': [], 'line': n})
            scene = None
            continue
        if not missions: raise Fail(f'{where}: {word} before the first MISSION')
        m = missions[-1]
        if word == 'MAP': m['map'] = rest
        elif word == 'SPOT':
            x, y = (int(v) for v in rest.split())
            if not (0 <= x < 512 and 0 <= y <= 241): raise Fail(f'{where}: SPOT must lie on the 512x256 continent, y at most 241 (the name strip covers the rest)')
            m['spot'] = (x, y)
        elif word == 'NEEDS': m['needs'] = [] if rest == '-' else [int(v) for v in rest.split()]
        elif word == 'GOAL':
            try: m['goal'], days, m['goalText'] = mapconv.goalLine(rest)
            except ValueError as e: raise Fail(f'{where}: {e}')
            if days: m['days'] = days
            m['goalWords'] = ' '.join(rest.split())
        elif word in ('BEFORE', 'AFTER'): scene = m[word.lower()]
        elif scene is None: raise Fail(f'{where}: {word}? Expected MAP, SPOT, NEEDS, GOAL, BEFORE or AFTER')
        elif word in ('LEFT', 'RIGHT'): scene.append(('stand', word == 'RIGHT', rest.split(), where))
        elif ':' in line:
            who, _, said = line.partition(':')
            scene.append(('say', who.split(), said.strip(), where))
        else: raise Fail(f'{where}: a scene line is LEFT, RIGHT or NAME: TEXT')
    if cast is None: raise Fail('story.txt: no CAST line')
    if not 1 <= len(missions) <= MaxMissions: raise Fail(f'story.txt: 1 to {MaxMissions} missions')
    if outro:   # nobody stands while the narrator speaks
        missions[-1]['after'] += [('stand', 0, ['NONE'], 'OUTRO'), ('stand', 1, ['NONE'], 'OUTRO')] + outro
    for step in intro + outro:
        if step[0] == 'look' and not 1 <= step[1] <= len(missions): raise Fail(f'{step[2]}: LOOK {step[1]} is no mission')
    for i, m in enumerate(missions):
        for key in ('map', 'spot', 'goal'):
            if key not in m: raise Fail(f'story.txt line {m["line"]}: mission {i + 1} has no {key.upper()}')
        for d in m['needs']:
            if not 1 <= d <= len(missions) or d == i + 1: raise Fail(f'story.txt line {m["line"]}: NEEDS {d} is no other mission')
    if outro: missions[-1]['after'] += credits   # the end credits roll follows the outro
    return cast, missions, credits, intro

def cardText(credits):
    # the menu's credits card (Title.h creditsCard): the roll's lines, wrapped at CardLetters and centered, one text
    out = []
    for step in credits:
        for l in step[1]:
            line = ''
            for w in l.split():
                if line and len(line) + 1 + len(w) > CardLetters: out.append(line); line = w
                else: line = f'{line} {w}' if line else w
            out.append(line)
    if len(out) > 40: raise Fail(f'the credits card holds 40 lines, it would get {len(out)} (Title.h scrolls 255 rows at most)')
    return '\n'.join(' ' * ((CardLetters - len(l)) // 2) + l if l else '' for l in out).encode() + b'\0'

def sceneBytes(steps, cast):
    out, standing = bytearray(), [None, None]
    for step in steps:
        if step[0] == 'roll':   # the end credits roll: one box, the lines centered, the tab byte their height in pixels
            _, lines, where = step
            if len(lines) > RollLines or any(len(l) > LineLetters for l in lines): raise Fail(f'{where}: the roll holds {RollLines} lines of {LineLetters} letters, gaps count')
            for l in filter(None, lines): checkText(l, where)
            out += bytes([0x23, len(lines) * 7, 0]) + '\n'.join(' ' * ((LineLetters - len(l)) // 2) + l if l else '' for l in lines).encode() + b'\0'
            continue
        if step[0] == 'look':
            out += bytes([0x40, step[1] - 1])
            continue
        if step[0] == 'tell' and step[1] == 'CARD':   # the intro's cards: white letters on black, each line centered
            for box in boxes(step[2], step[3]):
                lines = box.split('\n')
                text = '\n' * ((BoxLines - len(lines)) // 2) + '\n'.join(' ' * ((LineLetters - len(l)) // 2) + l if l else '' for l in lines)
                out += bytes([0x22, 0, 0]) + text.encode() + b'\0'
            continue
        if step[0] == 'tell':   # the intro: no portraits, the tab on the left
            _, who, said, where = step
            checkText(who, where)
            for box in boxes(said, where): out += bytes([0x20, 0]) + who.encode() + b'\0' + box.encode() + b'\0'
            continue
        if step[0] == 'stand':
            _, side, args, where = step
            if args == ['NONE']: standing[side] = None; out += bytes([0x10 + side, 255]); continue
            if len(args) != 2 or args[0] not in cast or args[1] not in Faces:
                raise Fail(f'{where}: LEFT and RIGHT take a CAST name and a face ({", ".join(Faces)}), or NONE')
            standing[side] = args[0]
            out += bytes([0x10 + side, cast.index(args[0]) * 3 + Faces.index(args[1])])
            continue
        _, who, said, where = step
        if not who or who[0] not in standing: raise Fail(f'{where}: {" ".join(who)} must stand LEFT or RIGHT first')
        side = standing.index(who[0])
        if len(who) == 2:
            if who[1] not in Faces: raise Fail(f'{where}: the face {who[1]} is none of {", ".join(Faces)}')
            out += bytes([0x10 + side, cast.index(who[0]) * 3 + Faces.index(who[1])])
        elif len(who) != 1: raise Fail(f'{where}: NAME or NAME FACE before the colon')
        for box in boxes(said, where):
            tab = 0 if side == 0 else BoxW - Notch - 4 - (len(who[0]) * 5 + 6)   # as drawBox in Turn.h
            out += bytes([0x20 + side, tab]) + who[0].encode() + b'\0' + box.encode() + b'\0'
    return bytes(out) + b'\0'

def readMap(path, goal, words=None):
    # the goal's tile of the mission's map. A map with a goal of its own says the same as the mission.
    name = os.path.basename(path)
    own = mapconv.mapProps(path).get('goal')
    if own is not None and words is not None and ' '.join(own.split()) != words: raise Fail(f'{name}: the map\'s goal is {own}, story.txt says GOAL {words}')
    try: return mapconv.goalTarget(path, goal)
    except ValueError as e: raise Fail(f'{name}: {e}')

def build(text, mapsDir):
    lost = []
    cast, missions, credits, intro = parse(text, lost)
    maps = [os.path.splitext(f)[0] for f in mapconv.mapFiles(mapsDir)]   # the game's map order
    stories = [i for i, f in enumerate(maps) if f.startswith('Story/')]
    blob = bytearray(cardText(credits))   # storyText starts with the menu's credits card, storyScenes after it
    credit = len(blob)
    blob += sceneBytes(intro, cast)   # storyScenes starts with the intro (STORY plays it while no mission is won)
    lostAt = len(blob)
    blob += sceneBytes(lost, cast)   # storyLost: after a lost mission (an empty scene without LOST)
    records = bytearray([len(missions), stories[0] if stories else len(maps)])
    for i, m in enumerate(missions):
        m['map'] = 'Story/' + m['map']
        if m['map'] not in maps: raise Fail(f'story.txt line {m["line"]}: no map {m["map"]}.tmx in {mapsDir}')
        target = readMap(os.path.join(mapsDir, m['map'] + '.tmx'), m['goal'], m['goalWords'])
        at = {}
        at['name'] = len(blob); blob += m['name'].encode() + b'\0' + m['goalText'].encode() + b'\0'   # the game finds the goal after the name
        at['before'] = len(blob); blob += sceneBytes(m['before'], cast)
        at['after'] = len(blob); blob += sceneBytes(m['after'], cast)
        goal = Goals.index(m['goal'])
        value = (m.get('days', 0), 0) if goal == 1 else target
        needs = sum(1 << (d - 1) for d in m['needs'])
        # the continent's camera on the spot, a bit above the screen's middle (128x64 of 512x256). x in 2 pixel steps,
        cam = (min(max(m['spot'][0] - 64, 0), 384) // 2, min(max(m['spot'][1] - 28, 0), 192) // 2 * 2)   # y even: the D-pad moves it by 2
        records += bytes([maps.index(m['map']), goal, value[0], value[1], needs & 255, m['spot'][0] // 2, m['spot'][1], cam[0], cam[1]])
        for key in ('name', 'before', 'after'): records += at[key].to_bytes(2, 'little')
        records.append(needs >> 8)   # the needs of missions 9 to 16
    if len(blob) > 60000: raise Fail('story.txt: more than 60,000 bytes of story')
    return cast, bytes(blob), bytes(records), credit, lostAt

def portraitSheet(src, castCount):
    # each 48x48 picture as it is (left side), then mirrored (right side), 6 columns per row
    if src.width != 3 * 48 or src.height < castCount * 48: raise Fail(f'portraits: needs 3 columns and {castCount} rows of 48x48')
    out = Image.new('RGBA', (6 * 48, castCount * 48), (0, 0, 0, 0))
    for r in range(castCount):
        for f in range(3):
            p = src.crop((f * 48, r * 48, f * 48 + 48, r * 48 + 48))
            out.paste(p, (f * 96, r * 48))
            out.paste(ImageOps.mirror(p), (f * 96 + 48, r * 48))
    return out

def main(storyDir, artDir, mapsDir, fxDir, outDir):
    try:
        cast, blob, records, credit, lostAt = build(open(os.path.join(storyDir, 'story.txt')).read(), mapsDir)
        sheet = portraitSheet(Image.open(os.path.join(artDir, 'portraits_48x48.png')).convert('RGBA'), len(cast))
    except Fail as e: sys.exit(str(e))
    os.makedirs(outDir, exist_ok=True)
    sheet.save(os.path.join(outDir, 'portraits_48x48.png'))
    def rows(data): return '\n'.join('uint8_t ' + ', '.join(map(str, data[i:i + 32])) for i in range(0, len(data), 32))
    open(os.path.join(fxDir, 'story.txt'), 'w').write(
        '// Story mode. Made by tools/story.py from Assets/Story/story.txt. Do not edit.\n'
        '// storyText right after loca.txt: the game reaches it with 16-bit text numbers. See tools/story.py.\n'
        'storyText =\n' + rows(blob[:credit]) + '\nstoryScenes =\n' + rows(blob[credit:lostAt]) + '\nstoryLost =\n' + rows(blob[lostAt:])
        + '\nstoryMissions =\n' + rows(records) + '\n')
    print(f'story: {records[0]} missions, {len(blob)} bytes of text and scenes')

def make(storyDir, artDir):
    # stand-ins, only for pictures that are missing: a continent with three countries, faces made of shapes
    LG, DG, WH, BK = (170, 170, 170, 255), (85, 85, 85, 255), (255, 255, 255, 255), (0, 0, 0, 255)
    path = os.path.join(artDir, 'continentIso_128x128.png')
    if not os.path.exists(path):
        im = Image.new('RGBA', (512, 256), LG)
        d = ImageDraw.Draw(im)
        d.polygon([(20, 40), (60, 10), (150, 8), (230, 22), (244, 70), (210, 112), (120, 118), (40, 104), (12, 70)], fill=WH, outline=DG)
        for line in ([(96, 9), (88, 50), (104, 117)], [(88, 50), (170, 56), (238, 46)]):
            for (x0, y0), (x1, y1) in zip(line, line[1:]):
                for t in range(0, 100, 4):
                    d.point((x0 + (x1 - x0) * t // 100, y0 + (y1 - y0) * t // 100), fill=DG)
        im.save(path)
    path = os.path.join(artDir, 'portraits_48x48.png')
    if not os.path.exists(path):
        cast = parse(open(os.path.join(storyDir, 'story.txt')).read())[0]
        im = Image.new('RGBA', (3 * 48, len(cast) * 48), (0, 0, 0, 0))
        d = ImageDraw.Draw(im)
        for r in range(len(cast)):
            hair = (LG, DG, BK)[r % 3]
            for f in range(3):
                x, y = f * 48, r * 48
                d.pieslice((x + 4, y + 30, x + 44, y + 70), 180, 360, fill=(DG, LG)[r % 2], outline=BK)
                d.ellipse((x + 12, y + 6, x + 36, y + 32), fill=WH, outline=BK)
                d.chord((x + 11, y + 4, x + 37, y + 22), 180, 360, fill=hair, outline=BK)
                d.point([(x + 27, y + 18), (x + 33, y + 18)], fill=BK)   # eyes, looking right
                if f == 0: d.line((x + 27, y + 26, x + 32, y + 26), fill=BK)
                if f == 1: d.ellipse((x + 27, y + 24, x + 32, y + 29), fill=BK)
                if f == 2: d.line([(x + 26, y + 15), (x + 29, y + 16), (x + 32, y + 16), (x + 35, y + 15)], fill=BK); d.line((x + 27, y + 27, x + 32, y + 25), fill=BK)
        im.save(path)

def test():
    b = boxes('ONE TWO THREE FOUR FIVE SIX SEVEN EIGHT NINE TEN ELEVEN TWELVE THIRTEEN', 't')
    assert all(len(l) <= LineLetters for box in b for l in box.split('\n')) and all(box.count('\n') < BoxLines for box in b)
    assert ' '.join(' '.join(box.split('\n')) for box in b).split() == 'ONE TWO THREE FOUR FIVE SIX SEVEN EIGHT NINE TEN ELEVEN TWELVE THIRTEEN'.split()
    for bad in ('lower', 'TOO{'):
        try: checkText(bad, 't'); assert False
        except Fail: pass
    script = 'CAST A B\nMISSION 1 FIRST\nMAP x\nSPOT 1 2\nNEEDS -\nGOAL DAYS 5\nBEFORE\nLEFT A NORMAL\nRIGHT B ATTACK\nA: HI\nB EXCITED: YO\n'
    cast, missions, credits, intro = parse(script)
    s = sceneBytes(missions[0]['before'], cast)
    assert s == bytes([0x10, 0, 0x11, 5, 0x20, 0]) + b'A\0HI\0' + bytes([0x11, 4, 0x21, 106]) + b'B\0YO\0\0', s
    assert missions[0]['days'] == 5 and missions[0]['goalText'] == 'HOLD UNTIL DAY 5'
    assert parse('CAST A\nMISSION 1 X\nMAP x\nSPOT 1 2\nGOAL TAKE SHIPYARD\n')[1][0]['goalText'] == 'TAKE THE SHIPYARD'
    assert parse('CAST A\nMISSION 1 X\nMAP x\nSPOT 1 2\nGOAL ESCORT PIP TO PORT\n')[1][0]['goalText'] == 'ESCORT PIP TO PORT'
    assert parse('CAST A\nMISSION 1 X\nMAP x\nSPOT 1 2\nGOAL DESTROY ALL\n')[1][0]['goalText'] == 'DESTROY ALL ENEMIES'
    for bad in ('GOAL DESTROY', 'GOAL ESCORT'):
        try: parse('CAST A\nMISSION 1 X\nMAP x\nSPOT 1 2\n' + bad + '\n'); assert False, bad
        except Fail: pass
    m = parse('CAST A\nMISSION 1 X\nMAP x\nSPOT 1 2\nGOAL HQ\nAFTER\nLEFT A NORMAL\nA: WON\nOUTRO\nCARD: END\nLOOK 1\nLAND: CALM\n')[1]
    assert [st[0] for st in m[0]['after']] == ['stand', 'say', 'stand', 'stand', 'tell', 'look', 'tell']
    lost = []
    parse('CAST A\nLOST\nCARD: LOST\nLEFT A NORMAL\nA: BACK\nMISSION 1 X\nMAP x\nSPOT 1 2\nGOAL HQ\n', lost)
    assert [st[0] for st in lost] == ['tell', 'stand', 'say'] and sceneBytes(lost, ['A'])[-1] == 0
    roll = parse('CAST A\nCREDITS\nROLL: HI|YO\nROLL: END\nMISSION 1 X\nMAP x\nSPOT 1 2\nGOAL HQ\nAFTER\nLEFT A NORMAL\nA: WON\nOUTRO\nCARD: END\n')
    assert sceneBytes(roll[2], ['A']) == bytes([0x23, 28, 0]) + (' ' * 11 + 'HI\n' + ' ' * 11 + 'YO\n\n' + ' ' * 10 + 'END').encode() + b'\0\0'
    assert roll[1][0]['after'][-1][0] == 'roll'
    assert cardText(roll[2]) == (' ' * 6 + 'HI\n' + ' ' * 6 + 'YO\n\n' + ' ' * 5 + 'END').encode() + b'\0'
    assert cardText([('roll', ['FX LIBRARIES AND TOOLS'], '')]) == b' FX LIBRARIES\n  AND TOOLS\0'   # long lines wrap
    try: sceneBytes(parse('CAST A\nCREDITS\nROLL: ' + '|'.join(['A'] * 37) + '\n')[2], ['A']); assert False   # 37 lines: one too many
    except Fail: pass
    intro = parse('CAST A\nINTRO\nCARD: HI\nLOOK 1\nNEWS: HI\nMISSION 1 X\nMAP x\nSPOT 1 2\nGOAL HQ\n')[3]
    assert sceneBytes(intro, ['A']) == bytes([0x22, 0, 0]) + b'\n           HI\0' + bytes([0x40, 0, 0x20, 0]) + b'NEWS\0HI\0\0'
    try: parse('CAST A\nINTRO\nLOOK 2\nMISSION 1 X\nMAP x\nSPOT 1 2\nGOAL HQ\n'); assert False
    except Fail: pass
    for bad in ('CAST A\nMISSION 2 X\n', 'CAST A\nMISSION 1 X\nMAP x\nSPOT 1 2\nGOAL HQ\nBEFORE\nC: HI\n', 'CAST A\nMISSION 1 X\nMAP x\nSPOT 600 2\n'):
        try: sceneBytes(parse(bad)[1][0]['before'], ['A']); assert False, bad
        except Fail: pass
    with tempfile.TemporaryDirectory() as d:   # an escort map with a goal tile: a point, no building
        path = os.path.join(d, 'm.tmx')
        def tmx(mark):
            open(path, 'w').write('<map width="4" height="4"><tileset firstgid="1" source="tiles.tsx"/><tileset firstgid="60" source="units.tsx"/>'
                '<layer><data>' + ','.join(['16'] * 16) + '</data></layer>' + mark +
                '<objectgroup name="units"><object name="ESCORT" gid="60" type="player1" x="66" y="42"/></objectgroup></map>')   # the unit starts on the goal tile
            return path
        goalTile = '<objectgroup name="Goal"><object name="GOAL" x="60" y="36"><point/></object></objectgroup>'
        assert readMap(tmx(goalTile), 'ESCORT') == (2, 1)
        for mark, goal in ((goalTile, 'TAKE'), ('', 'ESCORT'), (goalTile.replace('x="60"', 'x="96"'), 'ESCORT')):
            try: readMap(tmx(mark), goal); assert False, (mark, goal)
            except Fail: pass
    p = Image.new('RGBA', (144, 48)); p.putpixel((0, 0), (255, 255, 255, 255))
    s = portraitSheet(p, 1)
    assert s.size == (288, 48) and s.getpixel((0, 0))[3] and s.getpixel((95, 0))[3] and not s.getpixel((48, 0))[3]
    print('ok')

if __name__ == '__main__':
    if sys.argv[1:] == ['--test']: test()
    elif sys.argv[1] == '--make': make(*sys.argv[2:4])
    else: main(*sys.argv[1:6])
