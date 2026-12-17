#pragma once
// The isometric map view: camera, cursor and drawing.
//
// Projection: tile (c, r) has its 48x48 picture at x = (c-r)*24 + originX, y = (c+r)*12 on the map picture.
// Its ground diamond: top corner at (24, 16), center (24, 28), bottom corner (24, 40) in the picture.
// The terrain and the buildings of a map are baked into one picture on the FX chip (tools/mapconv.py),
// cut into 32x32 blocks. A layer draws the up to 15 blocks on screen, then the draw list:
// cursor, units, owner marks, and the tops of trees, mountains and buildings that stand in front
// of a unit or the cursor. The draw list is made ahead for a margin around the screen, so panning
// rarely has to make it again, and the 3 layers read no map data.

// Code that runs every layer is compiled for speed (AW_FAST). The draw list is built for size since step 4
// (about 680 bytes for the AI): panning got 0.3 ms slower.
#define AW_FAST __attribute__((optimize("O2")))

// Map record on the FX chip, see the top of fxdata/maps.txt.
constexpr uint8_t MapHeaderSize = 5 + 4 * 3;   // sizes, 4 addresses (the baked start data follows)

uint24_t mapGrid;         // FX address: one byte per tile
uint8_t tallBits[MaxMapSize * MaxMapSize / 8];   // tiles with a tree or mountain top, bit r*32 + c
// The map record's header, read in one go by loadMap (54 bytes less than one variable at a time).
struct AWMapHeader {
  uint8_t w, h, cols, rows, count;   // size in tiles, in 32x32 blocks, the building count
  uint24_t blockTable;     // FX address: one uint16 per 32x32 block (low byte first), a table per wave step
  uint24_t routes;         // FX address: the AI's route maps (AI.h, tools/mapconv.py)
  uint24_t firstBuilding;  // FX address: per diagonal c+r its first building
  uint24_t buildings;      // FX address: 7 bytes per building, back to front
} mapHdr;
#define mapW mapHdr.w
#define mapH mapHdr.h
#define blockCols mapHdr.cols
#define blockRows mapHdr.rows
#define buildingCount mapHdr.count
#define mapBlockTable mapHdr.blockTable
#define mapRoutes mapHdr.routes
#define mapFirstBuilding mapHdr.firstBuilding
#define mapBuildings mapHdr.buildings
int16_t originX;

int16_t camX, camY;       // map picture pixel at the top left of the screen
uint8_t cursorC, cursorR;   // the tile under the screen center
bool cursorOn;              // false when the screen center is off the map
uint8_t pictureCount;     // counts pictures, for the marching outline of the range
uint8_t viewer;           // the side whose view the screen shows: whose turn it is, the human's in 1 PLAYER

// The selected unit on its walk: drawn at a pixel position instead of its tile, in the cursor's part
// of the draw list.
uint8_t walkC, walkR;                       // the tile it walks into
int16_t walkX, walkY;                       // its picture on the map picture

// In Turn.h: the letters, for the health number, and the top bar over the map.
extern uint8_t printY;
static void printChar(char c);
static void drawTopBar();
static void prepareTopBar();
static void drawBadge(int16_t x, int16_t y, uint8_t health);
constexpr uint8_t CenterY = (HEIGHT + 7) / 2;   // middle of the map below the top bar

// In Rules.h: the selected unit, and the move range and the movement arrow, drawn under the units.
extern uint8_t selUnit;
// Unit i of a side, and the selected unit. Shared calls: the lookup is long on this chip.
static __attribute__((noinline)) AWUnit &unitOf(uint8_t side, uint8_t i) {
  if (side) i += MaxUnits;
  return match.units[0][i];
}
static AWUnit &selected() { return unitOf(selSide, selUnit); }
// The other side's units.
static AWUnit &enemy(uint8_t i) { return unitOf(selSide ^ 1, i); }
// The owner of building i: 0 nobody, 1 player 1, 2 player 2.
static __attribute__((noinline)) uint8_t ownerOf(uint8_t i) { return match.buildings[i].owner; }
static __attribute__((noinline)) uint8_t enemyCount() { return match.unitCount[selSide ^ 1]; }
static void drawTiles(uint8_t plane, uint8_t phase, bool fog);
static __attribute__((noinline)) void drawArrow(uint8_t plane);

