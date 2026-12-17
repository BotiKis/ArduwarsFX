#pragma once
#include "fxdata/titleLayers.h"
// The title, in two screens. B confirms, A goes back.
// - Start screen: the picture in layers that glide with the D-pad, the logo and a white PRESS B.
// - Menu screen: the battlefield one shade darker, the pinup slides in on the left, a heading top right,
//   a list of slanted plates under it that scrolls, the chosen plate slides out. VS AI plays against the AI,
//   VS PLAYER is the hot seat (both open the map list), SOUND switches the sound and keeps it, CREDITS lists the names, each name's card on the left.
// Then the match (loop in ArduwarsFX.ino), then the result on the menu screen (VICTORY, DEFEAT or DRAW).

constexpr uint8_t MenuX = 54;         // left edge of the plates, they run off the right edge
constexpr uint8_t MenuY = 15;         // top of the first plate
constexpr uint8_t MenuStep = 14;      // plates apart
constexpr uint8_t MenuRows = 3;       // whole rows on screen, the top half of the next shows there is more
constexpr int8_t ChosenOut = 6;       // the chosen plate slides this far out to the left
constexpr uint8_t PinupW = 56;        // Assets/Sprites/pinup_56x64.png

// The list's state (`list`) shares its bytes with the top bar's letters, see Turn.h.

// A line of the maps list that is a category heading (mapLines, tools/mapconv.py: 255), no map to pick.
static __attribute__((noinline)) bool isHeading(int8_t line) { return list.heading == 1 && fxPeek(mapLines + list.at + line) == 255; }

// A category heading in row `row` of the maps list: white letters on a black strip, no plate.
static __attribute__((noinline)) void drawHeading(uint8_t row, AWText text) {
  uint8_t y = MenuY + MenuStep * row;
  SpritesU::fillRect(40, y + 3, 86, 8, 0);   // the scroll bar sits right of it
  textWhite = true;
  printAt(42, y + 5, text);
}

static void drawMenu() {
  AW_NEAR(list);
  uint8_t plane = arduboy.currentPlane();
  SpritesU::drawBasic(0, 0, WIDTH, HEIGHT, menuBack + 4, plane, SpritesU::MODE_OVERWRITEFX);   // no mask
  drawFX(48, 1, 80, 16, headings, list.heading);
  bool shop = list.heading >= HeadingShop;
  uint8_t shopKind = list.heading - HeadingShop + 2;   // the shop's building kind, used for a shop only
  if (shop) {   // a shop (Turn.h): the chosen unit's battle picture, the money on a plate, the specs on a band
    uint8_t side = match.side, k = shopUnit(shopKind, list.chosen);
    drawFX(2, 2, 48, 48, battleUnits, side * (2 * KindCount) + k + (canPay(k) ? 4 * KindCount : 0));   // too dear: the checkered block before the pictures
    drawFX(0, 0, 56, 8, shopMoney, 0);
    drawFX(0, 48, 128, 16, shopBand, 0);   // runs on behind the plates
    textWhite = true;
    printAt(2, 1, TX(LOCA_money));
    printNumber(printX, 1, match.money[side]);
    if (match.money[side]) printAt(printX, 1, TX(LOCA_hundreds));
    printAt(2, 52, TX(LOCA_move));
    printNumber(24, 52, pgm_read_byte(&unitMove[k]));
    printAt(2, 58, TX(LOCA_attackShort));
    printNumber(19, 58, unitStat(k, 0));
    printAt(33, 58, TX(LOCA_defense));
    printNumber(50, 58, unitStat(k, 2));
  } else drawFX(list.pinupX, 0, PinupW, 64, pinup, 0);   // behind the plates
  // A plate per line (Assets/Sprites/plates_80x16.png): dark with white letters, the chosen one white
  // with black letters, slid out to the left and 1 pixel up. A goes back, no list has a BACK line.
  AWText next = list.first, head = 0;
  uint8_t pin = list.heading == 1, lead = pin;   // the maps list: the top row is the category's heading, it stays while its maps scroll by
  for (uint8_t i = 0; i < list.count && i <= list.top + MenuRows; i++) {
    AWText text = next;
    next += textLength(text) + 1;
    bool h = isHeading(i);
    if (h && i <= list.top) head = text;
    if (h && i == list.top) lead = 0;   // the list starts on a heading: it is the top row, its first map comes right under it
    if (i <= list.top && (h || i < list.top)) continue;
    uint8_t row = i - list.top + lead;
    if (row > MenuRows) break;
    if (h) { drawHeading(row, text); continue; }
    if (text == TX(LOCA_soundOn) && !arduboy.audio.enabled()) text = TX(LOCA_soundOff);
    bool chosen = i == list.chosen;
    uint8_t x = MenuX - (chosen ? list.slide : 0);
    uint8_t y = MenuY + MenuStep * row - (chosen && list.slide > 2);
    drawFX(x, y, 80, 16, plates, chosen);
    bool dear = shop && !canPay(shopUnit(shopKind, i));
    textWhite = dear ? arduboy.currentPlane() : !chosen;   // a unit the player can not pay: light gray letters (lit in the bright layer only)
    printAt(x + 7 - 2 * shop, y + 5, text);   // a shop: 2 pixels more for 14 letters
  }
  if (pin) { drawHeading(0, head); drawScrollBar(126, 17, 44, list.chosen, list.count - 1); }   // the maps list: where the cursor is
  textWhite = false;
}

