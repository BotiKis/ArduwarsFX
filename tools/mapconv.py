# Turns every Tiled map in a folder into FX data for Arduwars FX.
# usage: python3 tools/mapconv.py MAPS_DIR FXDATA_DIR   (needs Pillow)
#   python3 tools/mapconv.py --test                    runs its own check
#
# A map is an isometric Tiled map (48x24 grid) with one tileset, tiles.tsx (every slot 48x64, bottom aligned:
# the 40 terrain tiles, 48x48 art at the bottom of the slot, then the buildings and the bridges), and two layers:
# - a tile layer of terrain (tiles 0-39),
# - an object layer of buildings, placed anywhere. A building belongs to the
#   grid tile under the middle of its ground diamond. Its Class (type) field is its start owner:
#   player1, player2 or empty for neutral. Order after the terrain: HQ, City, Workshop, Airport, Shipyard,
#   player 2's HQ (either HQ tile makes an HQ, the picture follows the owner), Lab, then the two bridge pieces
#   (along the columns, along the rows). Slot 49 is empty.
#   After the building slots come the decoration tiles, slots 50-53 of tiles.png: more terrain for the tile layer
#   (two trees, two farm field pieces that join up, a second grass tile). They are looks only: the trees play like
#   forest, the rest like plains (ExtraKinds). They have no top (no art above the ground drawn again over a unit
#   behind them): the 15 tops are full.
#   Scenery pieces (slots 54-58, 91-98 and 110-115, SceneryNames), transparent, drawn alone: barn, three ruins, buoy, four lone trees (a mirrored and a
#   smaller and a bigger one), two tree groups, two farm fields, six grass tufts (the user's art). They are objects in an
#   object layer named "Scenery" (gid = slot + 1), placed anywhere, not on the grid, on any land tile (the buoy on
#   sea or a coast tile). Same x and y as a building (a piece centred on tile (c, r) is at 24c+24, 24r+24, any fraction in between
#   moves it). They are stamped into the map picture, change no rules and have no top. No count limit.
#   Slots 460-524 are the road end tiles (sources/dirt-roads/roadends.py): the paved road tile of each way it can open
#   (n: NE 8, SE 4, SW 2, NW 1) and lead into a dirt road (D, the sides of n with dirt behind them), the asphalt worn away
#   toward those sides. Tile layer ids like any road tile, a road for the rules. The Map Builder picks them.
#   Slots 116-130 are the dirt road tracks, scenery pieces that lie on their own
#   tile: only the track, see-through, slot 115 + the sides it leads to (NE 8, SE 4, SW 2, NW 1). On a tile middle, on
#   plains, grass or fields. Stamped right after their tile's ground, under buildings and every other piece.
#   Slots 131-134 are tall grass: scenery pieces on any land, low and wide like fields.
#   Slots 135-198 are cracked earth: ground pieces like the dirt road, one per tile,
#   slot 135 + 16 * (2 * (c % 2) + r % 2) + the tile's corners with cracks (top 8, right 4, bottom 2, left 1): a painted
#   tile has all 4, its neighbors fade out. Under a dirt road.
#   The same for the other ground textures: 199-262 paving stones, 263-326 marsh,
#   327-390 and 391-454 ploughed soil with furrows along the columns and along the rows. A tile may show several.
#   A texture also goes on forest, hill and mountain tiles: it lies on the ground around what stands there, cut out where
#   the tile differs from the plains tile (cutObjects). On a flat road tile too, and off the tile middle, see shiftedParts.
#   Slots 59-90 are the water tiles of 1 tile wide water: 59-74 a river tile by its open
#   edges (a water tile with land at all 4 corners), 75-90 a shore tile whose land edge opens onto a river. Shore (kind 4)
#   for the rules, glints on their water. The Map Builder picks them, a Tiled map may use them as any tile.
#   Custom sprites (the Map Builder's upload): any size, kept in the map file. A map property "sprite:NAME" holds a PNG in
#   base64, a point object in the object layer "Custom" places it (properties sprite = NAME, top = true to paint it over
#   all ground, buildings and scenery). x and y as a scenery piece, the picture's bottom middle where a piece's is. No
#   rules, anywhere on the map picture, also on the black around the map; what leaves the picture is cut off.
#   Every map's own settings (startSetup): map properties money1, money2 (as the top bar shows it, default 1000) and an object
#   layer "units" with start units from units.tsx (Class player1 or player2). A unit with the int property facing (0 front-right,
#   1 front-left, 2 back-left, 3 back-right) starts that way, without it it faces the enemy HQ. A player2 unit with the int
#   property day (2-255), on either side, is a reinforcement: it arrives when that day starts. A unit named ESCORT goes first (Turn.h).
#   A player2 unit with the property hold holds its position: the AI keeps it on its tile until it can walk up and attack in
#   one turn, from then on it moves as any unit (AI.h aiMove).
#   hold is the bool true or an int day (2-255, after a reinforcement's own day): from that day it moves at the latest.
#   A story map may also have an object layer "Goal" (the escort goal tile): tools/story.py reads it.
#   A bridge piece is no building: it stands on a sea or shore tile, makes it a road and is stamped into the picture.
#   Slots 99 and 100 are the same on a plains or road tile: a single land tile between two bridges, with pillars.
#   Slots 101-109 are bridge pieces over water for corners, T junctions and the crossing: the normal road tiles raised (bridgeland.py).
#   Map properties onePlayer and twoPlayer (bool, default true): the lists the map shows in. goal: the win condition, a
#   GOAL line of story.txt without the word GOAL (goalLine), default HQ.
# Maps load in list order (mapFiles), then the story maps in Story/. The build stops on a broken map.
#
# Writes into FXDATA_DIR:
# - mapBlocks.bin: the baked map pictures of all maps (terrain with the buildings stamped in),
#   cut into 32x32 blocks, 2 frames per block (one per gray layer), no mask. Same blocks are stored once.
#   Each map is baked WaveSteps times: the sea and the shore's water get sun glints that grow and fade (water()).
# - mapTops.bin and mapTops.h: building tops (number = picture: the kinds, player 2's HQ, the mirrored shipyard; the HQs' tops see-through in a checker) then the tops of trees and mountains:
#   the part of the picture a unit or the cursor on a tile right behind can touch, drawn again over it.
# - maps.txt: the map list and each map's record, see the comment at its top.
# - mapNRoutes.bin: the AI's route maps of map N, see routes().
import base64, io, os, re, sys, tempfile
import xml.etree.ElementTree as ET
from PIL import Image, ImageOps
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from graysprite import convert, lit, shade, LAYERS

MaxSize, MaxBuildings = 32, 48
MaxUnits, FullHealth, MountainTile = 24, 10, 19   # Match.h, Rules.h, the mountain tile of tiles.tsx
HillTile = 18
BuildingKinds = ['HQ', 'City', 'Workshop', 'Airport', 'Shipyard', 'Lab']
Owners = {'': 0, 'player1': 1, 'player2': 2}
HQ2 = len(BuildingKinds)   # building picture of player 2's HQ, after the kinds
YardMirror = HQ2 + 1       # the shipyard mirrored, for coasts with the water on the left (its own top)
TerrainTiles = 40   # tiles.tsx: terrain first, then the building pictures:
SheetHQ2, SheetLab, SheetBridge = 5, 6, 7   # counted after the terrain (player 2's HQ stayed at 5 for the old maps)
RoadEnds = range(460, 525)   # the road end tiles: a paved road tile worn away toward the dirt road it leads into (sources/dirt-roads/roadends.py)
ExtraSlots = list(range(50, 54)) + list(range(59, 91)) + list(RoadEnds)   # decoration tiles (50-53), the river tiles (59-90) and the road ends as tile layer ids, terrain ids 40 and up inside the baker
ExtraKinds = [1, 0, 0, 0] + [4] * 32 + [5] * len(RoadEnds)   # their terrain kinds: 50 two trees forest, 51 and 52 fields, 53 grass 2 plains, rivers and mouths shore, road ends road
ExtraId = {s: TerrainTiles + i for i, s in enumerate(ExtraSlots)}
RiverIds = range(ExtraId[59], ExtraId[90] + 1)   # glints on their water too
# scenery pieces by slot of tiles.png (gid = slot + 1): the buoy goes on sea, the others on land
SceneryNames = {54: 'barn', 55: 'ruin 1', 56: 'ruin 2', 57: 'ruin 3', 58: 'buoy', 91: 'tree 1', 92: 'tree 2', 93: 'tree 3', 94: 'tree 4',
                95: 'two trees 1', 96: 'two trees 2', 97: 'field', 98: 'field 2',
                110: 'tuft 1', 111: 'tuft 2', 112: 'tuft 3', 113: 'tuft 4', 114: 'tuft 5', 115: 'tuft 6',
                131: 'tall grass 1', 132: 'tall grass 2', 133: 'tall grass 3', 134: 'tall grass 4'}