// The up to 15 blocks on screen: block index in mapBlocks.
uint16_t blocks[3][5];
int8_t blockC, blockR;   // first block column and row on screen, the column can be left of the map (-1)
// The sea's glints: the map is baked once per wave step (tools/mapconv.py), a step every WavePictures pictures.
constexpr uint8_t WaveSteps = 16, WavePictures = 10;
uint8_t waveStep, waveTick, waveAt;

// Bar: capture points left of a building, frame = points.
// Mark frames: 0-1 owner flags, 3 the crate on a loaded carrier (2 is kept for the story's escort star).
enum class AWPic : uint8_t { Top, Cursor, Mark, Bar, UnitA, UnitB, UnitADone, UnitBDone };
constexpr uint8_t PicFortified = 0x80;   // added to a unit's pic: sandbags at its feet. Bits 4-5: its facing.
constexpr uint8_t PicKind16 = 0x40;      // added to a unit's pic: kind 16 and up (the frame byte holds 4 kind bits)
struct AWDrawItem {
  uint8_t key;            // draw order: diagonal c+r times 4, then top 0, mark 1, cursor 2, unit 3
  AWPic pic;
  uint8_t frame;          // units: the kind's low 4 bits + 16 * health
  int16_t x, y;           // on the map picture
};
// The draw list: first the units' part (units, owner marks, tops in front of units), made for the screen
// plus ListMargin around it, then the cursor's part (cursor and the tops in front of it), made per picture.
constexpr int16_t ListMargin = 32;
constexpr uint8_t MaxListItems = 48;
constexpr uint8_t MaxDrawItems = MaxListItems + 4;
AWDrawItem drawItems[MaxDrawItems];
uint8_t drawOrder[MaxDrawItems];   // item numbers sorted by key
uint8_t drawCount, listCount, drawLimit;
int16_t winX0, winY0;              // top left of the map picture area the list covers
constexpr int16_t ListW = WIDTH + 2 * ListMargin, ListH = HEIGHT + 2 * ListMargin;   // its size

// Buildings in that area, for the tops in front of the cursor.
struct AWNearBuilding { uint8_t c, r, top; int16_t x, y; };
constexpr uint8_t MaxNear = 8;
AWNearBuilding nearBuildings[MaxNear];
uint8_t nearCount;

// Big-endian reads from the FX chip, one byte at a time. ponytail: FX::readPendingUInt16/24 gave wrong
// values in this build (their inline assembly depends on where the compiler puts them).
static uint16_t fxRead16() { uint16_t v = FX::readPendingUInt8() << 8; return v | FX::readPendingUInt8(); }
static uint24_t fxRead24() { uint24_t v = uint24_t(fxRead16()) << 8; return v | FX::readPendingUInt8(); }

// One byte from the FX chip at an address.
__attribute__((noinline)) uint8_t fxPeek(uint24_t at) {
  FX::seekData(at);
  return FX::readEnd();
}

#include "Fog.h"