// The credits in the menu: the commander, the CREDITS heading and a white card under it with the lines of
// storyText (tools/story.py, 14 letters wide). Up and down scroll a line, holding repeats, the game's scroll bar
// on the card's right edge. Only whole lines show. A or B leaves. noinline: copied into titleScreens its locals
// would take stack for the whole game.
static __attribute__((noinline)) void creditsCard() {
  list.count = 0;   // no plates
  list.heading = 2;
  uint8_t top = 0, range = 0;   // rows scrolled, and at most
  while (true) {
    drawMenu();
    SpritesU::fillRect_i8(50, 19, 76, 44, 0);   // a black edge, 2 pixels short of the screen's right edge
    SpritesU::fillRect_i8(51, 20, 74, 42, 1);
    int16_t y = 24 - top;
    printX = 53;
    seekText(TX(storyText));
    for (char c; (c = FX::readPendingUInt8()) != 0; ) {
      if (c == '\n') { printX = 53; y += 7; }
      else if (y >= 21 && y < 57) { printY = y; printChar(c); }
    }
    FX::readEnd();
    int16_t last = y + top - 51;   // scrolled this far, the last line sits at the card's bottom
    range = last > 0 ? last : 0;
    if (range) drawScrollBar(123, 21, 40, top, range);
    if (!sendLayer()) continue;
    if (confirmed() || backed()) return;
    int8_t step = scrollStep();
    if (step > 0) top = top + 7 < range ? top + 7 : range;
    if (step < 0) top = top > 7 ? top - 7 : 0;
  }
}

// `count` texts from `first` on as a list on the menu screen. Returns the chosen line on B, -1 on A.
static int8_t menu(uint8_t heading, AWText first, uint8_t count, int8_t chosen) {
  AW_NEAR(list);
  scene = AWScene::Menu;
  list.first = first;
  list.count = count;
  list.heading = heading;
  list.chosen = chosen;
  list.top = 0;
  list.slide = 0;
  if (isHeading(chosen)) list.chosen++;   // the maps list starts with a heading
  while (true) {
    if (list.chosen < list.top) list.top = list.chosen;
    uint8_t rows = MenuRows - (heading == 1);   // the maps list keeps a row for its heading
    if (list.chosen >= list.top + rows) list.top = list.chosen - rows + 1;
    drawMenu();
    if (!sendLayer()) continue;
    list.pinupX = list.pinupX * 3 / 4;   // slides in, slower at the end
    if (confirmed()) { return list.chosen; }
    if (backed()) { return -1; }
    list.slide += (ChosenOut - list.slide + 1) >> 1;   // the chosen plate slides out, slower at the end
    int8_t next = stepChoice(list.chosen, list.count);
    while (next != list.chosen && isHeading(next)) {   // the cursor skips headings, on in the way it went
      next = arduboy.justPressed(UP_BUTTON) ? (next ? next - 1 : list.count - 1) : (next + 1 == list.count ? 0 : next + 1);
    }
    if (next != list.chosen) { list.chosen = next; list.slide = 0; }
  }
}

