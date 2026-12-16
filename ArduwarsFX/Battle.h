#pragma once
// The battle scene (step 6): every fight cuts from the map to its own screen. The attacker stands in the
// left half, the defender in the right half, each on the background of its own tile. On top of each half:
// a dark gray plate in each top outer corner (health bar, number, a shield per point of cover), as long as its content,
// and the side (YOU, ENEMY, PLAYER 1 or PLAYER 2) in white on a black and see-through checker in the bottom outer corner.
// One figure per 3 or so health points (1 to 3, figures()). The attacker fires, the shot flies across, the
// defender's health counts down and its figures flicker out one by one. Then the counterattack, then back.
// The rules (damage and roll) are decided in fight() (Turn.h) before the scene plays.
// Art (all on the FX chip, tools/battleart.py): battleBacks, battleUnits, battleFx.
// Its state (`arena`, AWBattle in Turn.h) shares its bytes with the top bar's letters: fight() remakes the bar after it.

constexpr uint8_t ShotFrame = 2, SparkFrame = 3;   // battleFx frames 5 to 8 (the explosion) are not drawn since 2026-12-01
// Figure places in the left half (the right half is mirrored), back to front. n figures use the last n.
// A figure stays inside its half: x + 48 <= 64.
const int8_t figureXY[3][2] PROGMEM = { {-16, 2}, {16, 2}, {0, 10} };   // high up: the header only covers the corners

static __attribute__((noinline)) uint8_t figures(uint8_t health) { return uint8_t(health * 3 + 9) / 10; }   // 10-7: 3, 6-4: 2, 3-1: 1

// x of a picture w wide in half h: the right half mirrors the left one.
static int8_t mirrorX(uint8_t h, int8_t x, uint8_t w) { return h ? WIDTH - x - w : x; }

static void setFighter(uint8_t h, uint8_t side, const AWUnit &u) {
  AWFighter &f = arena.fighters[h];
  f.side = side;
  f.kind = u.kind();
  f.health = u.health;
  f.dx = 0;   // the state shares its bytes with the top bar's letters: a leftover letter shifted the figures
  uint8_t b = buildingAt(u.c, u.r);
  bool plane = f.kind >= FirstPlane && f.kind < FirstShip;
  f.back = plane ? 13 : b == 255 ? terrainAt(u.c, u.r) : bldKind == 0 && ownerOf(b) == 2 ? 12 : 7 + (bldKind == Lab ? 1 : bldKind);   // a lab fights on the city's
  f.shields = plane ? 0 : coverAt(u.c, u.r) + (u.fortified ? FortifyBonus : 0);
}

// ---- The header ----
// A rectangle in one of the 4 grays: dark gray is lit in the dim layer only, light gray in the bright layer only.
enum : uint8_t { ShBlack, ShDark, ShLight, ShWhite };
static void shade(int8_t x, int8_t y, uint8_t w, uint8_t h, uint8_t s) {
  uint8_t plane = arduboy.currentPlane();
  SpritesU::fillRect_i8(x, y, w, h, s >> plane & 1);
}

// A plate in the menu's look, w wide and 9 high: a light gray top edge, a dark gray body, 2 black rows as a base and a
// black outline at its slanted end (the end toward the middle). It runs off the outer edge of the screen.
const uint8_t slant[4][2] PROGMEM = { {5, 2}, {3, 2}, {1, 2}, {0, 1} };   // the 4 columns of the slanted end from its tip: first row, rows of black outline
static void plate(int8_t x, uint8_t w, bool flip) {
  for (uint8_t c = 0; c < 4; c++) {
    uint8_t first = pgm_read_byte(&slant[c][0]), outline = pgm_read_byte(&slant[c][1]), end = first + outline;
    int8_t cx = flip ? x + w - 1 - c : x + c;
    if (end == 7) { shade(cx, first, 1, 9 - first, ShBlack); continue; }   // the outline runs into the base
    shade(cx, first, 1, outline, ShBlack);
    shade(cx, end, 1, 7 - end, ShDark);
    shade(cx, 7, 1, 2, ShBlack);
  }
  int8_t bx = flip ? x : x + 4;
  shade(bx, 0, w - 4, 1, ShLight);
  shade(bx, 1, w - 4, 6, ShDark);
  shade(bx, 7, w - 4, 2, ShBlack);
}