// Carrying (new in Arduwars FX): the Assist and the AIRLIFT hold 1 foot unit each.
// A unit inside keeps its carrier's tile and has its bit in match.cargo: it is not drawn, selected or attacked.
static __attribute__((noinline)) bool inside(uint8_t side, uint8_t i) {
  if (side) i += MaxUnits;   // player 2's bits follow player 1's
  return bitAt(match.cargo[0], i);
}
static bool capacity(uint8_t kind) { return kind == Assist || kind == Airlift || kind == Lander; }
// Planes fly (new in Arduwars FX): drawn this many pixels higher, their shadow (sandbags frame 1) on their tile.
// Their health number and crate stay on the ground (32 bytes instead of 112, user 2026-11-30).
constexpr uint8_t PlaneLift = 14;
// The first unit of a side from unit `from` on that is inside the carrier on (c, r), 255 for none.
// The first unit of a side from unit `from` on that stands on (c, r), 255 for none. from + InCarrier: that is inside the carrier there.
constexpr uint8_t InCarrier = 0x80;
static __attribute__((noinline)) uint8_t findUnit(uint8_t side, uint8_t c, uint8_t r, uint8_t from) {
  bool in = from & InCarrier;
  for (from &= InCarrier - 1; from < match.unitCount[side]; from++) {
    AWUnit &u = unitOf(side, from);
    uint8_t uc = u.c, ur = u.r;   // 8-bit compares
    if (uc == c && ur == r && inside(side, from) == in) return from;
  }
  return 255;
}
static __attribute__((noinline)) uint8_t cargoAt(uint8_t side, uint8_t c, uint8_t r, uint8_t from) { return findUnit(side, c, r, from | InCarrier); }
// A unit of a side is inside the carrier on (c, r).
static bool loadOf(uint8_t side, uint8_t c, uint8_t r) { return cargoAt(side, c, r, 0) != 255; }

// The map's byte of tile (c, r) on the FX chip: terrain in the low 3 bits, 8 for a bridge, the top's number + 1 above.
static __attribute__((noinline)) uint8_t gridByte(uint8_t c, uint8_t r, uint24_t base) {
  return fxPeek(base + uint16_t(r * mapW) + c);
}
// A unit on a bridge stands on its deck, 5 pixels up (user, 2026-11-29). On a hill 4 up, on a mountain 9 (user, 2026-12-01).
static __attribute__((noinline)) uint8_t liftAt(uint8_t c, uint8_t r) {
  uint8_t g = gridByte(c, r, mapGrid) & 15;
  return g & 8 ? 5 : g == 2 ? 9 : g == 6 ? 4 : 0;
}
// Starts a read at building i of the map record.
static __attribute__((noinline)) void seekBuilding(uint8_t i) { FX::seekData(mapBuildings + i * 7); }
// tileX, tileY, gridByte, seekBuilding: shared calls (noinline). Copied into every caller they cost about 400 bytes more.
static __attribute__((noinline)) int16_t tileX(uint8_t c, uint8_t r) { return (int16_t(c) - r) * 24 + originX; }
static __attribute__((noinline)) int16_t tileY(uint8_t c, uint8_t r) { return (c + r) * 12; }

// The camera that puts tile (c, r) in the middle of the map's part of the screen.
static int16_t centerX(uint8_t c, uint8_t r) { return tileX(c, r) + 24 - WIDTH / 2; }
static int16_t centerY(uint8_t c, uint8_t r) { return tileY(c, r) + 28 - CenterY; }
static void centerOn(uint8_t c, uint8_t r) {
  camX = centerX(c, r);
  camY = centerY(c, r);
}

static void findCursor() {
  // Screen center to tile: undo the projection, relative to the top corner of tile (0, 0).
  int16_t dx = camX + WIDTH / 2 - (originX + 24);
  int16_t dy = camY + CenterY - 16;
  uint16_t a = 2 * dy + dx, b = 2 * dy - dx, ca = a / 48, cb = b / 48;   // off the map to the left or top: a huge number
  cursorOn = ca < mapW && cb < mapH;
  cursorC = ca;
  cursorR = cb;
}

// The next n bytes of an open FX read.
static void fxReadBytes(uint8_t *to, uint8_t n) {
  for (; n; n--) *to++ = FX::readPendingUInt8();
}