// The start screen until B. The picture is made of layers, back to front: sky, ground, dust, dust behind the
// troops, troops, tank, dust in front and the logo, which stands still (Assets/Sprites/title-NN-*-160x64.png, see tools/titlelayers.py). Each is a see-through picture
// of the 160x64 scene, the screen shows the middle 128 columns. Hold the D-pad and the layers glide that way,
// each its own distance (titleLean, less up and down), let go and they glide back. The two dust layers
// around the troops also drift on their own.
// A blinking white PRESS B on a black strip sits in the middle at the bottom.
static const int8_t titleLean[] PROGMEM = {-6, 3, 4, 7, 10, 16, 16, 0};   // pixels at full lean, minus: against the pad
static const int8_t titleLeanY[] PROGMEM = {-2, 2, 1, 2, 3, 5, 5, 0};      // the same up and down
// Drifting layers: pictures per pixel, 0 stands still. They repeat every 160 columns.
static const uint8_t titleDrift[] PROGMEM = {0, 0, 0, 8, 0, 0, 2, 0};
constexpr int8_t FullLean = 64;

// Moves a lean toward its target, slower at the end.
static __attribute__((noinline)) void glide(int8_t &lean, int8_t target) {
  int8_t d = (target - lean) >> 3;   // counted in int: from -64 to 64 does not fit an int8_t (the old jump)
  lean += d ? d : (target > lean) - (target < lean);
}

// A layer kept as a list of its pixels (see tools/titlelayers.py), moved by dx, dy on the screen.
// It repeats every 160 columns.
AW_FAST static void drawPixels(uint24_t at, int16_t dx, int8_t dy, uint8_t plane) {
  dx += 16;   // the shift in scene columns, wrapped into 0-159
  while (dx < 0) dx += 160;
  FX::seekData(at);
  while (true) {
    uint8_t x = FX::readPendingUInt8(), yShade = FX::readPendingUInt8();
    if (yShade == 0xFF) break;
    int16_t sx = x + dx;
    if (sx >= 160) sx -= 160;
    sx -= 16;
    int8_t y = (yShade >> 2) + dy;
    if (uint16_t(sx) >= WIDTH || uint8_t(y) >= HEIGHT) continue;
    uint8_t *b = arduboy.getBuffer() + (y >> 3) * WIDTH + sx, bit = 1 << (y & 7);
    if (yShade >> plane & 1) *b |= bit;
    else *b &= ~bit;
  }
  FX::readEnd();
}

static void progress(bool save);   // ArduwarsFX.ino

static __attribute__((noinline)) int8_t leaned(int8_t lean, const int8_t *table, uint8_t i) { return (lean * int8_t(pgm_read_byte(table + i))) >> 6; }

static void startScreen() {
  playTheme(ThemeMenu);
  int8_t lean = 0, leanY = 0;   // -64 to 64
  uint16_t drift = 0;   // counts pictures, 0 to 1279 (160 times 8 and 2)
  uint16_t held = 0;    // pictures LEFT + A are held
  while (true) {
    uint8_t plane = arduboy.currentPlane();
    for (uint8_t i = 0; i < TitleLayers; i++) {
      AWTitleLayer t;
      memcpy_P(&t, titleTable + i, sizeof t);
      int16_t x = t.x - 16 + leaned(lean, titleLean, i);
      int8_t y = t.y + leaned(leanY, titleLeanY, i);
      if (y > 0 && i == 0) SpritesU::fillRect_i8(0, 0, WIDTH, y, plane);   // light gray over the sky when it moves down
      if (i == 1 && y < t.y) SpritesU::fillRect_i8(0, HEIGHT - t.y + y, WIDTH, t.y - y, plane);   // light gray under the ground
      uint8_t slow = pgm_read_byte(titleDrift + i);
      if (slow) x -= drift / slow % 160;
      if (t.kind == 2) { drawPixels(titleLayers + t.start, x - t.x, y - t.y, plane); continue; }
      uint8_t mode = t.kind ? SpritesU::MODE_PLUSMASKFX : SpritesU::MODE_OVERWRITEFX;
      if (slow) {
        SpritesU::drawBasic(x + 160, y, t.w, t.h, titleLayers + t.start, plane, mode);
      }
      SpritesU::drawBasic(x, y, t.w, t.h, titleLayers + t.start, plane, mode);
    }
    pressB(56);
    if (!sendLayer()) continue;
    uint8_t b = Arduboy2Base::currentButtonState;
    glide(lean, b & RIGHT_BUTTON ? FullLean : b & LEFT_BUTTON ? -FullLean : 0);
    glide(leanY, b & DOWN_BUTTON ? FullLean : b & UP_BUTTON ? -FullLean : 0);
    if (++drift == 1280) drift = 0;
    held = b == (LEFT_BUTTON | A_BUTTON) ? held + 1 : 0;
    if (held == 10 * PicturesPerSecond) { storyWon = 0; progress(true); playSound(SoundDestroyed); }   // story from the beginning
    if (confirmed()) { return; }
  }
}