// A shield, 4x4: the half toward the outer edge white, the other half light gray.
static void shield(int8_t x, bool right) {
  uint8_t left = right ? ShLight : ShWhite, inner = right ? ShWhite : ShLight;
  shade(x, 2, 2, 3, left);
  shade(x + 2, 2, 2, 3, inner);
  shade(x + 1, 5, 1, 1, left);
  shade(x + 2, 5, 1, 1, inner);
}

// Half h: the plate on top (a 19 wide health bar, the number, the shields) and the name in the bottom corner.
static void header(uint8_t h, const AWFighter &f) {
  uint8_t digits = f.health > 9 ? 10 : 5;
  uint8_t pw = 28 + digits + (f.shields ? f.shields * 5 + 2 : 0);   // as long as its content
  int8_t px = h ? WIDTH - pw : 0;
  plate(px, pw, !h);
  int8_t bx = h ? px + pw - 21 : px + 2;
  shade(bx, 3, 19, 3, ShBlack);
  uint8_t fill = f.health * 2 - (f.health > 5);
  shade(bx, 3, fill, 2, ShWhite);
  shade(bx, 5, fill, 1, ShLight);   // a light gray line along the bottom of the bar
  int8_t tx = h ? bx - 1 - digits : bx + 21;
  textWhite = true;
  printNumber(tx, 2, f.health);
  for (uint8_t k = 0; k < f.shields; k++) shield(h ? tx - 6 - k * 5 : tx + digits + 2 + k * 5, h);
  // Against the AI: YOU and ENEMY, like the turn box. Multiplayer: PLAYER 1, PLAYER 2.
  AWText label = f.side == match.aiSide ? TX(LOCA_enemy) : match.aiSide != NoAI ? TX(LOCA_you) : TX(LOCA_player1) + f.side * (LOCA_player2 - LOCA_player1);
  uint8_t w = textLength(label) * 5 + 3, x0 = h ? WIDTH - w : 0;
  uint8_t *page = arduboy.getBuffer() + 7 * WIDTH;   // the bottom page, rows 56 to 63: a black checker, the rest shows through
  for (uint8_t x = x0; x < x0 + w; x++) page[x] &= x & 1 ? 0x55 : 0xAA;   // every other pixel of the page goes black
  printAt(x0 + 2, 58, label);
  textWhite = false;
}

static void drawBattle() {
  for (uint8_t h = 0; h < 2; h++) {
    AWFighter &f = arena.fighters[h];
    drawSquare(h * 64, 0, 64, battleBacks + 4, f.back);
    // The figure lost last flickers out in its place: it is the slot before the first figure left.
    uint8_t first = 3 - figures(f.health);
    if (arena.boomTime & 2 && arena.boomHalf == h) first--;
    for (uint8_t i = first; i < 3; i++) {
      int8_t x = mirrorX(h, int8_t(pgm_read_byte(&figureXY[i][0])) + f.dx, 48);   // int8_t: the back figure stands at -16
      int8_t y = pgm_read_byte(&figureXY[i][1]);
      // The idle loop, 4 steps in blocks 1 to 4 of the sheet (block 0 is the shop's checkered one): wheels and rotors
      // (kinds 3 to 10 and the airlift, 13) step every 8 pictures, the rest every 16.
      uint8_t step = pictureCount >> 3;
      if (uint8_t(f.kind - 3) > 7 && f.kind != 13) step >>= 1;
      uint16_t frame = uint8_t(f.side * (2 * KindCount) + h * KindCount + f.kind) + uint16_t(((step & 3) + 1) * (4 * KindCount));
      SpritesU::drawBasic(x, y, 48, 48, battleUnits + 4, frame * Planes + arduboy.currentPlane(), SpritesU::MODE_PLUSMASKFX);
      if (arena.fxFrame != 255 && arena.fxHalf == h)   // muzzle flash at the front, sparks in the middle
        drawFX(x + (arena.fxFrame < SparkFrame ? (h ? -12 : 28) : 8), y + 12, 32, 32, battleFx, arena.fxFrame);
    }
  }
  if (arena.shotX != 255) drawFX(arena.shotX, 14, 32, 32, battleFx, ShotFrame);
  SpritesU::fillRect_i8(63, 0, 2, HEIGHT, 0);   // the line between the halves
  for (uint8_t h = 0; h < 2; h++) header(h, arena.fighters[h]);
}