static void loadMap(uint8_t index) {
  FX::seekData(mapList + 1 + index * 3);
  uint24_t map = fxRead24();
  FX::readEnd();
  FX::seekData(map);
  fxReadBytes((uint8_t *)&mapHdr, 5);
  for (uint8_t i = 0; i < 4; i++) (&mapHdr.blockTable)[i] = fxRead24();   // the FX data tool writes addresses high byte first
  // Baked by tools/mapconv.py (startData), copied as they are: the tall tiles, each side's first view (on its HQ),
  // the start owners and capture points. Working them out here cost 250 bytes.
  fxReadBytes(tallBits, sizeof(tallBits));
  // AWMatch from money to the units: the map's money, the views, the unit counts and its start units.
  fxReadBytes((uint8_t *)match.money, offsetof(AWMatch, cargo) - offsetof(AWMatch, money));
  fxReadBytes((uint8_t *)match.buildings, buildingCount);
  fxReadBytes(match.goal, sizeof(match.goal) + sizeof(match.goalLine));   // the map's win condition and its line
  FX::readEnd();
  mapGrid = map + (MapHeaderSize + sizeof(tallBits) + offsetof(AWMatch, cargo) - offsetof(AWMatch, money)) + buildingCount + sizeof(match.goal) + sizeof(match.goalLine);
  originX = (mapH - 1) * 24;
  mapChanged = true;
  match.map = index;
}

// A picture at x, y on the map picture (at most 48 wide and high) reaches into the list's area.
static __attribute__((noinline)) bool inList(int16_t x, int16_t y) {
  return uint16_t(x - winX0 + 47) < ListW + 47 && uint16_t(y - winY0 + 47) < ListH + 47;
}

static void addDrawItem(uint8_t key, AWPic pic, uint8_t frame, int16_t x, int16_t y) {
  if (!inList(x, y)) return;
  // ponytail: a full list drops the rest. 48 items fit a crowded screen and its margin.
  if (drawCount == drawLimit) return;
  drawItems[drawCount] = { key, pic, frame, x, y };
  uint8_t i = drawCount;
  for (; i > 0 && drawItems[drawOrder[i - 1]].key > key; i--) drawOrder[i] = drawOrder[i - 1];
  drawOrder[i] = drawCount++;
}

static void addTop(uint8_t key, AWPic pic, uint8_t frame, int16_t x, int16_t y) {
  for (uint8_t i = 0; i < drawCount; i++) {
    AWDrawItem &d = drawItems[i];
    if (d.pic == pic && d.key == key && d.x == x && d.frame == frame) return;   // already there
  }
  addDrawItem(key, pic, frame, x, y);
}

// The top of tall tile (c, r) into the draw list.
static __attribute__((noinline)) void addTileTop(uint8_t c, uint8_t r) {
  addTop((c + r) * 4, AWPic::Top, (gridByte(c, r, mapGrid) >> 4) - 1, tileX(c, r), tileY(c, r));
}

// A unit or the cursor stands right behind tile (c, r): draw the tile's tree or mountain top again.
// Not in fog: a fogged top is never drawn again (no dark tops since 2026-11-28, 416 bytes), so what stands
// behind it shows over it.
static void addFront(uint8_t c, uint8_t r) {
  if (c >= mapW || r >= mapH || !bitAt(tallBits, r * 32 + c) || isFog(c, r)) return;
  addTileTop(c, r);
}

// Tiles with a unit in the list area, for the building tops. Kept at the end of the screen buffer while
// prepareList runs between two layers, cleared again after.

// A unit stands right behind tile (c, r): on (c-1, r), (c, r-1) or (c-1, r-1).
static bool standsBehind(uint8_t c, uint8_t r) {
  for (uint8_t side = 0; side < 2; side++)
    for (uint8_t i = 0; i < match.unitCount[side]; i++) {
      AWUnit &u = unitOf(side, i);
      uint8_t dc = c - u.c, dr = r - u.r;
      if (dc < 2 && dr < 2 && (dc | dr)) return true;
    }
  return false;
}