// The title screens. Returns the map picked, + VsAI for 1 PLAYER, StoryMission + a mission, or Continue
// (the saved match is in `match`). toStory: back from a story mission, straight to the continent (after a
// won one its scene after the battle plays first).
static uint8_t titleScreens(bool toStory) {
  while (true) {
    if (!toStory) startScreen();
    list.pinupX = -PinupW;
    uint8_t saved = FX::loadGameState(match) && match.day;   // a finished match is saved with day 0
    int8_t chosen = 0;
    while (true) {
      int8_t line = 0;   // 0 is STORY
      bool intro = false;
      if (toStory) {
        toStory = false;
        uint8_t m = match.mission - 1;
        storyCamera(m, true);
        if (winner != Quit) playScene(winner == 1 ? missionText(m, MisAfter) : TX(storyLost));   // won, or lost or a draw (QUIT plays nothing)
      } else {
        playTheme(ThemeMenu);
        chosen = menu(0, saved ? TX(LOCA_continue) : TX(LOCA_mainMenu), 5 + saved, chosen);
        if (chosen < 0) break;   // A: back to the start screen
        line = chosen - saved;
        if (line < 0) return Continue;
        intro = !line && !storyWon;   // STORY while no mission is won: the intro and mission 1's scene first
      }
      if (line == 3) { arduboy.audio.toggle(); arduboy.audio.saveOnOff(); }
      if (line == 4) {   // the credits: the menu screen with a card that scrolls (story.txt CREDITS, user 2026-12-15)
        playTheme(ThemeScene4);   // the finale's music
        creditsCard();
      }
      if (intro) {   // the intro, then mission 1's scene, then the continent to pick it (its scene does not play again)
        storyCamera(0, true);
        playTheme(ThemeScene1);
        playScene(TX(storyScenes));
        storyCamera(0, true);
        playScene(missionText(0, MisBefore));
      }
      if (line > 2) continue;
      int8_t m = 0;
      if (!line && (m = storyMap()) < 0) continue;
      if (saved && showBox(TX(LOCA_giveUpBattle), noYes, 3) != 1) continue;   // a new match takes the save's place
      if (!line) {
        if (m) playScene(missionText(m, MisBefore));   // mission 1's plays after the intro
        return StoryMission + m;
      }
      // each list shows its own lines (mapLists, tools/mapconv.py): its place in mapLines, the line count, the first text
      struct { uint8_t at, count; AWText names; } maps;
      FX::seekData(mapLists + line * 4 - 4);
      fxReadBytes((uint8_t *)&maps, sizeof(maps));
      FX::readEnd();
      list.at = maps.at;
      int8_t map = menu(1, maps.names, maps.count, 0);   // the maps, A goes back
      if (map < 0) continue;
      return fxPeek(mapLines + maps.at + map) + (line == 1 ? VsAI : 0);
    }
  }
}

// The end of a match: the menu screen with VICTORY, DEFEAT or DRAW on top and the result on a plate, B goes back to the title.
// The 8 numbers per player went for flash at the story merge (user, 2026-11-30).
static void results() {
  bool hotSeat = match.aiSide == NoAI, won = winner == viewer + 1;
  AWText head = winner == 3 ? TX(LOCA_draw) : !hotSeat ? (won ? TX(LOCA_youWin) : TX(LOCA_youLose))
                : winner == 1 ? TX(LOCA_p1Wins) : TX(LOCA_p2Wins);
  wipe(false);   // the bars close over the map
  list.pinupX = -PinupW;
  menu(winner == 3 ? 5 : hotSeat || won ? 3 : 4, head, 1, 0);   // heading VICTORY (3), DEFEAT (4) or DRAW (5), the line on its plate
  wipe(false);
}