// n steps of the scene, a picture each. With A held 2 of 3 steps have no picture: 3 times as fast. A lost figure's
// flicker runs on by itself.
static void battlePictures(uint8_t n) {
  static uint8_t skip;
  while (n) {
    if (skip) skip--;
    else {
      drawBattle();
      if (!sendLayer()) continue;
      if (Arduboy2Base::currentButtonState & A_BUTTON) skip = 2;
    }
    n--;
    if (arena.boomTime) arena.boomTime--;
  }
}

// Half h fires at the other half, whose health counts down to `left`.
static void battleShot(uint8_t h, uint8_t left) {
  AWFighter &s = arena.fighters[h], &t = arena.fighters[h ^ 1];
  playSound(SoundThump);
  arena.fxHalf = h;
  for (uint8_t i = 0; i < 16; i++) {   // muzzle flash, recoil, then the shot flies across the middle
    if (i < 8) { arena.fxFrame = i / 4; s.dx = i < 4 ? -2 : -1; }
    else { arena.fxFrame = 255; s.dx = 0; arena.shotX = h ? 64 - 4 * (i - 8) : 32 + 4 * (i - 8); }
    battlePictures(1);
  }
  arena.shotX = 255;
  playSound(SoundHit);
  arena.fxHalf = h ^ 1;
  for (uint8_t i = 0, k = 0, sp = 0; i < 24 || t.health > left; i++) {   // sparks, shake, health counts down
    arena.fxFrame = SparkFrame + sp;
    t.dx = i & 2 ? -1 : 1;
    if (k == 2 && t.health > left) {
      uint8_t before = figures(t.health);
      if (figures(--t.health) < before) {
        arena.boomHalf = h ^ 1;
        arena.boomTime = 12;
        playSound(t.health ? SoundHit : SoundDestroyed);
      }
    }
    if (++k == 3) { k = 0; sp ^= 1; }
    battlePictures(1);
  }
  t.dx = 0;
  arena.fxFrame = 255;
  battlePictures(20);
}

// The scene for a fight that fight() has decided: arena.fighters hold the health before it, the new health is
// `left0` for the attacker and `left1` for the defender. The counterattack plays when the attacker lost health.
static void battle(uint8_t left0, uint8_t left1) {
  arena.fxFrame = arena.shotX = 255;
  arena.boomTime = 0;
  scene = AWScene::Battle;
  wipe(true);
  battlePictures(PicturesPerSecond);   // 1 s to see who fights where
  battleShot(0, left1);
  if (left0 < arena.fighters[0].health) battleShot(1, left0);
  do {   // A or B goes back to the map, PRESS B blinks
    drawBattle();
    if (pictureCount & 32) {
      SpritesU::fillRect_i8(45, 57, 38, 6, 0);
      textWhite = true;
      printAt(47, 58, TX(LOCA_pressB));
      textWhite = false;
    }
  } while (!sendLayer() || !(confirmed() || backed()));
  wipe(false);
  scene = AWScene::Map;
}