// The units' part of the draw list, when the camera left the area of the last one.
static void prepareList() {
  winX0 = camX - ListMargin;
  winY0 = camY - ListMargin;
  int16_t winX1 = winX0 + ListW, winY1 = winY0 + ListH;
  drawCount = nearCount = 0;
  drawLimit = MaxListItems;
  // Tiles in the area, a little generous: diagonal c+r and screen column c-r.
  int8_t sLo = (winY0 - 48) / 12, sHi = winY1 / 12;
  int8_t dLo = (winX0 - originX - 48) / 24 - 1, dHi = (winX1 - originX) / 24 + 1;
  for (uint8_t side = 0; side < 2; side++)
    for (uint8_t i = 0; i < match.unitCount[side]; i++) {
      AWUnit &u = unitOf(side, i);
      if ((walking && side == selSide && i == selUnit) || inside(side, i)) continue;
      int8_t c = u.c, r = u.r;
      int8_t s = c + r, d = c - r;   // small numbers: 8-bit compares
      if (s < sLo || s > sHi || d < dLo || d > dHi) continue;
      if (side != viewer && isFog(c, r)) continue;   // hidden in the fog
      // unit bottom 6 pixels below the diamond center
      uint8_t before = drawCount;
      int16_t y = tileY(c, r) + 10 - liftAt(c, r);
      int16_t x = tileX(c, r) + 12;
      uint8_t key = (c + r) * 4 + 3;
      addDrawItem(key, AWPic(uint8_t(AWPic::UnitA) + side + 2 * u.moved + (u.facing << 4) + (u.fortified ? PicFortified : 0) + ((u.kind() & 16) << 2) ),
                  (u.kind() & 15) | u.health << 4, x, y);
      if (drawCount == before) continue;
      if (capacity(u.kind()))   // a box per unit inside
        for (uint8_t k = 0, at = 0; (k = cargoAt(side, c, r, k)) != 255; k++, at += 9) addDrawItem(key, AWPic::Mark, 3, x + at, y + 18);
      if (!(side | i) && match.goal[0] == GoalEscort) addDrawItem(key, AWPic::Mark, 2, x + 7, y - 11);   // a story mission: the escort's star over its head
      addFront(c + 1, r);
      addFront(c, r + 1);
      addFront(c + 1, r + 1);
    }
  // Only the buildings on the diagonals near the area. A building picture may sit up to a tile off its tile.
  int16_t s = (winY0 - 48 - 24) / 12;
  uint8_t i = fxPeek(mapFirstBuilding + max(s, 0));
  uint8_t sEnd = (winY1 + 24) / 12;
  seekBuilding(i);
  for (; i < buildingCount; i++) {
    uint8_t c = FX::readPendingUInt8();
    uint8_t r = FX::readPendingUInt8();
    if (c + r > sEnd) break;
    uint8_t kb = FX::readPendingUInt8(), kind = kb & 15;
    uint8_t top = kb >> 4;   // its picture: the kinds, player 2's HQ, the mirrored shipyard (tools/mapconv.py)
    int16_t x = fxRead16();
    int16_t y = fxRead16();
    if (!inList(x, y)) continue;
    // ponytail: past 8 buildings in the area, the cursor gets no building tops. A screen shows about 6.
    if (nearCount < MaxNear) nearBuildings[nearCount++] = { c, r, top, x, y };
    AWBuilding &b = match.buildings[i];
    bool fog = isFog(c, r);
    if (b.owner && !fog) addDrawItem((c + r) * 4 + 1, AWPic::Mark, b.owner - 1, x + 33, y + 7);   // at the building's top right
    if (b.capture < fullCapture(kind) && !fog) addDrawItem((c + r) * 4 + 1, AWPic::Bar, b.capture, tileX(c, r), tileY(c, r));
    if (!fog && (standsBehind(c, r) || behindIs(c, r, true)))
      addDrawItem((c + r) * 4, AWPic::Top, top, x, y);
  }
  FX::readEnd();
  // Fog edge: a seen tree or mountain stays bright over the fog behind it.
  for (int8_t s = max(sLo, 0); s <= min(sHi, int8_t(mapW + mapH - 2)); s++)
    for (int8_t d = dLo + ((dLo ^ s) & 1); d <= dHi; d += 2) {
      int8_t c = (s + d) >> 1, r = (s - d) >> 1;
      if (uint8_t(c) >= mapW || uint8_t(r) >= mapH || !bitAt(tallBits, r * 32 + c)) continue;
      if (isFog(c, r) || !behindIs(c, r, true)) continue;
      addTileTop(c, r);
    }
  listCount = drawCount;
}