DirtSlots, TextureSlots = range(116, 131), range(135, 455)
GroundSlots = (*DirtSlots, *TextureSlots)   # dirt road tracks and ground textures: on a tile middle, on plains, stamped on their tile's ground
SceneryNames.update({s: 'dirt road' for s in DirtSlots})
SceneryNames.update({s: ('cracked earth', 'paving stones', 'marsh', 'ploughed soil', 'ploughed soil 2')[(s - TextureSlots[0]) // 64] for s in TextureSlots})
SceneryBuoy = 58
FlatRoads = (*range(21, 36), *(ExtraId[s] for s in RoadEnds))   # road tiles without the ramps (the road ends too): a ground texture may lie on them (the Map Builder's Keep off roads unticked)
FlatSlots = (97, 98, 131, 132, 133, 134)   # low wide pieces (farm fields, tall grass): stamped over the terrain of the next diagonal too, see bake()
NewHQSlots = (455, 456)   # the second HQ pictures (user, 2026-12-03): player 1, player 2. Either makes an HQ, the picture follows the owner
NewHQ1, NewHQ2 = 14, 15   # their picture numbers: the last two tops, after the terrain tops (the game holds 16 tops, 0-15)
def picture(k, o, m=0): return (NewHQ2 if o == 2 else NewHQ1) if m == 2 else HQ2 if k == 0 and o == 2 else YardMirror if m else k   # a building's picture and top
LandBridge = (99, 100)   # slots of the bridge on land: along the columns, along the rows
BridgeJoints = tuple(range(101, 110))   # bridge pieces over water for corners, T junctions and the crossing: the road tiles raised (same script)
Road, Bridge = 5, 8   # Bridge: bit 3 of a tile's byte, the game lifts units there
# Terrain kind per terrain tile id, for the rules. 0 Plains, 1 Forest, 2 Mountain, 3 Sea, 4 Shore, 5 Road, 6 Hill.
# Tiles 36-39 are ramps: along the columns up to +c, to -c, along the rows up to +r, to -r.
def terrainKind(t):
    if t >= TerrainTiles: return ExtraKinds[t - TerrainTiles]
    if t == 0: return 3
    if t < 15: return 4
    if t in (16, 17): return 1
    if t == 18: return 6
    if t == 19: return 2
    if 21 <= t <= 39: return 5   # 36-39: the ramps up to a bridge (step 10)
    return 0

def loadTileset(tsx):
    root = ET.parse(tsx).getroot()
    img = root.find('image')
    sheet = Image.open(os.path.join(os.path.dirname(tsx), img.get('source'))).convert('RGBA')
    cols, w, h = int(root.get('columns')), int(root.get('tilewidth')), int(root.get('tileheight'))
    return [sheet.crop((i % cols * w, i // cols * h, i % cols * w + w, i // cols * h + h))
            for i in range(int(root.get('tilecount')))]

def loadSheet(mapsDir):
    # tiles.tsx: the terrain tiles (cut to their 48x48 art) and the building pictures (48x64)
    sheet = loadTileset(os.path.join(mapsDir, 'tiles.tsx'))
    extra = [sheet[i] for i in ExtraSlots] if len(sheet) > ExtraSlots[-1] else []
    return [t.crop((0, 16, 48, 64)) for t in sheet[:TerrainTiles] + extra], sheet[TerrainTiles:TerrainTiles + 10] + [sheet[i] for i in NewHQSlots]

def cutTop(t):
    # The part a unit (24x24, bottom 6 pixels below its diamond center) or the cursor on a tile right behind
    # can touch: rows 0-23 of a 48x48 tile, without the ground diamond (1 pixel spare), cut to the art,
    # height in steps of 8. A taller picture (buildings, 48x64) stands on the same bottom row.
    # Returns (picture, x, y) with y from the top of a 48x48 tile (negative above it), or None when nothing is left.
    off = t.height - 48
    top = t.crop((0, 0, 48, 24 + off))
    for y in range(24 + off):
        for x in range(48):
            if y - off + 1.5 >= 16 + abs(x + 0.5 - 24) / 2: top.putpixel((x, y), (0, 0, 0, 0))
    box = top.split()[3].getbbox()
    if not box: return None
    y0 = max(0, box[3] - (box[3] - box[1] + 7) // 8 * 8)
    return top.crop((box[0], y0, box[2], y0 + (box[3] - box[1] + 7) // 8 * 8)), box[0], y0 - off

def seeThrough(pic):
    # A unit behind the tall HQ shows through its top: every other pixel of the top is see-through (user, 2026-11-28).
    # The baked map picture under it keeps the whole HQ, so it looks whole where no unit stands behind.
    pic = pic.copy()
    for y in range(pic.height):
        for x in range(pic.width):
            if (x + y) % 2: pic.putpixel((x, y), (0, 0, 0, 0))
    return pic

_coast = {}
def coastLand(tsx, t):
    # which vertices of shore tile t are land (top, right, bottom, left), from the Shore brush in tiles.tsx
    if tsx not in _coast:
        lut = {}
        for ws in ET.parse(tsx).getroot().iter('wangset'):
            if ws.get('name') != 'Shore': continue
            for wt in ws.iter('wangtile'):
                v = [int(x) for x in wt.get('wangid').split(',')]   # Tiled corners TR, BR, BL, TL = iso right, bottom, left, top
                lut[int(wt.get('tileid'))] = (v[7] == 1, v[1] == 1, v[3] == 1, v[5] == 1)
        _coast[tsx] = lut
    return _coast[tsx].get(t)

def shipyardPlace(tsx, t):
    # A shipyard stands on a coast tile: its building moves onto the land half (two thirds of the way to the middle
    # of the land vertices) and it is mirrored when the land is on the right, so the crane faces the water.
    land = coastLand(tsx, t)
    if not land or all(land) or not any(land): return None
    pts = [p for p, l in zip(((0, -12), (24, 0), (0, 12), (-24, 0)), land) if l]
    ax, ay = sum(p[0] for p in pts) / len(pts), sum(p[1] for p in pts) / len(pts)
    return round(ax * 2 / 3), round(ay * 2 / 3), int(ax > 0)

Goals = ['HQ', 'DAYS', 'TAKE', 'ESCORT', 'DESTROY']   # as Match.h
GoalLetters = 21   # the goal line in a box (showBox in Turn.h: 5 pixels a letter, 16 of frame, 128 wide)
NameLetters = 11
HeadLetters = 17   # a category heading's letters, it is drawn from x = 42 (drawMenu in Title.h)

def mapProps(tmx): return {p.get('name'): p.get('value') for p in ET.parse(tmx).getroot().findall('./properties/property')}

def listGroup(tmx):
    # where a map is listed: 0 only 1 PLAYER, 1 both, 2 only 2 PLAYER, 3 neither (map properties onePlayer, twoPlayer, default true)
    one, two = (mapProps(tmx).get(k, 'true') != 'false' for k in ('onePlayer', 'twoPlayer'))
    return 1 if one and two else 0 if one else 2 if two else 3

def mapFiles(mapsDir):
    # the maps in list order (listGroup), by file name inside a group, so each list is one run of maps. Then the story
    # maps (Story/, tools/story.py), in file name order.
    def tmx(d): return sorted(f for f in os.listdir(d) if f.endswith('.tmx')) if os.path.isdir(d) else []
    plain = sorted(tmx(mapsDir), key=lambda f: (listGroup(os.path.join(mapsDir, f)), f))
    return plain + ['Story/' + f for f in tmx(os.path.join(mapsDir, 'Story'))]

def mapLists(mapsDir, plain):
    # (first map, count) of the 1 PLAYER list and of the 2 PLAYER list
    n = [sum(listGroup(os.path.join(mapsDir, f)) == g for f in plain) for g in range(4)]
    lists = (0, n[0] + n[1]), (n[0], n[1] + n[2])
    for (first, count), mode in zip(lists, ('1 PLAYER', '2 PLAYER')):
        if not count: sys.exit(f'no map for {mode}')
    return lists

def mapLines(mapsDir, plain):
    # per list (1 PLAYER, 2 PLAYER): its maps by category, then name, with a heading line before each category. Returns
    # ((place of the list's first line in the texts, [map index or 255 for a heading]) per list), and the texts of all lines.
    # A map without a category goes last under OTHER. A second list with the same lines shares the first one's texts.
    def font(t, what):
        if len(t) > HeadLetters or any(not ' ' <= ch <= '_' or ch == "'" for ch in t): sys.exit(f'{what}: up to {HeadLetters} letters the game font holds, no apostrophe')
        return t
    cats = [font(mapProps(os.path.join(mapsDir, f)).get('category', '').strip().upper(), f + ' category') or 'OTHER' for f in plain]
    texts, out, starts = [], [], {}
    for first, count in mapLists(mapsDir, plain):
        order = sorted(range(first, first + count), key=lambda i: (cats[i] == 'OTHER', cats[i], mapName(plain[i])))
        rows, run, last = [], [], None
        for i in order:
            if cats[i] != last: last = cats[i]; rows.append(255); run.append(last)
            rows.append(i); run.append(mapName(plain[i]))
        if tuple(run) not in starts: starts[tuple(run)] = len(texts); texts += run
        out.append((starts[tuple(run)], rows))
    return out, texts

def mapName(f):
    name = os.path.splitext(os.path.basename(f))[0].upper()
    if len(name) > NameLetters or any(not ' ' <= ch <= '_' or ch == "'" for ch in name): sys.exit(f'{f}: a map file name is up to {NameLetters} letters the game font holds, no apostrophe')
    return name

def goalLine(words):
    # the words of a GOAL line (story.txt, or a map's property goal) -> (goal, day, the line the game shows)
    g = words.split()
    if not g or g[0] not in Goals: raise ValueError('GOAL is HQ, DAYS N, TAKE NAME, ESCORT TEXT or DESTROY ALL')
    days = 0
    if g[0] == 'DAYS':
        if len(g) != 2 or not 2 <= int(g[1]) <= 255: raise ValueError('DAYS needs a day from 2 to 255')
        days = int(g[1])
    if g[0] in ('TAKE', 'ESCORT') and len(g) < 2: raise ValueError(f'{g[0]} needs its words for the goal line')
    if g[0] == 'DESTROY' and g[1:] != ['ALL']: raise ValueError('write DESTROY ALL')
    text = {'HQ': 'DEFEAT THE ENEMY', 'DAYS': f'HOLD UNTIL DAY {g[-1]}', 'TAKE': 'TAKE THE ' + ' '.join(g[1:]),
            'ESCORT': ' '.join(g), 'DESTROY': 'DESTROY ALL ENEMIES'}[g[0]]
    if any(not ' ' <= ch <= '_' or ch == "'" for ch in text): raise ValueError(f'the goal line {text} has a letter the font does not hold')
    if len(text) > GoalLetters: raise ValueError(f'the goal line is longer than {GoalLetters} letters')
    return g[0], days, text

def goalTarget(tmx, goal):
    # the goal's tile of one Tiled map, after checking that the map holds what the goal needs
    root = ET.parse(tmx).getroot()
    w, h = int(root.get('width')), int(root.get('height'))
    firstgid = {os.path.basename(ts.get('source', '')): int(ts.get('firstgid')) for ts in root.findall('tileset')}
    escort = [o for g in root.findall('objectgroup') if g.get('name') == 'units' for o in g.findall('object') if o.get('name') == 'ESCORT']
    if any(goal != 'ESCORT' or o.get('type', o.get('class', '')) != 'player1' for o in escort): raise ValueError('only GOAL ESCORT has a unit named ESCORT, of player1')
    hqs = (0, SheetHQ2) + tuple(i - TerrainTiles for i in NewHQSlots)   # either HQ picture of either side
    hq2 = any(int(o.get('gid', 0)) - firstgid.get('tiles.tsx', 1) - TerrainTiles in hqs and o.get('type', o.get('class', '')) == 'player2'
              for g in root.findall('objectgroup') if g.get('name') != 'units' for o in g.findall('object'))
    if goal == 'HQ' and not hq2: raise ValueError('GOAL HQ needs an HQ of player2')
    if goal == 'ESCORT' and not escort: raise ValueError('GOAL ESCORT needs a unit of player1 named ESCORT')
    target = (0, 0)
    if goal in ('TAKE', 'ESCORT'):
        marked = [o for o in root.iter('object') if o.get('name') == 'GOAL']
        what = 'building' if goal == 'TAKE' else 'goal tile or building'
        if len(marked) != 1 or (goal == 'TAKE' and not marked[0].get('gid')): raise ValueError(f'GOAL {goal} needs exactly one {what} named GOAL')
        o = marked[0]
        off = 12 if o.get('gid') else 0   # a building's point is its tile's bottom corner, a goal tile's point lies in the tile
        target = (int((float(o.get('x')) - off) // 24), int((float(o.get('y')) - off) // 24))
        if not (0 <= target[0] < w and 0 <= target[1] < h): raise ValueError('the GOAL stands outside the map')
    return target

def mapGoal(tmx):
    # a map's win condition (property goal, a GOAL line without GOAL) -> (the 3 bytes of match.goal, the line to show or None)
    words = mapProps(tmx).get('goal')
    if words is None: return bytes(3), None   # none: take the HQ
    try:
        goal, days, text = goalLine(words)
        c, r = goalTarget(tmx, goal)
    except ValueError as e: sys.exit(f'{os.path.basename(tmx)}: goal "{words}": {e}')
    value = (days, 0) if goal == 'DAYS' else (c, r)
    return bytes([Goals.index(goal), *value]), None if goal == 'HQ' else text

def loadMap(tmx, terrain, buildings):
    name = os.path.basename(tmx)
    def fail(msg): sys.exit(f'{name}: {msg}')
    root = ET.parse(tmx).getroot()
    if root.get('orientation') != 'isometric' or root.get('tilewidth') != '48' or root.get('tileheight') != '24':
        fail('must be isometric with 48x24 tiles')
    w, h = int(root.get('width')), int(root.get('height'))
    if not (1 <= w <= MaxSize and 1 <= h <= MaxSize): fail(f'size {w}x{h}, at most {MaxSize}x{MaxSize}')
    firstgid = {os.path.basename(ts.get('source', '')): int(ts.get('firstgid')) for ts in root.findall('tileset')}
    if 'tiles.tsx' not in firstgid or set(firstgid) - {'tiles.tsx', 'units.tsx'}: fail('needs the tileset tiles.tsx (and units.tsx for start units), no other')
    folder = os.path.dirname(tmx)   # tiles.tsx by folder, not by the file's path: the Map Builder writes ../tiles.tsx into every map
    sheetPath = os.path.join(os.path.dirname(folder) if os.path.basename(folder) == 'Story' else folder, 'tiles.tsx')
    layers = root.findall('layer')
    if len(layers) != 1: fail('needs exactly one tile layer (terrain)')
    data = layers[0].find('data')
    if data.get('encoding') != 'csv': fail('save the tile layer as CSV (Map Properties, Tile Layer Format)')
    gids = [int(v) for v in data.text.replace('\n', '').split(',')]
    tiles = [g - firstgid['tiles.tsx'] for g in gids]
    tiles = [ExtraId.get(t, t) for t in tiles]   # decoration slots 50-53 are terrain ids 40-43, river slots 59-90 are 44-75
    if len(tiles) != w * h or not all(0 <= t < TerrainTiles + len(ExtraSlots) for t in tiles): fail('every tile of the tile layer must be terrain (tiles 0-39, the decoration tiles 50-53, the river tiles 59-90 or the road ends 460-524)')
    blds, decks = [], []
    # the object layers "units" (a story map's start units) and "Goal" (its escort goal tile): tools/story.py reads them
    for obj in (o for g in root.findall('objectgroup') if g.get('name') not in ('units', 'Scenery', 'Goal', 'Custom') for o in g.findall('object')):
        k = int(obj.get('gid', 0)) - firstgid['tiles.tsx'] - TerrainTiles
        ox, oy = float(obj.get('x')), float(obj.get('y'))
        c, r = int((ox - 12) // 24), int((oy - 12) // 24)
        if k + TerrainTiles in LandBridge:   # a road tile between two bridges: a bridge on land, with pillars
            if not (0 <= c < w and 0 <= r < h) or terrainKind(tiles[r * w + c]) not in (0, 5): fail(f'land bridge {obj.get("id")} must stand on plains or road')
            decks.append((c, r, 2 + k + TerrainTiles - LandBridge[0]))
            continue
        if k + TerrainTiles in BridgeJoints:   # a corner, a T junction or a crossing of bridges over water
            if not (0 <= c < w and 0 <= r < h) or terrainKind(tiles[r * w + c]) not in (3, 4): fail(f'bridge {obj.get("id")} must stand on sea or shore')
            decks.append((c, r, 2 + k + TerrainTiles - LandBridge[0]))
            continue
        if k in (SheetBridge, SheetBridge + 1):
            if not (0 <= c < w and 0 <= r < h) or terrainKind(tiles[r * w + c]) not in (3, 4): fail(f'bridge {obj.get("id")} must stand on sea or shore')
            decks.append((c, r, k - SheetBridge))
            continue
        newHQ = k + TerrainTiles in NewHQSlots
        k = 0 if newHQ else {SheetHQ2: 0, SheetLab: 5}.get(k, k if k < SheetHQ2 else -1)   # player 2's HQ picture: an HQ
        if not 0 <= k < len(BuildingKinds): fail(f'object {obj.get("id")} is not a building from tiles.tsx (or is flipped)')
        owner = obj.get('type', obj.get('class', ''))
        if owner not in Owners: fail(f'building {obj.get("id")}: Class must be player1, player2 or empty, not "{owner}"')
        if not (0 <= c < w and 0 <= r < h): fail(f'building {obj.get("id")} stands outside the map')
        if any(b[0] == c and b[1] == r for b in blds): fail(f'two buildings on tile {c},{r}')
        # picture top left on the map picture: Tiled draws a tile object with its bottom middle at the point,
        # moved by the tileset's tile offset (0, 8). Map picture y = Tiled y + 16 (tile pictures are 48 tall).
        px, py = round(ox - oy + h * 24 - 24), round((ox + oy) / 2 - 24)
        m = 2 if newHQ else 0   # 2: the second HQ picture, 1: the mirrored shipyard
        if k == 4:   # a shipyard: on the coast only (user, 2026-11-29)
            place = shipyardPlace(sheetPath, tiles[r * w + c])
            if not place: fail(f'shipyard {obj.get("id")} at {c},{r} must stand on a coast tile (half land, half water)')
            dx, dy, m = place
            px, py = (c - r) * 24 + (h - 1) * 24 + dx, (c + r) * 12 + dy
        blds.append((c, r, k, Owners[owner], px, py, m))
    if len(blds) > MaxBuildings: fail(f'{len(blds)} buildings, at most {MaxBuildings}')
    for p in (1, 2):
        n = sum(1 for b in blds if b[2] == 0 and b[3] == p)
        if n > 1: fail(f'player{p} has {n} HQs, at most one (story maps may have none)')
    if any((c, r) in [b[:2] for b in blds] for c, r, d in decks): fail('a bridge and a building on one tile')
    return w, h, tiles, blds, decks

def sceneryPlace(ox, oy, h):
    # picture left and top of a scenery piece (or building) at object position ox, oy: Tiled draws a tile object with its bottom middle at the point
    return round(ox - oy + h * 24 - 24), round((ox + oy) / 2 - 24)

def texGround(i, j, w, h, tiles, decks):
    # what a ground texture finds on tile (i, j): 'land' (plains, grass, fields, and forest, hill, mountain: there the texture is
    # cut off where the tile shows hill, mountain or trees, see bake()), 'road' (a flat road), or None
    if not (0 <= i < w and 0 <= j < h) or any(d[:2] == (i, j) for d in decks): return None
    t = tiles[j * w + i]
    return 'land' if terrainKind(t) in (0, 1, 2, 6) else 'road' if t in FlatRoads else None

def loadScenery(tmx, w, h, tiles, decks=()):
    # the pieces of the object layer "Scenery": (slot, left, top, sort key x + y), and the ground texture pieces that
    # stand off their tile's middle: (slot, column, row, picture pixels right, down). Tools/story.py and the simulator do not need them.
    name = os.path.basename(tmx)
    root = ET.parse(tmx).getroot()
    first = next((int(ts.get('firstgid')) for ts in root.findall('tileset') if os.path.basename(ts.get('source', '')) == 'tiles.tsx'), 1)
    out, shifted = [], []
    for g in root.findall('objectgroup'):
        if g.get('name') != 'Scenery': continue
        for obj in g.findall('object'):
            slot = int(obj.get('gid', 0)) - first
            if slot not in SceneryNames: sys.exit(f'{name}: scenery object {obj.get("id")} is not a scenery piece of tiles.tsx (slots {sorted(SceneryNames)})')
            ox, oy = float(obj.get('x')), float(obj.get('y'))
            c, r = int((ox - 12) // 24), int((oy - 12) // 24)
            if not (0 <= c < w and 0 <= r < h): sys.exit(f'{name}: scenery object {obj.get("id")} stands outside the map')
            if slot in TextureSlots:
                dx, dy = ox - (24 * c + 24), oy - (24 * r + 24)
                sx, sy = round(dx - dy), round((dx + dy) / 2)
                if sx or sy: shifted.append((slot, c, r, sx, sy)); continue   # any tile of the map, its pixels are cut to the ground (shiftedParts)
                if not texGround(c, r, w, h, tiles, decks): sys.exit(f'{name}: {SceneryNames[slot]} {obj.get("id")} at {c},{r} must stand on plains, grass, fields, forest, hill, mountain or a flat road, no bridge')
                out.append((slot, *sceneryPlace(24 * c + 24, 24 * r + 24, h), 24 * (c + r) + 48))
                continue
            kind = terrainKind(tiles[r * w + c])
            sea = kind == 3
            if (tiles[r * w + c] >= 15 if slot == SceneryBuoy else sea): sys.exit(f'{name}: scenery object {obj.get("id")} ({SceneryNames[slot]}) at {c},{r} must stand on {"sea" if slot == SceneryBuoy else "land"}')
            if slot in DirtSlots and ((ox, oy) != (24 * c + 24, 24 * r + 24) or kind != 0): sys.exit(f'{name}: {SceneryNames[slot]} {obj.get("id")} at {c},{r} must stand on the middle of a plains, grass or field tile')
            out.append((slot, *sceneryPlace(ox, oy, h), ox + oy))
    return sorted(out, key=lambda p: p[3]), shifted

def onGround(x, y):
    # a tile's ground diamond as the terrain pictures draw it, x 0-47, y 0-23: 2 pixels wider a row than a tile's own
    # share, so it lies over the edge of the tiles behind
    return 0 <= y < 24 and 0 <= x < 48 and abs(x + 0.5 - 24) <= 2 * min(y + 1, 24 - y)

def shiftedParts(shifted, w, h, tiles, decks, art):
    # A texture patch off the tile middle: the same pieces as on the grid, all moved by the same picture pixels. Each
    # piece is cut by the tile every pixel is seen on (the frontmost one whose ground covers it), and each part is
    # stamped with that tile's ground, so no tile in front cuts it: (slot, column, row, picture, left, top). Pixels off the
    # map, on other ground or on a bridge are dropped. A road tile takes pixels only when a piece of the same patch
    # (texture and shift) stands on it.
    patch = lambda slot, sx, sy: ((slot - TextureSlots[0]) // 64, sx, sy)
    standing = {(*patch(slot, sx, sy), c, r) for slot, c, r, sx, sy in shifted}
    parts = []
    for slot, c, r, sx, sy in sorted(shifted):
        dx, dy, cut = sy + sx / 2, sy - sx / 2, {}   # the shift on the ground: along the columns, along the rows
        for py in range(32, 56):   # the piece's ground diamond in its 48x64 picture
            for px in range(48):
                color = art[slot].getpixel((px, py))
                if not color[3]: continue
                a, b = (px + 0.5 - 24) / 2, py - 32 + 0.5
                i, j = c + int((b + a + dx) // 24), r + int((b - a + dy) // 24)   # the tile it lies on
                x, y = (c - r) * 24 + sx + px, (c + r) * 12 + sy + py - 32   # from the top of tile (0, 0)'s ground, before the map's left margin
                seen = [(u + v, u, v) for u in (i, i + 1) for v in (j, j + 1)
                        if 0 <= u < w and 0 <= v < h and onGround(x - (u - v) * 24, y - (u + v) * 12)]
                if seen: cut.setdefault(max(seen)[1:], []).append((px, py, color))
        for (i, j), dots in cut.items():
            ground = texGround(i, j, w, h, tiles, decks)
            if not ground or ground == 'road' and (*patch(slot, sx, sy), i, j) not in standing: continue
            part = Image.new('RGBA', (48, 64))
            for px, py, color in dots: part.putpixel((px, py), color)
            parts.append((slot, i, j, part, (c - r) * 24 + (h - 1) * 24 + sx, (c + r) * 12 + sy - 16))
    return parts

def snapShades(im):
    # a custom sprite as the game shows it: 4 grays, each pixel there or see-through
    im = im.convert('RGBA')
    im.putdata([(shade(r, g, b) * 85,) * 3 + (255,) if a >= 128 else (0, 0, 0, 0) for r, g, b, a in im.getdata()])
    return im

def loadCustom(tmx, h):
    # the custom sprites of a map: (pieces layered like scenery, pieces painted on top, their pictures by key)
    name = os.path.basename(tmx)
    root = ET.parse(tmx).getroot()
    props = lambda o: {p.get('name'): p.get('value') for p in o.findall('./properties/property')}
    pictures = {k[len('sprite:'):]: v for k, v in props(root).items() if k.startswith('sprite:')}
    under, over, art = [], [], {}
    for obj in (o for g in root.findall('objectgroup') if g.get('name') == 'Custom' for o in g.findall('object')):
        at = props(obj); sprite = at.get('sprite'); key = ('custom', sprite)
        if sprite not in pictures: sys.exit(f'{name}: custom object {obj.get("id")} shows the sprite "{sprite}", the map holds no such picture')
        if key not in art:
            try: art[key] = snapShades(Image.open(io.BytesIO(base64.b64decode(pictures[sprite]))))
            except (ValueError, OSError): sys.exit(f'{name}: the sprite "{sprite}" is no picture')
        ox, oy = float(obj.get('x')), float(obj.get('y'))
        (over if at.get('top') == 'true' else under).append((key, round(ox - oy + h * 24 - art[key].width / 2), sceneryPlace(ox, oy, h)[1], ox + oy))
    return under, sorted(over, key=lambda p: p[3]), art

def sceneryArt(mapsDir):
    # the pieces' pictures by slot, transparent 48x64
    sheet = loadTileset(os.path.join(mapsDir, 'tiles.tsx'))
    return {slot: sheet[slot] for slot in SceneryNames if slot < len(sheet)}

def landBridgeArt(mapsDir):
    # the 2 bridge pieces for land (48x64, pillars under the deck)
    sheet = loadTileset(os.path.join(mapsDir, 'tiles.tsx'))
    pieces = LandBridge + BridgeJoints
    return [sheet[i] for i in pieces] if len(sheet) > pieces[-1] else []

def cutObjects(im, x, y, terrain, t, tx, ty):
    # A ground texture on a forest, hill or mountain tile lies on the ground around what stands on it: the pixels where the
    # tile (picture at tx, ty) differs from the plains tile are what stands there, the texture is cut out under them.
    plain, tile, out = terrain[15], terrain[t], im.copy()
    for py in range(im.height):
        for px in range(im.width):
            u, v = x + px - tx, y + py - ty
            if 0 <= u < 48 and 0 <= v < 48 and out.getpixel((px, py))[3] and tile.getpixel((u, v)) != plain.getpixel((u, v)): out.putpixel((px, py), (0, 0, 0, 0))
    return out

def bake(w, h, tiles, blds, terrain, buildings, decks=(), bridges=(), scenery=(), pieces=(), over=(), parts=()):
    # Back to front, one diagonal s = c+r at a time: its tiles, then the buildings standing on it.
    # black for 48 pixels past the right edge and 24 past the bottom: the camera may go a tile past the map
    cols, rows = ((w + h) * 24 + 48 + 63) // 64, ((w + h) * 12 + 48 + 63) // 64
    pic = Image.new('RGBA', (cols * 64, rows * 64), (0, 0, 0, 255))
    # Custom sprites that are not on top go onto their own sheet, laid over the picture at the end: flat ground in
    # front never covers them, only what stands up does (it is cut out of the sheet).
    lay = Image.new('RGBA', pic.size) if any(isinstance(p[0], tuple) for p in scenery) else None
    tall = {t: cutTop(terrain[t]) is not None for t in set(tiles)} if lay else {}
    def stand(art, x, y):
        pic.alpha_composite(art, (x, y))
        if lay: lay.paste((0, 0, 0, 0), (x, y, x + art.width, y + art.height), art.getchannel('A').point(lambda a: 255 if a >= 128 else 0))
    for s in range(w + h - 1):
        for c in range(w):
            r = s - c
            if 0 <= r < h:
                t, x = tiles[r * w + c], (c - r) * 24 + (h - 1) * 24
                if tall.get(t): stand(terrain[t], x, s * 12)
                else: pic.alpha_composite(terrain[t], (x, s * 12))
        ground = []
        for k, px, py, key in scenery:
            if k in GroundSlots and key == 24 * s + 48:
                c = (s + (px - (h - 1) * 24) // 24) // 2   # a piece on its tile's middle: px = (c - r) * 24 + (h - 1) * 24
                ground.append((k, pieces[k], px, py + 48 - pieces[k].height, c, s - c))
        ground += [(k, im, x, y, i, j) for k, i, j, im, x, y in parts if i + j == s]
        for k, im, x, y, c, r in sorted(ground, key=lambda p: (p[0] not in TextureSlots, p[0])):
            if k in TextureSlots and terrainKind(tiles[r * w + c]) in (1, 2, 6): im = cutObjects(im, x, y, terrain, tiles[r * w + c], (c - r) * 24 + (h - 1) * 24, (c + r) * 12)
            pic.alpha_composite(im, (x, y))   # ground pieces lie on their own tile, textures in slot order under a dirt road: art of the tiles in front still covers them
        for k, px, py, key in scenery:   # a flat piece lies over the diagonals before and after its own: right after the terrain of the next one
            if k in FlatSlots and min(min(max(round(key / 24 - 2), 0), w + h - 2) + 1, w + h - 2) == s: pic.alpha_composite(pieces[k], (px, py + 48 - pieces[k].height))
        for c, r, d in decks:
            if c + r == s: stand(bridges[d], (c - r) * 24 + (h - 1) * 24, s * 12 - 16)
        for b in sorted((b for b in blds if b[0] + b[1] == s), key=lambda b: b[4]):
            art = buildings[picture(*b[2:4], *b[6:])]   # each side its own HQ, the mirrored shipyard
            stand(art, b[4], b[5] + 48 - art.height)
        for k, px, py, key in scenery:   # free pieces, back to front, after the buildings of the diagonal their middle is on
            if k in FlatSlots or k in GroundSlots or min(max(round(key / 24 - 2), 0), w + h - 2) != s: continue
            if isinstance(k, tuple): lay.alpha_composite(pieces[k], (px, py + 48 - pieces[k].height))   # a custom sprite
            else: stand(pieces[k], px, py + 48 - pieces[k].height)   # a piece on the map's edge may round past the first or last diagonal
    if lay: pic.alpha_composite(lay)
    for k, px, py, key in over:   # custom sprites painted on top of the whole picture
        pic.alpha_composite(pieces[k], (px, py + 48 - pieces[k].height))
    return pic, cols, rows

# The sea: plain light gray with sun glints that grow and fade, WaveSteps pictures a round (user, 2026-11-29).
# The sea repeats every (24, 12) and (48, 0) on the map picture, so a pattern on one 48x12 cell (cell()) is seamless.
# Water pixels of a tile: where it matches the sea tile (0) in light gray or white, without white that touches
# land white (land and the old wave lines share white). The old wave lines of terrain.png are not shown in the game.
WaveSteps = 16
LG, WH = (170, 170, 170, 255), (255, 255, 255, 255)
Glints = ((4, 1), (28, 7), (16, 4), (40, 10), (10, 9), (34, 2))   # spread over the cell, starts evenly over the round
Beat = (0, 1, 2, 3, 4, 4, 3, 2, 1, 0, 0, 0, 0, 0, 0, 0)          # glint length over the round

def cell(x, y):
    k = y // 12
    return (x - 24 * k) % 48, y - 12 * k

def glintsAt(step):
    lit = set()
    for i, (gx, gy) in enumerate(Glints):
        n = Beat[(step - i * WaveSteps // len(Glints)) % WaveSteps]
        lit.update(((gx + j - n // 2) % 48, gy) for j in range(n))
    return lit

def waterMask(tile, sea):
    m = []
    for y in range(48):
        for x in range(48):
            p = sea.getpixel((x, y))
            if p not in (LG, WH) or tile.getpixel((x, y)) != p: continue
            if p == WH and any(0 <= x + a < 48 and 0 <= y + b < 48 and tile.getpixel((x + a, y + b)) == WH
                               and sea.getpixel((x + a, y + b)) != WH for a, b in ((1, 0), (-1, 0), (0, 1), (0, -1))): continue
            m.append((x, y))
    return m

def water(terrain):
    # the terrain tiles of each wave step: tiles 0-14 (sea and shore) and the river tiles with glints on their water
    wet = list(range(15)) + list(RiverIds)
    masks = [waterMask(terrain[t], terrain[0]) for t in wet]
    steps = []
    for step in range(WaveSteps):
        lit, tiles = glintsAt(step), list(terrain)
        for t, m in zip(wet, masks):
            tiles[t] = terrain[t].copy()
            for x, y in m: tiles[t].putpixel((x, y), WH if cell(x, y) in lit else LG)
        steps.append(tiles)
    return steps

# Route maps for the AI, the old game's floodFrom (Arduwars 1.1) made ahead: per move class (0 foot: kinds 0-2,
# 1 wheels: 3-9, 2 air: 10-12, 3 ship: 13-15) and per building (game order), one byte per tile, row by row:
# the moves left after travelling from the building to the tile with 127 moves, 0 = no way. Higher is closer.
# The building's tile always gets 127. Forest and hill cost 2, a mountain leaves at most 2 (so with 127 moves
# a route ends soon after a mountain, as in the old game). A shipyard tile is open to every class (Rules.h).
# Units do not block, unlike the old game's flood.
ClassBits = [0b11100111, 0b11100011, 0b11111111, 0b10011000]
FarAway = 127

def leftAfter(t, left):
    if t in (1, 6): left -= 1
    elif t == 2 and left > 2: left = 2
    return left - 1

def routes(w, h, kinds, blds):
    out = bytearray()
    for ci, bits in enumerate(ClassBits):
        for b in blds:
            left = [0] * (w * h)
            left[b[1] * w + b[0]] = FarAway
            for m in range(FarAway, 0, -1):   # each tile spreads once, most moves first
                for i in range(w * h):
                    if left[i] != m: continue
                    l = leftAfter(0 if ci == 2 else kinds[i], m)   # class 2 flies: the ground costs nothing
                    if l <= 0: continue
                    c, r = i % w, i // w
                    for nc, nr in ((c + 1, r), (c, r + 1), (c - 1, r), (c, r - 1)):
                        n = nr * w + nc
                        if 0 <= nc < w and 0 <= nr < h and l > left[n] and bits >> kinds[n] & 1: left[n] = l
            out += bytes(left)
    return out

Rev = bytes(int(f'{i:08b}'[::-1], 2) for i in range(256))

def blocks(pic, cols, rows):
    # 32x32 blocks in graysprite order: per layer, per 8-row page, one byte per column, top pixel in bit 0.
    # cols, rows: the picture's size in 64x64 squares, each gives 2x2 blocks.
    cols, rows = cols * 2, rows * 2
    gray = pic.convert('L').transpose(Image.Transpose.TRANSPOSE)   # columns become rows
    out = []
    planes = []
    for layer in range(LAYERS):
        bits = gray.point(lambda v, l=layer: 255 if lit((v * 3 + 127) // 255, l) else 0).convert('1').tobytes()
        planes.append(bits)
    rb = rows * 4   # bytes per transposed row (one per page)
    for br in range(rows):
        for bc in range(cols):
            data = bytearray()
            for bits in planes:
                for p in range(4):
                    base = br * 4 + p
                    data += bytes(Rev[bits[(bc * 32 + x) * rb + base]] for x in range(32))
            out.append(bytes(data))
    return out

# What loadMap in MapView.h copies straight into RAM: tallBits (128 bytes, bit r * 32 + c: the tile has a top),
# match.viewX and viewY (each side's camera on its HQ, as centerOn puts it, int16 low byte first; a side
# without an HQ: on its first start unit, starts = {owner: (c, r)}) and one byte per building as AWBuilding holds
# it (owner + 4 * capture points: HQ 20, others 15).
def unitStarts(tmx):
    # each side's first start unit in the object layer "units" (tools/story.py reads it): {owner: (c, r)}
    starts = {}
    for g in ET.parse(tmx).getroot().findall('objectgroup'):
        if g.get('name') != 'units': continue
        for o in g.findall('object'):
            owner = Owners.get(o.get('type', o.get('class', '')), 0)
            if owner: starts.setdefault(owner, (int(float(o.get('x')) // 24), int(float(o.get('y')) // 24)))
    return starts

def facing(c, r, hc, hr):
    # face() in Turn.h: 0 front-right, 1 front-left, 2 back-left, 3 back-right
    dc, dr, f = hc - c, hr - r, 0
    if dc < 0: dc, f = -dc, 2
    if dr < 0:
        dr = -dr
        if dr > dc: f = 3
    elif dr > dc: f = 1
    return f

def startSetup(tmx, w, h, tiles, blds):
    # a map's own settings: money (2 x uint16 low byte first, in hundreds), each side's start units as AWUnit bytes
    # (Match.h), the reinforcements (a count, then per unit its day, its side 0 or 1 and the AWUnit: Turn.h reinforce).
    # A record with side 2 ends a unit's hold on that day.
    name = os.path.basename(tmx)
    def fail(msg): sys.exit(f'{name}: {msg}')
    root = ET.parse(tmx).getroot()
    firstgid = {os.path.basename(ts.get('source', '')): int(ts.get('firstgid')) for ts in root.findall('tileset')}
    props = {p.get('name'): p.get('value') for p in root.findall('./properties/property')}
    money = [int(props.get(f'money{p}', 1000)) // 100 for p in (1, 2)]
    if not all(0 <= v <= 255 for v in money): fail('money1 and money2 are 0 to 25500')
    units, late, taken = ([], []), [], set()
    hq = {b[3]: (b[0], b[1]) for b in blds if b[2] == 0 and b[3]}
    high = {(b[0], b[1]) for b in blds}
    for obj in (o for g in root.findall('objectgroup') if g.get('name') == 'units' for o in g.findall('object')):
        if 'units.tsx' not in firstgid: fail('the units layer needs the tileset units.tsx')
        kind = (int(obj.get('gid', 0)) - firstgid['units.tsx']) // 4
        c, r = int(float(obj.get('x')) // 24), int(float(obj.get('y')) // 24)
        owner = Owners.get(obj.get('type', obj.get('class', '')), 0)
        if not owner or not 0 <= kind < 19: fail(f'unit {obj.get("id")} needs Class player1 or player2')
        if not (0 <= c < w and 0 <= r < h) or (c, r) in taken: fail(f'unit {obj.get("id")} stands off the map or on another unit')
        taken.add((c, r))
        fp, dp = (obj.find(f"./properties/property[@name='{n}']") for n in ('facing', 'day'))
        if fp is not None and not 0 <= int(fp.get('value')) <= 3: fail(f'unit {obj.get("id")} has facing {fp.get("value")}, it is 0 to 3')
        face = int(fp.get('value')) if fp is not None else facing(c, r, *hq.get(3 - owner, (0, 0)))
        day = int(dp.get('value')) if dp is not None else 0
        if day and not 2 <= day <= 255: fail(f'unit {obj.get("id")} has day {day}, a reinforcement comes on day 2 to 255')
        if day and obj.get('name') == 'ESCORT': fail('the ESCORT unit cannot be a reinforcement')
        up = tiles[r * w + c] == MountainTile or (c, r) in high
        hp = obj.find("./properties/property[@name='hold']")
        hold = hp.get('value', '') if hp is not None and owner == 2 else ''   # hold position: 'true' for good, or the day it ends
        until = int(hold) if hold.isdigit() else 0
        if hold.isdigit() and not max(2, day + 1) <= until <= 255: fail(f'unit {obj.get("id")} holds until day {hold}, it is day 2 to 255, after the day it arrives')
        held = hold == 'true' or until > 0
        # AWUnit, 4 bytes, bit fields from the low bit: c 5, moved, fortified, seen | r 5, high, facing 2 | kind | health
        # (player 2's seen bit is free, a held unit has it set)
        raw = bytes([c | held << 7, r | up << 5 | face << 6, kind, FullHealth])
        if day: late.append(bytes([day, owner - 1]) + raw)
        elif obj.get('name') == 'ESCORT': units[owner - 1].insert(0, raw)   # the escorted unit is player 1's first (Turn.h)
        else: units[owner - 1].append(raw)
        if until: late.append(bytes([until, 2]) + raw)
    if any(len(u) > MaxUnits for u in units): fail(f'more than {MaxUnits} units on a side')
    if len(late) > 255: fail('more than 255 reinforcements and timed holds')
    return bytes([money[0], 0, money[1], 0]), [b''.join(u) for u in units], bytes([len(late)]) + b''.join(late)

def startData(w, h, grid, blds, starts={}, setup=(bytes([10, 0, 10, 0]), [b'', b''])):
    tall = bytearray(MaxSize * MaxSize // 8)
    for r in range(h):
        for c in range(w):
            if grid[r * w + c] >> 4: tall[r * 4 + c // 8] |= 1 << (c & 7)
    view = [0, 0, 0, 0]   # x of player 1 and 2, then y
    for c, r, k, o in [(c, r, 0, o) for o, (c, r) in starts.items()] + [b[:4] for b in blds]:
        if k == 0 and o:
            view[o - 1] = (c - r) * 24 + (h - 1) * 24 + 24 - 64   # tileX + 24 - WIDTH / 2
            view[o + 1] = (c + r) * 12 + 28 - 35                  # tileY + 28 - CenterY
    views = b''.join((v & 0xFFFF).to_bytes(2, 'little') for v in view)
    # then AWMatch's block from money to the units, as Match.h lays it out: money, views, unit counts, units
    money, units = setup
    block = money + views + bytes([len(u) // 4 for u in units]) + b''.join(u.ljust(4 * MaxUnits, b'\0') for u in units)
    return bytes(tall) + block + bytes(o + 4 * (15 if k else 20) for c, r, k, o, px, py, *_ in blds)

def testSetup():
    assert [facing(5, 5, *t) for t in ((9, 6), (6, 9), (1, 4), (4, 1))] == [0, 1, 2, 3]
    with tempfile.TemporaryDirectory() as d:
        path = os.path.join(d, 'm.tmx')
        def setup(objs, money='', blds=((2, 1, 1, 0, 0, 0, 0), (3, 3, 0, 2, 0, 0, 0))):   # a city on 2,1, player 2's HQ on 3,3
            open(path, 'w').write(f'<map>{money}<tileset firstgid="1" source="tiles.tsx"/><tileset firstgid="60" source="units.tsx"/><objectgroup name="units">{objs}</objectgroup></map>')
            return startSetup(path, 4, 4, [0] * 15 + [MountainTile], list(blds))
        assert setup('', blds=()) == (bytes([10, 0, 10, 0]), [b'', b''], bytes([0]))   # no settings: 1000 money, no units
        money, units, late = setup('<object gid="60" type="player1" x="48" y="24"/><object name="ESCORT" gid="64" type="player1" x="0" y="0"/>'
                                   '<object gid="60" type="player2" x="72" y="72"><properties><property name="day" value="3"/></properties></object>',
                                   '<properties><property name="money1" value="5000"/><property name="money2" value="300"/></properties>')
        assert money == bytes([50, 0, 3, 0]) and units[1] == b''
        assert units[0][2:4] == bytes([1, 10]) and units[0][4:] == bytes([2, 1 | 32 | 1 << 6, 0, 10])   # the escort first, the other one high on the city
        assert late[:3] == bytes([1, 3, 1]) and late[4] & 32   # on the mountain tile
        late = setup('<object gid="60" type="player1" x="24" y="0"><properties><property name="day" value="2"/></properties></object>')[2]
        assert late[:3] == bytes([1, 2, 0])   # a player 1 reinforcement: day 2, side 0
        held = setup('<object gid="60" type="player2" x="24" y="0"><properties><property name="hold" type="bool" value="true"/></properties></object>'
                     '<object gid="60" type="player1" x="48" y="0"><properties><property name="hold" type="bool" value="true"/></properties></object>')
        assert held[1][1][0] == 1 | 128 and held[1][0][0] == 2   # player 2's unit holds (its seen bit), player 1's flag is ignored
        assert held[2] == bytes([0])   # for good: no release
        hold6 = '<object gid="60" type="player2" x="24" y="0"><properties><property name="hold" type="int" value="6"/>{}</properties></object>'
        _, units, late = setup(hold6.format(''))
        assert units[1][0] == 1 | 128 and late == bytes([1, 6, 2]) + units[1]   # holds, released on day 6
        late = setup(hold6.format('<property name="day" type="int" value="3"/>'))[2]
        assert late[:3] == bytes([2, 3, 1]) and late[7:9] == bytes([6, 2]) and late[3] & 128   # arrives day 3 holding, moves from day 6
        for bad in (hold6.replace('"6"', '"1"'), hold6.format('<property name="day" type="int" value="6"/>')):
            try: setup(bad.replace('{}', '')); assert False
            except SystemExit: pass
        try: setup('<object name="ESCORT" gid="60" type="player1" x="0" y="0"><properties><property name="day" value="2"/></properties></object>'); assert False
        except SystemExit: pass
        try: setup('<object gid="60" type="player1" x="0" y="0"/>' * 2); assert False
        except SystemExit: pass

def main(mapsDir, fxDir):
    terrain, sheet = loadSheet(mapsDir)
    buildings = sheet[:SheetHQ2] + [sheet[SheetLab], sheet[SheetHQ2], ImageOps.mirror(sheet[4])]   # the kinds, player 2's HQ, the mirrored shipyard
    newHQs = sheet[-2:]
    bridges = sheet[SheetBridge:SheetBridge + 2] + landBridgeArt(mapsDir)
    pieces = sceneryArt(mapsDir)
    # tops: building pictures first (kinds, then player 2's HQ), then terrain tiles with a top
    tops = [cutTop(b) for b in buildings]
    assert all(tops), 'every building needs art above its ground diamond'
    topOf = {}
    for i, t in enumerate(terrain[:TerrainTiles]):   # the decoration tiles have no top
        top = cutTop(t) if i != HillTile else None   # all tops are taken: a unit right behind a hill is drawn over its tip
        if top:
            topOf[i] = len(tops)
            tops.append(top)
    assert len(tops) <= NewHQ1, f'at most {NewHQ1} tops before the second HQ pictures'
    tops += [tops[-1]] * (NewHQ1 - len(tops)) + [cutTop(b) for b in newHQs]   # unused numbers keep a copy
    buildings += [Image.new('RGBA', (48, 64))] * (NewHQ1 - len(buildings)) + newHQs   # picture numbers 8-13 are no buildings
    for i in (0, HQ2, NewHQ1, NewHQ2): tops[i] = (seeThrough(tops[i][0]),) + tops[i][1:]
    data, table = bytearray(), []
    for pic, x, y in tops:
        b, masked = convert(pic, pic.width, pic.height)
        if not masked: b = [v for byte in b for v in (byte, 255)]   # opaque: every pixel shows
        table.append(f'  {{ {x}, {y}, {pic.width}, {pic.height}, {len(data)} }},')
        data += bytes(b)
    open(os.path.join(fxDir, 'mapTops.bin'), 'wb').write(data)
    # covers: each building picture down to the middle line of its tile (tile rows -20 to 27), drawn over the
    # cursor on its own tile, so the building hides the cursor's back half. The HQs above the ground in a checker.
    covers = Image.new('RGBA', (48, 48 * len(buildings)))
    for i, b in enumerate(buildings):
        f = b.convert('RGBA').crop((0, b.height - 68, 48, b.height - 20))
        for y in range(48):
            for x in range(48):
                if i in (0, HQ2, NewHQ1, NewHQ2) and (x + y) % 2 and y - 20 + 1.5 < 16 + abs(x + 0.5 - 24) / 2: f.putpixel((x, y), (0, 0, 0, 0))
        covers.paste(f, (0, 48 * i))
    open(os.path.join(fxDir, 'covers.bin'), 'wb').write(bytes(convert(covers, 48, 48, True)[0]))
    open(os.path.join(fxDir, 'mapTops.h'), 'w').write(
        '// Made by tools/mapconv.py. Do not edit.\n'
        '// Tops in mapTops on the FX chip: building kinds first, then trees and mountains.\n'
        '// Place in the 48x48 tile picture (y below 0: above it), size, start in mapTops. 2 frames (one per layer), with mask.\n'
        'struct AWTop { uint8_t x; %s y; uint8_t w, h; uint16_t start; };\n' % ('int8_t' if any(t[2] < 0 for t in tops) else 'uint8_t') +
        'const AWTop mapTopTable[] PROGMEM = {\n' + '\n'.join(table) + '\n};\n')

    files = mapFiles(mapsDir)
    if not files: sys.exit(f'no maps in {mapsDir}')
    pool, index, routeFiles = [], {}, []
    plain = [f for f in files if not f.startswith('Story/')]
    lines, texts = mapLines(mapsDir, plain)   # the lists' lines (headings and maps) and their texts: then the goal lines. A text number is its place + 1
    def textNumber(t): return 1 + sum(len(x) + 1 for x in texts[:t])
    waves = water(terrain)
    txt = ['// Maps for the FX chip. Made by tools/mapconv.py from the Tiled maps in Assets/MapData. Do not edit.',
           '// mapList: count, then the address of each map record. mapLists: per list (1 PLAYER, 2 PLAYER) its place in mapLines,',
           '// its line count and the text number of its first line (low byte first, AWList in Title.h). mapLines: per line the map',
           '// it picks, 255 for a category heading. The lines\' texts and the goal lines are in mapText.txt.',
           '// A map record: width, height, block columns, block rows, building count, then 4 addresses: the block table,',
           '// the route maps (mapNRoutes.bin, see tools/mapconv.py), mapNFirst and mapNBuildings. Then what loadMap copies',
           '// straight into RAM: the tall tiles (128 bytes, bit row * 32 + column: the tile has a top), AWMatch from money to',
           '// the units (the map\'s money, each side\'s first view on its HQ, unit counts, start units), one byte per building',
           '// (start owner + 4 * capture points), match.goal and match.goalLine (the goal line\'s text number, low byte first,',
           '// 0 none). Then one byte per tile row by row (top',
           '// frame + 1 in the high 4 bits, 0 for none, terrain kind in the low 4 bits) and the reinforcements (a count, then',
           '// per unit its day, its side 0 or 1 and the AWUnit, side 2: the day a held unit stops holding).',
           '// mapNFirst: per diagonal c+r the index of its first building (width + height - 1 bytes).',
           '// mapNBuildings: 7 bytes per building, back to front: column, row, kind + 16 * picture (its top in mapTops.h),',
           '// picture x and y on the map picture (int16). The block table holds one uint16 per 32x32 block, low byte first',
           f'// (index in mapBlocks, draw frame index * 2 + layer) row by row, then the same for the next wave step ({WaveSteps} tables).',
           'mapBlocks = raw_t "mapBlocks.bin"',
           'mapTops = raw_t "mapTops.bin"   // tops, see mapTops.h',
           'covers = raw_t "covers.bin"   // per building picture: its part down to its tile\'s middle line, 48x48, 2 frames with mask']
    headLines = len(txt)
    for i, f in enumerate(files):
        w, h, tiles, blds, decks = loadMap(os.path.join(mapsDir, f), terrain, buildings)
        scenery, shifted = loadScenery(os.path.join(mapsDir, f), w, h, tiles, decks)
        parts = shiftedParts(shifted, w, h, tiles, decks, pieces)
        under, over, custom = loadCustom(os.path.join(mapsDir, f), h)
        scenery = sorted(scenery + under, key=lambda p: p[3])
        steps = []
        for tl in waves:
            pic, cols, rows = bake(w, h, tiles, blds, tl, buildings, decks, bridges, scenery, {**pieces, **custom}, over, parts)
            ids = []
            for b in blocks(pic, cols, rows):
                if b not in index: index[b] = len(pool); pool.append(b)
                ids.append(index[b])
            steps.append(ids)
        ids = [i for s in steps for i in s]   # a whole block table per wave step
        goal, line = mapGoal(os.path.join(mapsDir, f))
        if line and line not in texts: texts.append(line)
        at = textNumber(texts.index(line)) if line else 0
        goal += bytes([at & 255, at >> 8])   # match.goal, match.goalLine
        grid = [((topOf[t] + 1) << 4 if t in topOf else 0) | terrainKind(t) for t in tiles]
        for c, r, d in decks: grid[r * w + c] = Road | Bridge   # a bridge is a road, units stand on its deck (liftAt)
        txt.append(f'map{i}Blocks = uint8_t ' + ', '.join(f'{v & 255}, {v >> 8}' for v in ids))   # low byte first: the game reads them straight into RAM
        # buildings back to front, with the index of the first building on each diagonal c+r
        blds.sort(key=lambda b: (b[0] + b[1], b[4]))
        kinds = [g & 7 for g in grid]
        for b in blds:
            if b[2] == 4: kinds[b[1] * w + b[0]] = 7   # Shipyard, as in Rules.h
        routeFiles.append((f'map{i}Routes', routes(w, h, kinds, blds)))
        first = [next((j for j, b in enumerate(blds) if b[0] + b[1] >= s), len(blds)) for s in range(w + h - 1)]
        txt.append(f'map{i}First = uint8_t ' + ', '.join(map(str, first)))
        for j, (c, r, k, o, px, py, m) in enumerate(blds):   # game kind + 16 * picture
            txt.append((f'map{i}Buildings = ' if j == 0 else '') + f'uint8_t {c}, {r}, {k + 16 * picture(k, o, m)}')
            txt.append(f'int16_t {px}, {py}')
        if not blds: txt.append(f'map{i}Buildings = uint8_t 0')   # a map without buildings: the name must still exist
        # the record: the FX data tool needs a name defined before it is used, so the two tables above come first
        txt.append(f'map{i} = uint8_t {w}, {h}, {cols * 2}, {rows * 2}, {len(blds)}')
        txt.append(f'uint24_t map{i}Blocks, map{i}Routes, map{i}First, map{i}Buildings')
        money, units, reinforce = startSetup(os.path.join(mapsDir, f), w, h, tiles, blds)
        txt.append('uint8_t ' + ', '.join(map(str, startData(w, h, grid, blds, unitStarts(os.path.join(mapsDir, f)), (money, units)) + goal)))
        for r in range(h): txt.append('uint8_t ' + ', '.join(map(str, grid[r * w:(r + 1) * w])))
        txt.append('uint8_t ' + ', '.join(map(str, reinforce)))   # right after the tiles
        print(f'map {f}: {w}x{h}, {len(blds)} buildings, {cols * 2}x{rows * 2} blocks')
    # the route maps go before the records: the FX data tool needs a name defined before it is used
    for k, (name, data) in enumerate(routeFiles):
        open(os.path.join(fxDir, name + '.bin'), 'wb').write(data)
        txt.insert(headLines + k, f'{name} = raw_t "{name}.bin"')
    lists = mapLists(mapsDir, plain)
    at = 0
    for run, rows in lines:   # per list: its place in mapLines, its line count, its first text
        txt.append(('mapLists = ' if at == 0 else '') + f'uint8_t {at}, {len(rows)}, {textNumber(run) & 255}, {textNumber(run) >> 8}')
        at += len(rows)
    txt.append('mapLines = uint8_t ' + ', '.join(str(m) for _, rows in lines for m in rows))
    open(os.path.join(fxDir, 'mapText.txt'), 'w').write('// Made by tools/mapconv.py: the lists\' lines (category headings and map names), then the goal lines. Do not edit.\n'
        + ''.join(('mapText = ' if i == 0 else '') + f"string '{t}'\n" for i, t in enumerate(texts)))
    txt.append(f'mapList = uint8_t {len(files)}')
    txt.append('uint24_t ' + ', '.join(f'map{i}' for i in range(len(files))))
    if len(pool) * LAYERS > 65536: sys.exit(f'too many different map blocks: {len(pool)}')   # the frame number is a uint16
    open(os.path.join(fxDir, 'mapBlocks.bin'), 'wb').write(b''.join(pool))
    open(os.path.join(fxDir, 'maps.txt'), 'w').write('\n'.join(txt) + '\n')
    print(f'maps: {len(files)}, {len(pool)} different blocks, {len(pool) * 128 * LAYERS} bytes')

def testGoals():
    assert goalLine('DAYS 8') == ('DAYS', 8, 'HOLD UNTIL DAY 8') and goalLine('TAKE LAB')[2] == 'TAKE THE LAB' and goalLine('ESCORT PIP TO PORT')[2] == 'ESCORT PIP TO PORT'
    for bad in ('DESTROY', 'ESCORT', 'TAKE THE VERY LONG BUILDING', 'WIN'):
        try: goalLine(bad); assert False, bad
        except ValueError: pass
    with tempfile.TemporaryDirectory() as d:
        def tmx(name, props):
            open(os.path.join(d, name), 'w').write('<map width="4" height="4"><properties>' + ''.join(f'<property name="{k}" value="{v}"/>' for k, v in props.items()) + '</properties></map>')
        tmx('a.tmx', {}); tmx('b.tmx', {'twoPlayer': 'false'}); tmx('c.tmx', {'onePlayer': 'false'}); tmx('d.tmx', {'onePlayer': 'false', 'twoPlayer': 'false'})
        assert mapFiles(d) == ['b.tmx', 'a.tmx', 'c.tmx', 'd.tmx'] and mapLists(d, mapFiles(d)) == ((0, 2), (1, 2))
        tmx('a.tmx', {'category': 'Zed'})   # a heading before each category, a map without one goes last under OTHER
        assert mapLines(d, mapFiles(d)) == ([(0, [255, 1, 255, 0]), (4, [255, 1, 255, 2])], ['ZED', 'A', 'OTHER', 'B', 'ZED', 'A', 'OTHER', 'C'])
        tmx('a.tmx', {})
        assert mapGoal(os.path.join(d, 'a.tmx')) == (bytes(3), None)
        tmx('a.tmx', {'goal': 'DAYS 9'})
        assert mapGoal(os.path.join(d, 'a.tmx')) == (bytes([1, 9, 0]), 'HOLD UNTIL DAY 9')

def test():
    testSetup()
    testGoals()
    # blocks(): a 64x64 picture gives 4 blocks of 32x32. One white pixel at (1, 9) lands in block 0, page 1, column 1, bit 1, both layers
    pic = Image.new('RGBA', (64, 64), (0, 0, 0, 255))
    pic.putpixel((1, 9), (255, 255, 255, 255))
    pic.putpixel((33, 41), (255, 255, 255, 255))
    bs = blocks(pic, 1, 1)
    assert len(bs) == 4 and all(len(b) == 128 * LAYERS for b in bs) and bs[0] == bs[3] and bs[1] == bs[2] == bytes(128 * LAYERS)
    for layer in range(LAYERS):
        assert bs[0][layer * 128 + 32 + 1] == 2 and sum(bs[0][layer * 128:(layer + 1) * 128]) == 2
    # light gray lights layer 1 only
    pic.putpixel((1, 9), (170, 170, 170, 255))
    b = blocks(pic, 1, 1)[0]
    assert [b[layer * 128 + 33] for layer in range(LAYERS)] == [0, 2]
    assert terrainKind(0) == 3 and terrainKind(15) == 0 and terrainKind(17) == 1 and terrainKind(30) == 5
    assert terrainKind(18) == 6 and terrainKind(19) == 2
    assert [terrainKind(TerrainTiles + i) for i in range(len(ExtraKinds))] == ExtraKinds and list(ExtraSlots)[0] == 50
    # a road end is a road (terrain kind 5, a ground texture may lie on it) and its picture is in the baker's list
    assert all(terrainKind(ExtraId[s]) == 5 and ExtraId[s] in FlatRoads for s in RoadEnds) and len(ExtraSlots) == len(ExtraKinds)
    # a piece at the map's far corner (its x + y past the last diagonal) is still stamped
    ground = Image.new('RGBA', (48, 48)); dot = Image.new('RGBA', (48, 64)); dot.putpixel((24, 63), (255, 0, 0, 255))
    for ox, oy in ((24, 24), (24 * 2 + 20, 24 * 2 + 20), (-6, -6)):
        pic = bake(2, 2, [0] * 4, [], [ground], [], (), (), [(0, *sceneryPlace(ox, oy, 2), ox + oy)], {0: dot})[0]
        assert (255, 0, 0, 255) in set(pic.getdata()), (ox, oy)
    # a flat piece (field) is not cut by the terrain of the next diagonal, an upright piece of the same place is
    wall = Image.new('RGBA', (48, 48), (255, 255, 255, 255)); dot2 = Image.new('RGBA', (48, 64)); dot2.putpixel((26, 36), (255, 0, 0, 255))
    for slot, seen in ((97, True), (54, False)):
        pic = bake(2, 2, [0] * 4, [], [wall], [], (), (), [(slot, *sceneryPlace(24, 24, 2), 48)], {slot: dot2})[0]
        assert ((255, 0, 0, 255) in set(pic.getdata())) == seen, slot
    # a dirt road is cut by the tile in front of it (unlike a field)
    pic = bake(2, 2, [0] * 4, [], [wall], [], (), (), [(116, *sceneryPlace(24, 24, 2), 48)], {116: dot2})[0]
    assert (255, 0, 0, 255) not in set(pic.getdata())
    # cracked earth lies under a dirt road on the same tile, whatever their order in the file
    low = Image.new('RGBA', (48, 64)); low.putpixel((24, 44), (0, 0, 255, 255)); top = Image.new('RGBA', (48, 64)); top.putpixel((24, 44), (255, 0, 0, 255))
    pic = bake(2, 2, [0] * 4, [], [ground], [], (), (), [(116, *sceneryPlace(24, 24, 2), 48), (135, *sceneryPlace(24, 24, 2), 48)], {116: top, 135: low})[0]
    assert (255, 0, 0, 255) in set(pic.getdata()) and (0, 0, 255, 255) not in set(pic.getdata())
    # ground textures: on a tile middle only on land, forest, hill, mountain or a flat road, not on a ramp, water or under a bridge
    assert [texGround(0, 0, 1, 1, [t], ()) for t in (15, 30, 36, 17, 18, 19, 0)] == ['land', 'road', None, 'land', 'land', 'land', None]
    assert texGround(0, 0, 1, 1, [15], [(0, 0, 2)]) is None and texGround(1, 0, 1, 1, [15], ()) is None
    # off the middle: cut by the tile under each pixel, so no tile in front cuts it
    full = Image.new('RGBA', (48, 64)); flat = Image.new('RGBA', (48, 48))
    for y in range(24):
        for x in range(48):
            if abs(x + 0.5 - 24) / 24 + abs(y + 0.5 - 12) / 12 <= 1: full.putpixel((x, 32 + y), (255, 0, 0, 255)); flat.putpixel((x, 16 + y), (255, 255, 255, 255))
    count = lambda im: sum(1 for p in im.getdata() if p == (255, 0, 0, 255))
    def shown(cells, tiles):
        terrain = {t: flat for t in tiles}
        return count(bake(3, 3, tiles, [], terrain, [], parts=shiftedParts(cells, 3, 3, tiles, (), {135: full}))[0])
    land, middle = [15] * 9, [(135, 1, 1, 10, 3)]
    assert shown(middle, land) == count(full)
    assert 0 < shown(middle, land[:5] + [0] + land[6:]) < count(full)   # pixels on a water tile (2, 1) are dropped
    assert shown(middle, land[:5] + [17] + land[6:]) == count(full)   # a forest tile takes them (its art here is the plain tile)
    # on a hill the texture lies on the ground around the hill: cut out where the tile differs from the plains tile
    hill = flat.copy(); hill.putpixel((24, 28), (0, 0, 0, 255))
    def under(tile, make):
        pic = bake(3, 3, land[:4] + [18] + land[5:], [], {15: flat, 18: tile}, [], scenery=[(135, *sceneryPlace(24 * 1 + 24, 24 * 1 + 24, 3), 24 * 2 + 48)], pieces={135: full})[0]
        return count(pic), pic.getpixel((72, 52))   # tile (1, 1) of a 3 high map: its art at x 48, y 24, the mark at 24, 28 in it
    assert under(hill, 0)[0] == count(full) - 1 and under(hill, 0)[1] == (0, 0, 0, 255) and under(flat, 0)[0] == count(full)
    assert 0 < shown([(135, 0, 0, 0, -6)], land) < count(full)   # and the ones off the map
    # a road tile takes them only when a piece of the patch stands on it
    roadAt = lambda i: [30 if k == i else 15 for k in range(9)]
    assert shown(middle, roadAt(5)) < count(full) and shown(middle + [(135, 2, 1, 10, 3)], roadAt(5)) > count(full)
    # a scenery piece centred on tile (2, 1) of a 4 high map sits where a building does
    assert sceneryPlace(24 * 2 + 24, 24 * 1 + 24, 4) == ((2 - 1) * 24 + 3 * 24, (2 + 1) * 12) and sceneryPlace(60, 60, 4) == (72, 36)
    # routes: a 3x1 strip plains, forest, plains from a building on the left: 127, 126, 124
    assert list(routes(3, 1, [0, 1, 0], [(0, 0, 1, 0, 0, 0)])[:3]) == [127, 126, 124]
    # ships stay off land, a mountain leaves at most 2
    assert list(routes(3, 1, [3, 0, 3], [(0, 0, 1, 0, 0, 0)])[9:12]) == [127, 0, 0]
    assert list(routes(4, 1, [0, 2, 0, 0], [(0, 0, 1, 0, 0, 0)])[:4]) == [127, 126, 1, 0]
    # startData: a top on tile (9, 1) sets bit 1 of byte 5, player 2's HQ on (2, 1) of a 4 high map, a city of player 1
    d = startData(10, 4, [0] * 19 + [0x21] + [0] * 20, [(2, 1, 0, 2, 0, 0), (0, 0, 1, 1, 0, 0)])
    assert d[5] == 2 and sum(d[:128]) == 2 and len(d) == 128 + 206 + 2 and d[128:132] == bytes([10, 0, 10, 0]) and not sum(d[140:334])
    assert d[132:140] == bytes([0, 0, 56, 0, 0, 0, 29, 0]) and d[334:] == bytes([2 + 80, 1 + 60])
    # no HQ: the view on the first start unit, an HQ wins over it
    assert startData(10, 4, [0] * 40, [(2, 1, 0, 2, 0, 0)], {1: (2, 1), 2: (0, 0)})[132:140] == bytes([56, 0, 56, 0, 29, 0, 29, 0])
    # the sea cell: a step along a tile edge lands on the same cell, glints start evenly
    assert cell(5, 3) == cell(29, 15) == cell(53, 3) == cell(-19, -9)
    assert len(glintsAt(0)) == sum(Beat[(-i * WaveSteps // len(Glints)) % WaveSteps] for i in range(len(Glints)))
    # custom sprites: any size, snapped to 4 grays, off the picture's corner, one layered and one on top of a wall tile
    def png(w, h, color):
        out = io.BytesIO(); im = Image.new('RGBA', (w, h), color); im.putpixel((0, 0), (9, 9, 9, 100)); im.save(out, 'PNG')
        return base64.b64encode(out.getvalue()).decode()
    with tempfile.TemporaryDirectory() as d:
        path = os.path.join(d, 'm.tmx')
        def obj(sprite, x, y, top):
            return f'<object x="{x}" y="{y}"><properties><property name="sprite" value="{sprite}"/>' + ('<property name="top" type="bool" value="true"/>' if top else '') + '</properties><point/></object>'
        open(path, 'w').write(f'<map><properties><property name="sprite:big" value="{png(100, 90, (200, 200, 200, 255))}"/></properties>'
            f'<objectgroup name="Custom">{obj("big", 24, 24, True)}{obj("big", 24, 24, False)}</objectgroup></map>')
        under, over, art = loadCustom(path, 2)
    key = ('custom', 'big')
    assert art[key].getpixel((5, 5)) == (170, 170, 170, 255) and art[key].getpixel((0, 0))[3] == 0
    assert over == under == [(key, -2, 0, 48)], (over, under)
    wall = Image.new('RGBA', (48, 64), (0, 0, 0, 255))
    pic = bake(2, 2, [0] * 4, [], [wall], [], (), (), (), art, over)[0]
    assert pic.getpixel((24, 24)) == (170, 170, 170, 255)   # on top of the tiles
    assert bake(2, 2, [0] * 4, [], [wall], [], (), (), under, art)[0].getpixel((24, 24)) == (0, 0, 0, 255)   # layered: the tiles in front cover it
    far = [(key, 4000, 4000, 0)]   # wholly off the picture: nothing happens
    bake(2, 2, [0] * 4, [], [wall], [], (), (), far, art, far)
    flat = Image.new('RGBA', (48, 48)); flat.paste((0, 0, 0, 255), (0, 24, 48, 48))   # ground only, nothing stands up
    assert bake(2, 2, [0] * 4, [], [flat], [], (), (), under, art)[0].getpixel((24, 40)) == (170, 170, 170, 255)   # flat ground in front never covers a custom sprite
    city = (0, 1, 1, 0, 0, 12, 0)   # a building in front still does
    assert bake(2, 2, [0] * 4, [city], [flat], {1: wall}, (), (), under, art)[0].getpixel((24, 40)) == (0, 0, 0, 255)
    print('ok')

if __name__ == '__main__':
    if sys.argv[1:] == ['--test']: test()
    else: main(sys.argv[1], sys.argv[2])
