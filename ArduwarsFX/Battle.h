#pragma once
// The battle scene (step 6): every fight cuts from the map to its own screen. The attacker stands in the
// left half, the defender in the right half, each on the background of its own tile. On top of each half:
// the side (PLAYER 1, PLAYER 2 or COMPUTER), a health bar with the number and a shield per point of cover.
// One figure per 3 or so health points (1 to 3, figures()). The attacker fires, the shot flies across, the
// defender's health counts down and its figures blow up one by one. Then the counterattack, then back.
// The rules (damage and roll) are decided in fight() (Turn.h) before the scene plays.
// Art (all on the FX chip, tools/battleart.py): battleBacks, battleUnits, battleFx, shield.
// Its state (`arena`, AWBattle in Turn.h) shares its bytes with the top bar's letters: fight() remakes the bar after it.

constexpr uint8_t BoomFrame = 5, ShotFrame = 2, SparkFrame = 3;
// Figure places in the left half (the right half is mirrored), back to front. n figures use the last n.
// A figure stays inside its half: x + 48 <= 64.
const int8_t figureXY[3][2] PROGMEM = { {-16, 8}, {16, 8}, {0, 16} };

static uint8_t figures(uint8_t health) { return (health * 3 + 9) / 10; }   // 10-7: 3, 6-4: 2, 3-1: 1

// x of a picture w wide in half h: the right half mirrors the left one.
static int16_t mirrorX(uint8_t h, int16_t x, uint8_t w) { return h ? WIDTH - x - w : x; }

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

static void drawBattle() {
  uint8_t plane = arduboy.currentPlane();
  for (uint8_t h = 0; h < 2; h++) {
    AWFighter &f = arena.fighters[h];
    SpritesU::drawBasic(h * 64, 0, 64, 64, battleBacks + 4, f.back * Planes + plane, SpritesU::MODE_OVERWRITEFX);
    for (uint8_t i = 3 - figures(f.health); i < 3; i++) {
      int16_t x = mirrorX(h, int8_t(pgm_read_byte(&figureXY[i][0])) + f.dx, 48);   // int8_t: the back figure stands at -16
      int8_t y = pgm_read_byte(&figureXY[i][1]);
      drawFX(x, y, 48, 48, battleUnits, f.side * (2 * KindCount) + h * KindCount + f.kind);
      if (arena.fxFrame != 255 && arena.fxHalf == h)   // muzzle flash at the front, sparks in the middle
        drawFX(x + (arena.fxFrame < SparkFrame ? (h ? -12 : 28) : 8), y + 12, 32, 32, battleFx, arena.fxFrame);
    }
    if (arena.boomTime && arena.boomHalf == h)
      drawFX(mirrorX(h, int8_t(pgm_read_byte(&figureXY[arena.boomSlot][0])) + 8, 32), pgm_read_byte(&figureXY[arena.boomSlot][1]) + 14,
             32, 32, battleFx, BoomFrame + (12 - arena.boomTime) / 3);
  }
  if (arena.shotX != 255) drawFX(arena.shotX, 20, 32, 32, battleFx, ShotFrame);
  SpritesU::fillRect(63, 0, 2, HEIGHT, 0);   // the line between the halves
  // The top strip of each half: side, health bar and number, shields.
  for (uint8_t h = 0; h < 2; h++) {
    AWFighter &f = arena.fighters[h];
    SpritesU::fillRect(h * 65, 0, 63, 15, 1);
    SpritesU::fillRect(h * 65, 15, 63, 1, 0);
    // PLAYER 1, PLAYER 2 and COMPUTER all have 8 letters: one tab width.
    AWText label = f.side == match.aiSide ? TX(LOCA_computer) : TX(LOCA_player1) + f.side * (LOCA_player2 - LOCA_player1);
    constexpr uint8_t w = 8 * 5 + 3;
    int16_t x = mirrorX(h, 0, w);
    SpritesU::fillRect(x, 0, w, 7, 0);
    textWhite = true;
    printAt(x + 2, 1, label);
    textWhite = false;
    x = mirrorX(h, 2, 22);
    SpritesU::fillRect(x, 8, 22, 6, 0);
    SpritesU::fillRect(x + 1, 9, 20, 4, 1);
    SpritesU::fillRect(x + 1, 9, f.health * 2, 4, plane == 0);   // dark gray: only in the dim layer
    printNumber(h ? x - 2 - (f.health > 9 ? 10 : 5) + 1 : x + 24, 9, f.health);
    for (uint8_t k = 0; k < f.shields; k++) drawFX(mirrorX(h, 58 - 5 * k, 5), 9, 5, 8, shield, 0);
  }
}

// n pictures of the scene. A lost figure's explosion runs on by itself.
static void battlePictures(uint8_t n) {
  while (n) {
    drawBattle();
    if (!sendLayer()) continue;
    n--;
    if (arena.boomTime) arena.boomTime--;
  }
}

// Half h fires at the other half, whose health counts down to `left`.
static void battleShot(uint8_t h, uint8_t left) {
  AWFighter &s = arena.fighters[h], &t = arena.fighters[h ^ 1];
  playSound(SoundThump);
  arena.fxHalf = h;
  for (uint8_t i = 0; i < 8; i++) {   // muzzle flash, recoil
    arena.fxFrame = i / 4;
    s.dx = i < 4 ? -2 : -1;
    battlePictures(1);
  }
  s.dx = 0;
  arena.fxFrame = 255;
  for (uint8_t i = 0; i < 8; i++) {   // the shot flies across the middle
    arena.shotX = h ? 64 - 4 * i : 32 + 4 * i;
    battlePictures(1);
  }
  arena.shotX = 255;
  playSound(SoundHit);
  arena.fxHalf = h ^ 1;
  for (uint8_t i = 0; i < 24 || t.health > left; i++) {   // sparks, shake, health counts down
    arena.fxFrame = SparkFrame + i / 3 % 2;
    t.dx = i % 4 < 2 ? 1 : -1;
    if (i % 3 == 2 && t.health > left) {
      uint8_t before = figures(t.health);
      if (figures(--t.health) < before) {
        arena.boomHalf = h ^ 1;
        arena.boomSlot = 3 - before;
        arena.boomTime = 12;
        playSound(t.health ? SoundHit : SoundDestroyed);
      }
    }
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
      SpritesU::fillRect(45, 57, 38, 6, 0);
      textWhite = true;
      printAt(47, 58, TX(LOCA_pressB));
      textWhite = false;
    }
  } while (!sendLayer() || !(confirmed() || backed()));
  wipe(false);
  scene = AWScene::Map;
}