// The tops of trees, mountains and buildings in front of tile (c, r).
static void addFronts(uint8_t c, uint8_t r) {
  addFront(c + 1, r);
  addFront(c, r + 1);
  addFront(c + 1, r + 1);
  for (uint8_t i = 0; i < nearCount; i++) {
    AWNearBuilding &b = nearBuildings[i];
    uint8_t dc = b.c - c, dr = b.r - r;   // (1, 0), (0, 1) or (1, 1), or (0, 0): its own tile
    uint8_t own = !(dc | dr);   // on its own tile: its cover (frame + 16), after the cursor, hides the cursor's back half
    if (dc < 2 && dr < 2 && !isFog(b.c, b.r))
      addTop((b.c + b.r) * 4 + 2 * own, AWPic::Top, b.top | own << 4, b.x, b.y);
  }
}

// The cursor's part of the draw list (cursor or walking unit), each picture the cursor changed tile,
// each picture of a walk, and after prepareList.
static void prepareCursor() {
  uint8_t n = 0;
  for (uint8_t i = 0; i < drawCount; i++)
    if (drawOrder[i] < listCount) drawOrder[n++] = drawOrder[i];
  drawCount = listCount;
  drawLimit = MaxDrawItems;
  if (walking && !(selSide != viewer && isFog(walkC, walkR))) {   // an enemy walk in the fog stays hidden
    AWUnit &u = selected();
    addDrawItem((walkC + walkR) * 4 + 3, AWPic(uint8_t(AWPic::UnitA) + selSide + (u.facing << 4) + ((u.kind() & 16) << 2)), (u.kind() & 15) | u.health << 4, walkX, walkY);
    addFronts(walkC, walkR);
    addFronts(u.c, u.r);
  }
  if (!cursorOn || !cursorShown) return;
  uint8_t c = cursorC, r = cursorR;
  int16_t x = tileX(c, r);
  addDrawItem(arrowOn ? 0 : (c + r) * 4 + 2, AWPic::Cursor, 0, x, tileY(c, r) + 16);   // with the arrow: first, the arrow over it
  // A unit on the cursor's tile hides the cursor: a still arrow over its head. Not over a plane, it flies above the cursor.
  for (uint8_t i = 0; i < listCount; i++) {
    AWDrawItem &d = drawItems[i];
    if (d.pic >= AWPic::UnitA && d.key == (c + r) * 4 + 3 && d.x == x + 12 && uint8_t(((d.frame & 15) | (uint8_t(d.pic) & PicKind16) >> 2) - FirstPlane) >= FirstShip - FirstPlane)
      addDrawItem(d.key, AWPic::Mark, 4, d.x + 8, d.y - 8);
  }
  addFronts(c, r);
}

// The map blocks on screen.
static void prepareBlocks() {
  blockC = camX >> 5;
  blockR = camY >> 5;
  for (uint8_t br = 0; br < 3; br++) {
    // the row's start and the column apart: left of the map the column is -1, in one unsigned sum it would wrap at 16 bits
    FX::seekData(mapBlockTable + (waveStep * blockRows + blockR + br) * blockCols * 2u + blockC * 2);
    fxReadBytes((uint8_t *)blocks[br], 10);
    FX::readEnd();
  }
}

// The unit sheets unitsA, unitsB, unitsADone, unitsBDone (kinds 0-7), then the same 4 for kinds 8-15 (unitsA2...) and for
// kinds 16-23 (unitsA3...) must follow each other in fxdata.txt. Groups of 8, so a frame number fits in a byte.
constexpr uint24_t UnitSheetSize = unitsB - unitsA;
static_assert(unitsADone - unitsB == UnitSheetSize && unitsBDone - unitsADone == UnitSheetSize && unitsA2 - unitsBDone == UnitSheetSize
              && unitsB2Done - unitsA2 == 3 * UnitSheetSize && unitsA3 - unitsB2Done == UnitSheetSize
              && unitsB3Done - unitsA3 == 3 * UnitSheetSize, "unit sheets out of order in fxdata.txt");

static void drawFX(int16_t x, int16_t y, uint8_t w, uint8_t h, uint24_t image, uint8_t frame) {
  // graysprite pictures: 4 size bytes first, a frame per layer for each picture
  SpritesU::drawBasic(x, y, w, h, image + 4, frame * Planes + arduboy.currentPlane(), SpritesU::MODE_PLUSMASKFX);
}

// A square picture without a mask (a map block, a battle background, a piece of the continent).
static __attribute__((noinline)) void drawSquare(int16_t x, int16_t y, uint8_t size, uint24_t image, uint16_t frame) {
  SpritesU::drawBasic(x, y, size, size, image, frame * Planes + arduboy.currentPlane(), SpritesU::MODE_OVERWRITEFX);
}
// A picture cut to its pixels (a top, an arrow tile): entry of a place table, drawn at x, y.
static __attribute__((noinline)) void drawPlaced(int16_t x, int16_t y, const AWTop *entry, uint24_t pictures) {
  AWTop t;
  memcpy_P(&t, entry, sizeof(t));
  SpritesU::drawBasic(x + t.x, y + t.y, t.w, t.h, pictures + t.start, arduboy.currentPlane(), SpritesU::MODE_PLUSMASKFX);
}
// Map block bc, br of those on screen.
static __attribute__((noinline)) void drawBlock(uint8_t bc, uint8_t br) {
  int16_t x = (blockC + bc) * 32 - camX, y = (blockR + br) * 32 - camY;
  if (x < WIDTH && y < HEIGHT && uint8_t(blockC + bc) < blockCols && uint8_t(blockR + br) < blockRows)   // past the map: black
    drawSquare(x, y, 32, mapBlocks, blocks[br][bc]);
}

static void drawMap() {
  uint8_t plane = arduboy.currentPlane();
  if (waveAt != pictureCount) {   // once per picture: both layers show the same wave step
    waveAt = pictureCount;
    if (++waveTick == WavePictures) {
      waveTick = 0;
      waveStep = (waveStep + 1) & (WaveSteps - 1);
      prepareBlocks();
    }
  }
  for (uint8_t br = 0; br < 3; br++)
    for (uint8_t bc = 0; bc < 5; bc++) drawBlock(bc, br);
  uint8_t phase = pictureCount >> 1, step = pictureCount >> 3 & 7;   // step: units' idle, all together, 8 steps
  drawTiles(plane, 0, true);   // the fog
  if (rangeOn) drawTiles(plane, phase, false);
  for (uint8_t i = 0; i < drawCount; i++) {
    AWDrawItem &d = drawItems[drawOrder[i]];
    int16_t x = d.x - camX, y = d.y - camY;
    if (x <= -48 || x >= WIDTH || y <= -48 || y >= HEIGHT) continue;
    uint8_t pic = uint8_t(d.pic), kind = (d.frame & 15) | (uint8_t(d.pic) & PicKind16) >> 2, lift = 0;
    switch (AWPic(pic & 15)) {
      case AWPic::Top: {
        if (d.frame & 16) {   // a building's cover over the cursor on its tile (tools/mapconv.py)
          SpritesU::drawBasic(x, y - 20, 48, 48, covers, (d.frame & 15) * Planes + plane, SpritesU::MODE_PLUSMASKFX);
          break;
        }
        AWTop t;
        memcpy_P(&t, &mapTopTable[d.frame], sizeof(t));
        SpritesU::drawBasic(x + t.x, y + t.y, t.w, t.h, mapTops + t.start, plane, SpritesU::MODE_PLUSMASKFX);
        break;
      }
      case AWPic::Cursor:
        drawFX(x, y, 48, 24, cursor, pictureCount * 3 >> 5 & 1);   // blinks: white and black swap every 10 to 11 pictures
        if (arrowOn) drawArrow(plane);   // under the units, over the cursor
        break;
      case AWPic::Mark:   drawFX(x, y, 16, 16, marks, d.frame); break;
      case AWPic::Bar: break;
      default: {   // a unit: its sheet by side and done, the 4 sheets follow each other on the FX chip
        uint24_t sheet = unitsA;
        for (uint8_t n = (pic & 15) - uint8_t(AWPic::UnitA) + (kind >> 1 & 12); n; n--) sheet += UnitSheetSize;   // 4 sheets for each group of 8 kinds
        // 32 frames per kind: 4 facings of 8 idle steps (done units: 8 equal steps), the frame byte drops kind's bits above 2
        if (uint8_t(kind - FirstPlane) < FirstShip - FirstPlane) { lift = PlaneLift; pic |= PicFortified; }   // a plane: up, and its shadow
        drawFX(x, y - lift, 24, 24, sheet, kind * 32 + (pic & 0x30) / 2 + step);
        break;
      }
    }
    if (pic & PicFortified) drawFX(x, y + 15, 24, 8, sandbags, lift != 0);   // sandbags, or a plane's shadow
  }
  // A hurt unit shows its health at its bottom right, over everything, so a unit in front can not
  // hide it. Only where the number fits on screen: the letters do not clip.
  // A building under capture: a bar under its tile's unit, 1 pixel per point left.
  for (uint8_t i = 0; i < drawCount; i++) {
    AWDrawItem &d = drawItems[i];
    uint8_t health = d.frame >> 4;
    int16_t x = d.x - camX, y = d.y - camY;
    if (d.pic == AWPic::Bar) {
      SpritesU::fillRect(x + 13, y + 35, d.frame + 2, 4, 0);
      SpritesU::fillRect(x + 14, y + 36, d.frame, 2, 1);
      continue;
    }
    if (d.pic < AWPic::UnitA || health >= 10 || x < -20 || x > WIDTH - 24 || y < -19 || y > HEIGHT - 23) continue;
    drawBadge(x + 18, y + 17, health);
  }
  drawTopBar();
}

// Once per picture: the D-pad pans the camera freely, the cursor is the tile under the screen center.
// 2 pixels per picture, 4 while A is held (as in Arduwars 1.1).
static void panCamera() {
  uint8_t b = Arduboy2Base::currentButtonState;   // the buttons as this picture read them
  int8_t speed = b & A_BUTTON ? 4 : 2;
  if (b & (LEFT_BUTTON | RIGHT_BUTTON)) { camX += b & RIGHT_BUTTON ? speed : -speed; speed >>= 1; }   // a diagonal runs 2 across, 1 down: along the tile edges, about as fast as straight
  if (b & (UP_BUTTON | DOWN_BUTTON)) camY += b & DOWN_BUTTON ? speed : -speed;
}

static __attribute__((noinline)) int16_t clampTo(int16_t v, int16_t top) { return v < 0 ? 0 : v > top ? top : v; }

// Once per picture, after the camera moved: blocks, cursor and draw list.
static void updateMapView() {
  int16_t span = (mapW + mapH) * 12;
  // One tile past the map on every side, so the screen center reaches the corner tiles (blockC may be -1 there).
  camX = clampTo(camX + 48, 2 * span - WIDTH + 96) - 48;
  camY = clampTo(camY + 24, span + 72 - HEIGHT) - 24;
  uint8_t lastC = cursorC, lastR = cursorR;
  bool wasOn = cursorOn;
  findCursor();
  if (mapChanged || int8_t(camX >> 5) != blockC || int8_t(camY >> 5) != blockR) prepareBlocks();   // only when the screen reaches a new block
  // The units' part of the draw list only when the camera left its area or units changed.
  if (mapChanged) prepareTopBar();   // whatever the bar shows changes together with the map
  if (mapChanged || uint16_t(camX - winX0) > 2 * ListMargin || uint16_t(camY - winY0) > 2 * ListMargin) {
    prepareList();
    prepareCursor();
  } else if (walking || cursorC != lastC || cursorR != lastR || cursorOn != wasOn) prepareCursor();
  mapChanged = false;
}

// Units or owners changed: the draw list is made again now.
static void refreshMap() {
  mapChanged = true;
  updateMapView();
}
