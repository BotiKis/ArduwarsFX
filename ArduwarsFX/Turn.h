#pragma once
// A turn, hot seat for 2 players on one device. Buttons: B confirms, A goes back.
// - Free cursor: B on an own unit that can still act selects it, B anywhere else opens End Turn.
// - Selected: the range and the arrow show. B on a tile in range walks there (or stays), then the unit
//   menu: Wait ends the unit's turn, Cancel (or A in the menu) puts it back and drops the selection. On the map A held pans faster.
// - End Turn: "N LEFT" jumps to a unit that can still act. END TURN wipes the map out, shows the
//   next player on black, and wipes in that player's view.
// Boxes, the walk and the wipe run their own loops: draw a layer, send it, think once per picture.
// The letters: the first 128 bytes of TinyfontSprite.c (Arduboy-TinyFont), space to underscore. The game prints
// no lower case, so the other 64 bytes stay out of the game (run.sh stops the build on lower case in loca.txt).
// The ^ is a pawn (the last 4 low nibbles): the top bar's mark for units that can still act.
const uint8_t TINYFONT_SPRITE[] PROGMEM = {
  0x00, 0xB0, 0x00, 0x00, 0xA1, 0x70, 0xE1, 0x50, 0x96, 0x4F, 0x26, 0x90, 0x0F, 0x1D, 0x07, 0x0C,
  0x00, 0x96, 0x69, 0x00, 0x4A, 0xE4, 0x4A, 0x00, 0x48, 0x44, 0x40, 0x00, 0x80, 0x68, 0x10, 0x00,
  0x0F, 0x99, 0xFB, 0x8F, 0x9D, 0xBD, 0xBB, 0xFB, 0x77, 0xD4, 0xD4, 0xDF, 0x1F, 0x1A, 0x1A, 0xFE,
  0x7F, 0x5D, 0x5D, 0xFF, 0x80, 0x5A, 0x00, 0x00, 0xA0, 0xA4, 0xAA, 0x00, 0x10, 0xBA, 0x34, 0x00,
  0xFF, 0x59, 0x53, 0xF3, 0xFF, 0x9B, 0x9B, 0x9E, 0xFF, 0xB9, 0xB9, 0x96, 0xFF, 0x95, 0x95, 0xD1,
  0x9F, 0xF4, 0x94, 0x0F, 0xFC, 0x29, 0x5F, 0x91, 0xFF, 0x18, 0x38, 0xF8, 0xFF, 0x92, 0x94, 0xFF,
  0xFF, 0x95, 0xD5, 0xF7, 0xBF, 0xB5, 0xDD, 0xD7, 0xF1, 0x8F, 0x81, 0xF1, 0xF7, 0x88, 0xC8, 0xF7,
  0x79, 0xC6, 0x46, 0x79, 0x09, 0xFD, 0x9B, 0x09, 0x01, 0x96, 0xF8, 0x00, 0x8C, 0x8F, 0x8F, 0x8C,
};

enum class AWTurn : uint8_t { Free, Selected };
AWTurn turn = AWTurn::Free;
// What boxes and the wipe draw behind them: the map, black, the menu screen (Title.h), the battle scene (Battle.h)
// or story mode's continent (Story.h).
enum class AWScene : uint8_t { Map, Black, Menu, Battle, Story };
AWScene scene;
static void drawMenu();
static void drawBattle();
static void drawStory();

// ---- Text and boxes ----

uint8_t printX, printY;
// A text is a 16-bit number in the code: its place in loca.txt's block on the FX chip, TX(LOCA_name).
// 0 is no text. 24-bit addresses cost 264 bytes more. LOCA_player1 must stay the first text in loca.txt.
typedef uint16_t AWText;
constexpr uint24_t TextBase = LOCA_player1 - 1;
#define TX(a) AWText((a) - TextBase)
static __attribute__((noinline)) void seekText(AWText t) { FX::seekData(TextBase + t); }
bool textWhite;           // the title screens print white on black

// One Tinyfont letter at printX, printY in black (white with textWhite), then printX moves on. Two letters share 4 bytes,
// one byte per column: the even letter in the low 4 bits, the odd one in the high 4 bits.
AW_FAST static void printChar(char c) {
  const uint8_t *letter = TINYFONT_SPRITE + ((c - 32) / 2) * 4;
  uint8_t *column = arduboy.getBuffer() + printX + (printY / 8) * WIDTH;
  uint8_t shift = printY % 8, down = pgm_read_byte(bitOf + shift);   // multiply instead of shifting: faster
  for (uint8_t i = 0; i < 4; i++) {
    uint8_t bits = pgm_read_byte(letter + i);
    uint16_t pixels = uint8_t(c & 1 ? bits >> 4 : bits & 15) * down;
    if (textWhite) {
      column[0] |= pixels;
      if (shift > 4) column[WIDTH] |= pixels >> 8;
    } else {
      column[0] &= ~pixels;
      if (shift > 4) column[WIDTH] &= ~(pixels >> 8);
    }
    column++;
  }
  printX += 5;
}

// The health badge of a hurt unit at screen x, y: a black box of 6x7, its inside of 5x6 at the bottom
// right white, the digit in black. Made of two rectangles and a letter (208 bytes less than its own
// drawing code, 0.12 ms more with 10 badges). The box may hang off the screen, the digit must fit.
static void drawBadge(int16_t x, int16_t y, uint8_t health) {
  SpritesU::fillRect(x, y, 6, 7, 0);
  SpritesU::fillRect(x + 1, y + 1, 5, 6, 1);
  printX = x + 2;
  printY = y + 2;
  printChar('0' + health);
}

// A text from the FX chip (fxdata/loca.txt) at x, y.
static void printAt(uint8_t x, uint8_t y, AWText text) {
  printX = x;
  printY = y;
  seekText(text);
  char c;
  while ((c = FX::readPendingUInt8()) != 0) printChar(c);
  FX::readEnd();
}

static uint8_t textLength(AWText text) {
  seekText(text);
  uint8_t n = 0;
  while (FX::readPendingUInt8()) n++;
  FX::readEnd();
  return n;
}

// The digits of n into p, at least `digits` of them. Returns the place after the last one.
static char *copyNumber(char *p, uint16_t n, uint8_t digits = 1) {
  char d[5];
  uint8_t i = 0;
  do { d[i++] = '0' + n % 10; n /= 10; } while (n || i < digits);
  while (i) *p++ = d[--i];
  return p;
}

static void printNumber(uint8_t x, uint8_t y, uint16_t n) {
  printX = x;
  printY = y;
  char digits[5];
  char *end = copyNumber(digits, n);
  for (char *p = digits; p < end; p++) printChar(*p);
}

// The game's scroll bar, for every list that scrolls: a light gray track 2 pixels wide and h rows high,
// a dark gray thumb 6 rows high, at pos of 0 to range.
static void drawScrollBar(uint8_t x, uint8_t y, uint8_t h, uint8_t pos, uint8_t range) {
  uint8_t plane = arduboy.currentPlane();
  SpritesU::fillRect_i8(x, y, 2, h, plane);   // light gray: lit only in the bright layer
  SpritesU::fillRect_i8(x, y + uint16_t(pos) * (h - 6) / range, 2, 6, plane == 0);   // dark gray: only in the dim layer
}

// Up or down for a scrolling list: 1 on a press, then again every 4 pictures while held, after 15.
static int8_t scrollStep() {
  static uint8_t held;
  uint8_t b = Arduboy2Base::currentButtonState;
  int8_t step = b & DOWN_BUTTON ? 1 : b & UP_BUTTON ? -1 : 0;
  if (!step) held = 0;
  else if (++held != 1 && (held < 15 || (held & 3))) step = 0;
  return step;
}

// B (confirm) or A (back) was pressed in this picture, with its beep. The chosen line after up and down, round the list.
static __attribute__((noinline)) int8_t scrollChoice(int8_t chosen, uint8_t count) {
  int8_t step = scrollStep();
  if (step > 0 && chosen < count - 1) chosen++;
  if (step < 0 && chosen > 0) chosen--;
  return chosen;
}
static __attribute__((noinline)) bool confirmed() {
#ifdef AW_SIM
  return true;   // the map simulator: every box closes at once
#endif
  if (!arduboy.justPressed(B_BUTTON)) return false;
  playSound(SoundConfirm);
  return true;
}
static __attribute__((noinline)) bool backed() {
  if (!arduboy.justPressed(A_BUTTON)) return false;
  playSound(SoundBack);
  return true;
}
static __attribute__((noinline)) int8_t stepChoice(int8_t chosen, uint8_t count) {
  if (arduboy.justPressed(DOWN_BUTTON)) chosen = chosen + 1 == count ? 0 : chosen + 1;
  if (arduboy.justPressed(UP_BUTTON)) chosen = chosen ? chosen - 1 : count - 1;
  return chosen;
}

// The look of every box in the match: a white panel with a black outline, 1 pixel round corners and
// the top right corner cut. A title sits white in a black tab on top, the panel starts 5 rows lower.
// Returns the panel's top row. The tab starts tabX to the right of the box (story mode: on the speaker's side).
constexpr uint8_t Notch = 5;
constexpr uint8_t MenuBoxX = 1, MenuBoxY = 10;   // the place of every box: top left, under the top bar
static uint8_t drawBox(uint8_t x, uint8_t y, uint8_t w, uint8_t h, AWText title, uint8_t tabX = 0) {
  if (title) {
    uint8_t tab = textLength(title) * 5 + 6, tx = x + tabX;
    SpritesU::fillRect_i8(tx + 1, y, tab - 1, 7, 0);
    SpritesU::fillRect_i8(tx, y + 1, 1, 6, 0);
    for (uint8_t i = 0; i < 4; i++) SpritesU::fillRect_i8(tx + tab + i, y + i, 1, 7 - i, 0);   // slope
    textWhite = true;
    printAt(tx + 3, y + 1, title);
    textWhite = false;
    y += 5;
    h -= 5;
  }
  uint8_t right = x + w - Notch;
  SpritesU::fillRect_i8(x + 1, y, right - x - 1, h, 0);
  SpritesU::fillRect_i8(x, y + 1, 1, h - 2, 0);
  SpritesU::fillRect_i8(x + 1, y + 1, right - x - 1, h - 2, 1);
  for (uint8_t i = 0; i < Notch; i++) {   // the cut corner and the right edge, a column each
    SpritesU::fillRect_i8(right + i, y + i, 1, h - i - (i == Notch - 1), 0);
    if (i < Notch - 1) SpritesU::fillRect_i8(right + i, y + i + 1, 1, h - i - 2, 1);
  }
  return y;
}

// The bar under the chosen line: light gray, 6 rows, 1 pixel round corners, the top right corner cut like
// the box's (3 pixels).
static void drawBar(uint8_t x, uint8_t y, uint8_t w) {
  uint8_t lit = LIGHT_GRAY >> arduboy.currentPlane() & 1;
  SpritesU::fillRect_i8(x + 1, y, w - 5, 6, lit);
  SpritesU::fillRect_i8(x, y + 1, 1, 4, lit);
  for (uint8_t i = 0; i < 4; i++) SpritesU::fillRect_i8(x + w - 4 + i, y + i, 1, 6 - i - (i == 3), lit);
}

static void drawScene() {
  if (scene == AWScene::Map) drawMap();
  else if (scene == AWScene::Black) memset(arduboy.getBuffer(), 0, WIDTH * HEIGHT / 8);
  else if (scene == AWScene::Battle) drawBattle();
  else if (scene == AWScene::Story) drawStory();
  else drawMenu();
}

// Every box sits at the top left, 10 rows down, on every screen (user, 2026-11-30): MenuBoxX, MenuBoxY.
// A list of options with a title, B picks one, A returns -1: the same as the leaving line (BACK, RETURN, NO). A question ends in ? and answers NO, YES.
// The chosen option sits on a light gray bar (drawBar), 1 pixel to the right. `number` goes in front of the first option.
// The options are the texts of `list` (a list in flash) whose bit is set in `shown`, bit 0 for the first. Returns the chosen
// text's place in that list, -1 when A closed the box. Lists built in RAM and compared as texts cost 316 bytes more.
static int8_t showBox(AWText title, const AWText *list, uint8_t shown, uint8_t number = 0) {
  uint8_t w = textLength(title) * 5 + 16, count = 0;   // a long title (ABANDON BATTLE?) or option (START MISSION) widens the box
  if (w < 56) w = 56;
  for (uint8_t i = 0, bits = shown; bits; i++, bits >>= 1) {
    if (!(bits & 1)) continue;
    count++;
    uint8_t l = textLength(pgm_read_word(list + i)) * 5 + 16;
    if (l > w) w = l;
  }
  int8_t chosen = 0;
  while (true) {
    drawScene();
    uint8_t ty = drawBox(MenuBoxX, MenuBoxY, w, 12 + count * 7, title) + 5;
    int8_t line = 0, pick = 0;
    for (uint8_t i = 0, bits = shown; bits; i++, bits >>= 1) {
      if (!(bits & 1)) continue;
      bool bar = line == chosen;
      uint8_t tx = MenuBoxX + 6 + bar;
      if (bar) { pick = i; drawBar(MenuBoxX + 2, ty - 1, w - 4); }
      if (line == 0 && number) { printNumber(tx, ty, number); tx = printX; }
      printAt(tx, ty, pgm_read_word(list + i));
      line++;
      ty += 7;
    }
    if (!sendLayer()) continue;
    if (confirmed()) return pick;
    if (backed()) return -1;   // A: what the leaving line does (BACK, RETURN, NO)
    chosen = stepChoice(chosen, count);
  }
}
// The answers of every question, and the ORDERS box's lines with their places (unitMenu).
const AWText noYes[] PROGMEM = { TX(LOCA_no), TX(LOCA_yes), TX(LOCA_no) };   // noYes + 1: YES, NO (the buy box)
const AWText orders[] PROGMEM = { TX(LOCA_load), TX(LOCA_attack), TX(LOCA_capture), TX(LOCA_unload), TX(LOCA_fortify), TX(LOCA_skipTurn), TX(LOCA_moveOrder), TX(LOCA_return) };
enum : uint8_t { OLoad, OAttack, OCapture, OUnload, OFortify, OSkip, OMove, OReturn };

// One line in a box without a title, in the boxes' place, B or A closes it (user, 2026-12-01).
static void dialog(AWText text) {
  uint8_t w = textLength(text) * 5 + 14;
  do {
    drawScene();
    printAt(MenuBoxX + 7, drawBox(MenuBoxX, MenuBoxY, w, 14, 0) + 5, text);
    if (fogSweeping) fogSweep(FogPerBox);   // YOUR TURN on the map: the fog is worked out under the box
  } while (!sendLayer() || !(confirmed() || backed()));
}

// The wipe: black bars close in from the top and the bottom, about 3 rows each per picture (12 pictures, 0.24 s).
// Out: they meet in the middle. In: they open from black. (The old game's sliding rows cost 114 bytes more, user 2026-11-30.)
static void wipe(bool in) {
  for (uint8_t step = 0; step < 12;) {
    uint8_t shift = in ? 128 - 11 * step : 11 * (step + 1);   // the last out step overshoots to 132: the bars overlap
    if (shift < 128) drawScene();   // all black: no time spent on a scene nobody sees (the battle scene cuts in on black)
    SpritesU::fillRect_i8(0, 0, WIDTH, shift / 4, 0);
    SpritesU::fillRect_i8(0, HEIGHT - shift / 4, WIDTH, shift / 4, 0);
    if (sendLayer()) step++;
  }
}

// ---- The turn ----

uint8_t winner;           // 1 player 1, 2 player 2, 3 a draw, Quit: the match is over
constexpr uint8_t Quit = 4;

static uint8_t readyUnits(uint8_t side) {
  uint8_t n = 0;
  AWUnit *u = &unitOf(side, 0);
  for (uint8_t i = match.unitCount[side]; i; i--, u++) n += !u->moved;
  return n;
}

// The top bar over the map: player, day, a pawn and the units that can still act (none: no pawn), CASH
// right-aligned. Its letters are found when the map changes (prepareTopBar, from updateMapView),
// each layer only draws them: 5 pixels per letter from x = 1.
constexpr uint8_t BarLetters = 25;
// The title screens (Title.h) keep their list in the same bytes: they never show together. A list is
// `count` texts that follow each other on the FX chip from `first` on (loca.txt).
struct AWList {
  AWText first;
  uint8_t count, heading;   // heading: 0 MENU, 1 MAPS, 2 CREDITS
  int8_t chosen, top;       // chosen line, first line on screen
  int8_t pinupX;            // the menu screen's pinup slides in
  int8_t slide;             // how far the chosen plate is out
};
// The battle scene (Battle.h) keeps its state in the same bytes: the map's top bar is not drawn while it shows,
// and fight() remakes the bar after it (refreshMap).
struct AWFighter {
  uint8_t side, kind, health;
  uint8_t back;       // background: terrain kind 0-6, 7 + building kind, 12 HQ of player 2, 13 sky
  uint8_t shields;    // cover of its tile + Fortify, 0 for planes (as in damage())
  int8_t dx;          // recoil and shake, toward the middle
};
struct AWBattle {
  AWFighter fighters[2];        // 0 left (attacker), 1 right (defender)
  uint8_t fxHalf, fxFrame;      // the muzzle flash or sparks on each figure of a half (fxFrame 255: none)
  uint8_t shotX;                // the shot in flight (255: none)
  uint8_t boomHalf, boomTime;   // a lost figure flickering out
};
// Story mode (Story.h) keeps its state there too: the continent and the match never show together.
struct AWStory {
  uint8_t camX, camY;     // the continent's part on screen: x in 2 pixel steps 0-192, y 0-192
  uint8_t faces[2];       // who stands left and right: cast * 3 + face, 255 nobody
  uint8_t speaker;        // the side whose box shows, 255 no box
  uint8_t typed;          // letters of the box shown so far
  bool full;              // all of them show
  AWText box;             // the box: the speaker's name, then the text
  uint8_t chosen;         // the mission under the cursor, 255 none
  uint16_t open;          // the missions to pick, a bit each
  uint8_t wave;           // the won flags' wave: pictures 0-47, a step every 8
  uint8_t seaTick, seaStep;   // the sea's glints: a step (0-7, the low 3 bits) every 20 pictures
};
static union {
  char barText[BarLetters];
  AWList list;
  AWBattle arena;
  AWStory story;
};
static_assert(sizeof(AWBattle) <= BarLetters, "the battle state must fit into the top bar's bytes");

static char *copyText(char *p, AWText text) {
  seekText(text);
  char c;
  while ((c = FX::readPendingUInt8()) != 0) *p++ = c;
  FX::readEnd();
  return p;
}

static void prepareTopBar() {
  uint8_t side = viewer;
  memset(barText, ' ', BarLetters);
  char *p = copyText(barText, match.aiSide != NoAI ? TX(LOCA_you) : side ? TX(LOCA_p2) : TX(LOCA_p1)) + 1;   // YOU against the AI
  p = copyNumber(copyText(p, TX(LOCA_day)), match.day) + 1;
  uint8_t ready = readyUnits(side);   // units that can still act: a pawn and how many (user, 2026-12-01)
  if (ready) { *p++ = '^'; copyNumber(p, ready); }
  char money[11];   // CASH 99900
  p = copyNumber(copyText(money, TX(LOCA_money)), match.money[side]);
  if (match.money[side]) p = copyText(p, TX(LOCA_hundreds));
  memcpy(barText + BarLetters - (p - money), money, p - money);
}

// Straight into the top 8 rows of the buffer: rows 0-5 white, row 6 black, row 7 stays map.
// The letters sit on row 1: a Tinyfont column (4 bits) shifted down by 1.
AW_FAST static void drawTopBar() {
  uint8_t *b = arduboy.getBuffer();
  for (uint8_t x = 0; x < WIDTH; x++) b[x] = (b[x] & 0x80) | 0x3f;
  for (uint8_t i = 0; i < BarLetters; i++) {
    char c = barText[i];
    if (c == ' ') continue;
    const uint8_t *letter = TINYFONT_SPRITE + ((c - 32) >> 1) * 4;
    uint8_t *col = b + 1 + 5 * i;
    for (uint8_t j = 0; j < 4; j++) {
      uint8_t bits = pgm_read_byte(letter + j);
      col[j] &= ~((c & 1 ? bits >> 4 : bits & 15) << 1);
    }
  }
}

static __attribute__((noinline)) void heal(AWUnit &u, uint8_t hp) { u.health = min(u.health + hp, FullHealth); }

// At the start of a turn, from Arduwars 1.1: a capture with nobody on the building starts over,
// each own city pays 2000, a unit on an own building of its kind heals 2 (planes at airports, ships at
// shipyards, land units at the others), each own Assist heals the own units next to it by 1.
static void upkeep() {
  uint8_t side = match.side;
  for (uint8_t i = 0; i < buildingCount; i++) {
    readBuilding(i);
    AWBuilding &b = match.buildings[i];
    if (!unitOn(bldC, bldR)) b.capture = fullCapture(bldKind);
    if (b.owner != side + 1) continue;
    if (bldKind == 1) { uint16_t &m = match.money[side]; m += 20; if (m > 999) m = 999; }
    uint8_t u = unitAt(side, bldC, bldR);
    if (u == 255) continue;
    AWUnit &on = unitOf(side, u);
    uint8_t kind = on.kind();
    if (kind < FirstPlane ? bldKind != 3 && bldKind != 4 : bldKind == (kind < FirstShip ? 3 : 4)) heal(on, 2);
  }
  for (uint8_t a = 0; a < match.unitCount[side]; a++) {
    AWUnit &as = unitOf(side, a);
    if (as.kind() != Assist) continue;
    AWUnit *o = &unitOf(side, 0);
    for (uint8_t i = match.unitCount[side]; i; i--, o++)
      if (distance(as, *o) == 1) heal(*o, 1);
  }
}

static AWText missionText(uint8_t m, uint8_t field);
// A story mission: the reinforcements whose day has come arrive as the day starts (tools/story.py:
// a count, then per unit its day and the AWUnit). A taken tile or a full army: that one stays away.
static void reinforce() {
  seekText(missionText(match.mission - 1, MisReinforce));
  for (uint8_t n = FX::readPendingUInt8(); n && match.unitCount[1] < MaxUnits; n--) {
    uint8_t day = FX::readPendingUInt8();
    AWUnit &u = unitOf(1, match.unitCount[1]);   // straight into the next free place, counted only when it arrives
    fxReadBytes((uint8_t *)&u, sizeof(u));
    if (day == match.day && !unitOn(u.c, u.r)) match.unitCount[1]++;
  }
  FX::readEnd();
}

static void aiLook();

// On black: the PLAYER box (YOUR TURN or ENEMY TURN in 1 PLAYER), upkeep, the fog of the shown side,
// for the AI the enemy units it sees, then the shown side's view wipes in.
static void startTurn() {
  // As in Arduwars 1.1: after the AI's turn the map stays (endTurn did not wipe) and YOUR TURN pops up on it.
  // Every other turn starts on black.
  bool onMap = scene == AWScene::Map;
  if (!onMap) scene = AWScene::Black;
#ifdef AW_SIM
  match.aiSide = match.side;   // the AI plays both sides
#endif
  bool hotSeat = match.aiSide == NoAI;
  aiTurn = match.side == match.aiSide;
  viewer = hotSeat ? match.side : match.aiSide ^ 1;
  // Save game: the match as the turn starts, into the save block. About 18 saves fill it, then it is
  // erased first (tens of ms without a layer).
  FX::saveGameState(match);
  upkeep();
  labCheck();
  if (!match.side && match.mission) reinforce();   // as the day starts, before YOUR TURN
#ifdef AW_SIM
  for (uint8_t t = ++sim.turn; sim.ack != t;) {}   // tools/ardens/sim.py reads the match
#endif
  if (onMap) {
    cursorShown = true;
    fogSweepStart();
    refreshMap();   // the units stand ready again, the top bar shows the new day and money
  }
  dialog(hotSeat ? (match.side ? TX(LOCA_player2) : TX(LOCA_player1)) : aiTurn ? TX(LOCA_enemyTurn) : TX(LOCA_yourTurn));
  randomState += pictureCount;   // the damage roll depends on when B was pressed
  if (onMap) return;
  computeFog();
  if (aiTurn) {
    selSide = match.side;
    AWUnit *u = &unitOf(viewer, 0);
    for (uint8_t i = match.unitCount[viewer]; i; i--, u++) u->seen = 0;
    aiLook();
  }
  cursorShown = !aiTurn;
  camX = match.viewX[viewer];
  camY = match.viewY[viewer];
  prepareBlocks();
  updateMapView();
  scene = AWScene::Map;
  wipe(true);
}

static void endTurn() {
  if (match.side && match.day == 255) { winner = 3; return; }   // after 255 days: a draw
  // The units that acted stand ready again, so the other player sees them as usual. Units inside a carrier
  // stay done: they do not count as ready.
  for (uint8_t i = 0; i < match.unitCount[match.side]; i++) unitOf(match.side, i).moved = inside(match.side, i);
  mapChanged = true;
  if (!aiTurn) {   // after the AI's turn the map stays, see startTurn
    match.viewX[match.side] = camX;
    match.viewY[match.side] = camY;
    wipe(false);
    scene = AWScene::Black;
  }
  match.side ^= 1;
  if (match.side == 0) match.day++;
  if (match.goal[0] == GoalDays && match.day >= match.goal[1]) { winner = 1; return; }   // a story mission: held out
  startTurn();
}

static void dropSelection() {
  turn = AWTurn::Free;
  rangeOn = arrowOn = false;
  cursorShown = true;
  prepareCursor();
}

// The units inside the selected carrier come along from (c0, r0) to its tile.
static void moveCargo(uint8_t c0, uint8_t r0) {
  AWUnit &u = selected();
  for (uint8_t k = 0; (k = cargoAt(selSide, c0, r0, k)) != 255; k++) {
    AWUnit &in = unitOf(selSide, k);
    in.c = u.c;
    in.r = u.r;
  }
}

// The selected unit walks along the arrow, 6 pictures per tile, the camera glides after it.
static void walkPath() {
  AWUnit &u = selected();
  walking = true;
  rangeOn = arrowOn = cursorShown = false;
  mapChanged = true;
  for (uint8_t i = 0, t = 0; i < pathLength;) {
    drawMap();
    if (!sendLayer()) continue;
    uint8_t d = pathDir[i];
    u.facing = d;
    int8_t dc = pgm_read_byte(&dirC[d]), dr = pgm_read_byte(&dirR[d]);
    uint8_t nc = u.c + dc, nr = u.r + dr;
    // drawn in the depth of whichever tile is further in front
    walkC = d < 2 ? nc : u.c;
    walkR = d < 2 ? nr : u.r;
    t++;
    int8_t sx = dc - dr, sy = dc + dr;
    walkX = tileX(u.c, u.r) + 12 + sx * 4 * t;
    walkY = tileY(u.c, u.r) + 10 + sy * 2 * t - (liftAt(u.c, u.r) * (6 - t) + liftAt(nc, nr) * t) / 6;   // onto a bridge, hill or mountain: up bit by bit through the step
    if (t == 6) { u.c = nc; u.r = nr; t = 0; i++; }
    camX += (walkX + 12 - WIDTH / 2 - camX) / 4;
    camY += (walkY + 18 - CenterY - camY) / 4;
    updateMapView();
  }
  walking = false;
  u.fortified = 0;   // walking leaves the sandbags behind
  setHigh(u);
  moveCargo(startC, startR);
  centerOn(u.c, u.r);
  refreshMap();
}

// ---- Fights ----

#include "Battle.h"

// The camera glides a quarter of the way to tile (c, r) each picture.
static void glideTo(uint8_t c, uint8_t r) {
  int16_t x = camX, y = camY;
  centerOn(c, r);
  int16_t dx = camX - x, dy = camY - y;
  camX = abs(dx) < 4 ? camX : x + dx / 4;
  camY = abs(dy) < 4 ? camY : y + dy / 4;
  updateMapView();
}

// Unit i of a side leaves the map (it blew up in the battle scene).
// The units inside a carrier go down with it.
static void removeUnit(uint8_t side, uint8_t i) {
#ifdef AW_SIM
  match.destroyed[side ^ 1]++;   // tools/ardens/sim.py reads it
#endif
  if (!(side | i) && match.goal[0] == GoalEscort) winner = 2;   // the escorted unit (player 1's first) is gone, also inside a carrier
  uint8_t last = --match.unitCount[side];
  unitOf(side, i) = unitOf(side, last);
  moveBit(match.cargo[side], i, last);
}
static void destroyUnit(uint8_t side, uint8_t i) {
  AWUnit &u = unitOf(side, i);
  uint8_t c = u.c, r = u.r;
  removeUnit(side, i);
  for (uint8_t k; (k = cargoAt(side, c, r, 0)) != 255;) removeUnit(side, k);
  if (!match.unitCount[side]) winner = 2 - side;   // the last unit is gone: the other side wins
  refog(c, r);   // its sight is gone, or it no longer blocks the view
  refreshMap();
}

// Unit u turns toward tile (c, r), along the longer of the two grid distances (facing order of pathDir).
static void face(AWUnit &u, uint8_t c, uint8_t r) {
  int8_t dc = c - u.c, dr = r - u.r;
  uint8_t f = 0;
  if (dc < 0) { dc = -dc; f = 2; }
  if (dr < 0) { dr = -dr; if (dr > dc) f = 3; }
  else if (dr > dc) f = 1;
  u.facing = f;
}

// The selected unit attacks enemy unit t. Units with reach 1 next to each other: a defender that lives
// hits back. The hits are rolled first, then the battle scene shows them, then lost units leave the map.
static __attribute__((noinline)) void hurt(AWUnit &u, uint8_t hit) { u.health = hit >= u.health ? 0 : u.health - hit; }
static void fight(uint8_t t) {
  uint8_t enemy = selSide ^ 1;
  AWUnit &a = selected(), &d = unitOf(enemy, t);
  face(a, d.c, d.r);
  d.facing = a.facing ^ 2;   // the other way
  a.moved = 1;
  rangeOn = cursorShown = false;
  setFighter(0, selSide, a);
  setFighter(1, enemy, d);
  uint8_t hit = rollDamage(damage(a, d));
  hurt(d, hit);
  if (d.health && distance(a, d) == 1 && unitReach(a.kind()) == 1 && unitReach(d.kind()) == 1 && (hit = damage(d, a)))
    hurt(a, rollDamage(hit));
#ifndef AW_SIM
  battle(a.health, d.health);
#endif
  if (!d.health) destroyUnit(enemy, t);
  if (!a.health) destroyUnit(selSide, selUnit);
  refreshMap();
}

// The next target from enemy unit `from` in direction dir (1 or -1), round the list.
static uint8_t nextTarget(uint8_t from, int8_t dir) {
  uint8_t n = enemyCount();
  for (uint8_t k = 0; k < n; k++) {
    from = (from + n + dir) % n;
    if (isTarget(from)) return from;
  }
  return from;
}

// The targets show like the move range, the camera glides to the chosen one. The D-pad steps through
// them (right and down forward, left and up back), B attacks, A goes back to the menu (returns false).
static bool chooseTarget() {
  uint8_t t = nextTarget(enemyCount() - 1, 1);
  rangeOn = cursorShown = true;
  prepareCursor();
  while (true) {
    drawMap();
    if (!sendLayer()) continue;
    AWUnit &e = enemy(t);
    glideTo(e.c, e.r);
    if (confirmed()) { fight(t); return true; }
    if (backed()) {
      AWUnit &u = selected();
      centerOn(u.c, u.r);
      updateMapView();
      return false;
    }
    if (arduboy.justPressed(RIGHT_BUTTON | DOWN_BUTTON)) t = nextTarget(t, 1);
    if (arduboy.justPressed(LEFT_BUTTON | UP_BUTTON)) t = nextTarget(t, -1);
  }
}

// Infantry on a building that is not its side's: the building loses the unit's health in capture
// points. At 0 it changes owner, the HQ ends the match. The unit hops on its tile meanwhile.
// A story mission: the selected unit is player 1's and stands on the goal building of a goal of this kind.
static __attribute__((noinline)) bool onGoal(uint8_t kind) {
  AWUnit &u = selected();
  return !selSide && match.goal[0] == kind && u.c == match.goal[1] && u.r == match.goal[2];
}

static void capture(uint8_t b) {
  static const uint8_t hop[12] PROGMEM = { 0, 2, 4, 5, 6, 6, 5, 4, 2, 0, 0, 0 };
  AWUnit &u = selected();
  u.moved = 1;
  walking = true;
  walkC = u.c;
  walkR = u.r;
  for (uint8_t f = aiTurn && isFog(u.c, u.r) ? 36 : 0; f < 36;) {   // the AI in the fog: no hop
    drawMap();
    if (!sendLayer()) continue;
    walkX = tileX(u.c, u.r) + 12;
    if (f % 12 == 9) playSound(SoundThump);   // lands
    walkY = tileY(u.c, u.r) + 10 - liftAt(u.c, u.r) - pgm_read_byte(&hop[f++ % 12]);
    mapChanged = f == 1;
    updateMapView();
  }
  walking = false;
  mapChanged = true;
  AWBuilding &bd = match.buildings[b];
  if (u.health < bd.capture) { bd.capture -= u.health; return; }
  readBuilding(b);
  bd.owner = selSide + 1;
#ifdef AW_SIM
  match.captured[selSide]++;   // tools/ardens/sim.py reads it
#endif
  bd.capture = fullCapture(bldKind);
  if (!bldKind || onGoal(GoalTake)) { winner = selSide + 1; return; }
  refog(u.c, u.r);
  if (aiTurn) { aiLook(); return; }
  updateMapView();
  playSound(SoundCaptured);
  dialog(TX(LOCA_captured));
}

// UNLOAD: the next unit inside the carrier on (c, r) gets out, a move of one tile (unloading, see floodRange).
// B on the carrier puts it back in. Returns false when nobody is left inside.
static bool unloadFrom(uint8_t c, uint8_t r) {
  uint8_t k = cargoAt(selSide, c, r, 0);
  if (k == 255) return false;
  clearBit(match.cargo[selSide], k);
  selUnit = k;
  startFortified = false;
  unloading = true;
  floodRange();
  turn = AWTurn::Selected;
  arrowOn = false;
  cursorShown = true;
  prepareCursor();
  refreshMap();
  return true;
}

// After the walk (or staying): ATTACK when a target is in reach, CAPTURE for infantry on a building
// of another owner, UNLOAD for a carrier with units inside, WAIT (FORTIFY for a land unit that stayed
// and has no sandbags yet), UNDO (takes the move back). On an own carrier: LOAD, UNDO. A unit that got out of a carrier: WAIT.
// After an ambush: no CAPTURE, no UNDO. No UNDO either when the walk
// uncovered an enemy.
static __attribute__((noinline)) void unitMenu(bool ambushed) {
  AWUnit &u = selected();
  uint8_t carrier = 255;   // the own carrier the unit walked onto
  for (uint8_t i = 0; i < match.unitCount[selSide]; i++)
    if (i != selUnit && !inside(selSide, i) && unitOf(selSide, i).c == u.c && unitOf(selSide, i).r == u.r) carrier = i;
  bool boarding = carrier != 255;
  bool canFortify = !boarding && !unloading && u.c == startC && u.r == startR && u.kind() < FirstPlane && !u.fortified;
  uint8_t b = buildingAt(u.c, u.r);
  bool canCapture = !boarding && !unloading && !ambushed && u.kind() < 3 && b != 255 && !mine(b);
  bool canCancel = !ambushed && !unloading && !uncovered();
  // An enemy next to the unit is always seen: clear its fog now (the fog waits while the menu is open),
  // so it shows before ATTACK. uncovered() above still saw it fogged, so UNDO stays off.
  for (uint8_t i = 0; i < enemyCount(); i++) { AWUnit &e = enemy(i); if (distance(u, e) == 1) setFog(e.c, e.r, false); }
  refreshMap();
  while (true) {
    rangeOn = arrowOn = cursorShown = false;
    prepareCursor();
    uint8_t shown = 1 << OLoad;
    if (!boarding) {
      shown = canFortify ? 1 << OFortify : u.fortified ? 1 << OSkip : 1 << OMove;   // a walk clears Fortify
      if (!unloading) {
        if (markTargets()) shown |= 1 << OAttack;
        if (canCapture) shown |= 1 << OCapture;
        if (loadOf(selSide, u.c, u.r)) shown |= 1 << OUnload;
      }
    }
    if (canCancel) shown |= 1 << OReturn;   // takes the move back
    int8_t o = showBox(TX(LOCA_orders), orders, shown);
    if (o < 0) {   // A: RETURN
      if (!canCancel) continue;
      o = OReturn;
    }
    if (o == OAttack) {
      if (chooseTarget()) break;
      continue;
    }
    if (o == OCapture) {
      capture(b);
      break;
    }
    if (o == OUnload) {
      u.moved = 1;
      unloadFrom(u.c, u.r);
      return;
    }
    if (o == OReturn) {
      // Cancel: back to where it stood, the selection drops (A is the fast pan on the map, as in Arduwars 1.1).
      uint8_t c = u.c, r = u.r;
      refog(startC, startR);
      refog(c, r);
      u.c = startC;
      u.r = startR;
      u.fortified = startFortified;
      if (!boarding) moveCargo(c, r);
      setHigh(u);
      centerOn(startC, startR);
      updateMapView();
      break;
    }
    u.moved = 1;
    u.fortified |= canFortify;
    if (boarding) {
      setBit(match.cargo[selSide], selUnit);
      refreshMap();
    }
    break;
  }
  unloading = false;
  dropSelection();
}

// The shop of an own workshop, airport or shipyard with nobody on it: the menu screen (Title.h). The shop's name is its heading,
// the units it sells its list (each name carries its price in loca.txt), the chosen unit's battle picture, its specs and the money
// on the left (drawMenu). B asks BUY? and buys (the unit waits until the next turn), A closes. 380 bytes less than its own box (user, 2026-12-01).
// Per shop (workshop, airport, shipyard): its first unit kind (and the end), its list of names.
const uint8_t shopFirstOf[4] PROGMEM = { 0, FirstPlane, FirstShip, KindCount };
const AWText shopNames[3] PROGMEM = { TX(LOCA_unitNames), TX(LOCA_planeNames), TX(LOCA_shipNames) };
static uint8_t shopFirst(uint8_t kind) { return pgm_read_byte(shopFirstOf + kind - 2); }
static uint8_t shopCount(uint8_t kind) { return pgm_read_byte(shopFirstOf + kind - 1) - shopFirst(kind); }
constexpr uint8_t HeadingShop = 6;   // headings_80x16.png: MENU, MAPS, CREDITS, VICTORY, DEFEAT, DRAW, then the 3 shops

// A bought unit of kind k on tile (c, r): it waits until the next turn.
static void addUnit(uint8_t side, uint8_t k, uint8_t c, uint8_t r) {
  uint8_t price = pgm_read_byte(&unitPrice[k]);
  match.money[side] -= price;
#ifdef AW_SIM
  sim.buys[side][k]++;
#endif
  AWUnit &u = unitOf(side, match.unitCount[side]++);
  uint8_t *raw = (uint8_t *)&u;   // c and moved, r, kind and full health (the layout of AWUnit, Match.h)
  raw[0] = c | 0x20;
  raw[1] = r;
  raw[2] = k | FullHealth << 4;
  setHigh(u);
  enemyHQ(side);   // it faces the enemy HQ
  face(u, bldC, bldR);
  refog(c, r);
}

// The side whose turn it is can buy a unit of kind k: the money and room in the army (MaxUnits).
static bool canPay(uint8_t k) { return pgm_read_byte(&unitPrice[k]) <= match.money[match.side] && match.unitCount[match.side] < MaxUnits; }
static int8_t menu(uint8_t heading, AWText first, uint8_t count, int8_t chosen);
static void shop(uint8_t kind) {
  uint8_t side = match.side;
  int8_t chosen = 0;
  while ((chosen = menu(HeadingShop + kind - 2, pgm_read_word(&shopNames[kind - 2]), shopCount(kind), chosen)) >= 0) {
    uint8_t k = shopFirst(kind) + chosen;
    if (!canPay(k)) continue;   // too dear, or a full army
    if (showBox(TX(LOCA_buyAsk), noYes + 1, 3) != 0) continue;   // BUY? YES, NO: YES is the default (user, 2026-12-01)
    addUnit(side, k, cursorC, cursorR);
    break;
  }
  scene = AWScene::Map;
  refreshMap();   // the list shared the top bar's bytes: the bar is made again
}

#ifdef AW_MEASURE
// Measuring build: a test army on map 0 and fixed test views, so tools/ardens/speedtest.py measures the
// same pictures in every build. A on the free cursor shows the next view.
// 16 units of player 1 packed by the forest (some hurt), 4 enemy tanks next to them.
static void testArmy() {
  for (uint8_t i = 0; i < 16; i++) {
    AWUnit &u = unitOf(0, i);
    u.c = 6 + i % 4; u.r = 5 + i / 4; u.setKind(i % 10); u.health = FullHealth - i % 3; u.facing = i;
    setHigh(u);
  }
  for (uint8_t i = 0; i < 4; i++) {
    AWUnit &u = unitOf(1, i);
    u.c = 10 + i % 2; u.r = 6 + i / 2; u.setKind(5); u.health = FullHealth; u.facing = 1;
  }
  match.unitCount[0] = 16;
  match.unitCount[1] = 4;
}

// Test views: tile under the cursor, then 0 plain, 1 unit 5 selected, 2 unit 0 selected with a
// zigzag arrow of 9 steps, 3 unit 11 (a Mech) attacks the enemy tank next to it: the battle scene.
const uint8_t testViews[][3] PROGMEM = {
  {7, 6, 0}, {7, 6, 1}, {8, 4, 2}, {13, 8, 0}, {8, 13, 0}, {2, 9, 0}, {5, 6, 0}, {6, 4, 0}, {9, 7, 3},
};
static void nextTestView() {
  static uint8_t view;
  uint8_t mode = pgm_read_byte(&testViews[view][2]);
  turn = AWTurn::Free;
  rangeOn = arrowOn = false;
  cursorShown = true;
  if (mode) {
    selSide = 0;
    selUnit = mode == 1 ? 5 : mode == 3 ? 11 : 0;
    floodRange();
    turn = AWTurn::Selected;
  }
  if (mode == 2) {
    for (uint8_t i = 0; i < MaxPath; i++) pathDir[i] = i & 1 ? 3 : 0;
    pathLength = MaxPath;
    arrowOn = true;   // drawn after the cursor (drawMap), so the cursor stays
  }
  centerOn(pgm_read_byte(&testViews[view][0]), pgm_read_byte(&testViews[view][1]));
  refreshMap();
  view = (view + 1) % (sizeof(testViews) / 3);
  if (mode == 3) { fight(2); turn = AWTurn::Free; }
}
#endif

// A 16-bit offset in a story mission's record (Match.h) into storyText, as a text number.
static AWText missionText(uint8_t m, uint8_t field) {
  return TX(storyText) + missionByte(m, field) + (missionByte(m, field + 1) << 8);
}

// A new match on a map, as in Arduwars 1.1: no units, 1000 money, the start buildings from the map.
// map: the map + VsAI for 1 PLAYER, StoryMission + a mission (against the AI, start money and units from
// the mission), or Continue (titleScreens loaded the saved match).
static void startMatch(uint8_t map) {
  bool saved = map == Continue;
  uint8_t mission = 0;
  if (saved) map = match.map;
  else if (map >= StoryMission && map < VsAI) {
    mission = map - StoryMission + 1;
    map = missionByte(mission - 1, MisMap) | VsAI;
  }
  memset(&match, 0, sizeof(match));
  match.mission = mission;
  match.aiSide = map & VsAI ? 1 : NoAI;   // the AI plays player 2
  loadMap(map & ~VsAI);
  match.day = 1;
  match.money[0] = match.money[1] = 10;
  if (mission--) {   // its goal and start setup: money, then per side the unit count and the units (tools/story.py)
    for (uint8_t i = 0; i < 3; i++) match.goal[i] = missionByte(mission, MisGoal + i);
    seekText(missionText(mission, MisStart));
    match.money[0] = FX::readPendingUInt8();
    match.money[1] = FX::readPendingUInt8();
    for (uint8_t side = 0; side < 2; side++) {
      uint8_t n = match.unitCount[side] = FX::readPendingUInt8();
      fxReadBytes((uint8_t *)match.units[side], n * sizeof(AWUnit));
    }
    FX::readEnd();
  }
  if (saved) FX::loadGameState(match);   // over the start: loadMap set the start owners and views
  playTheme(fxPeek(missionThemes + match.mission) + 1);   // the game theme, or a story mission's battle
#ifdef AW_MEASURE
  testArmy();
#endif
  winner = 0;
  turn = AWTurn::Free;
  startTurn();
}

// End Turn box: "N LEFT" (only while units can still act), END TURN, BACK, GIVE UP (asks GIVE UP BATTLE?, in story GIVE UP MISSION?). A works as BACK.
static void endTurnMenu() {
  static const AWText options[] PROGMEM = { TX(LOCA_unitsLeft), TX(LOCA_endTurn), TX(LOCA_back), TX(LOCA_giveUp) };
  uint8_t ready = readyUnits(match.side);
  int8_t chosen = showBox(TX(LOCA_command), options, ready ? 15 : 14, ready);   // BACK (2) and A (-1) close it
  if (chosen == 1) endTurn();
  if (chosen == 3 && showBox(match.mission ? TX(LOCA_giveUpMission) : TX(LOCA_giveUpBattle), noYes, 3) == 1) winner = Quit;
  if (chosen == 0)
    for (uint8_t i = 0; i < match.unitCount[match.side]; i++)
      { AWUnit &o = unitOf(match.side, i); if (!o.moved) { centerOn(o.c, o.r); updateMapView(); break; } }
}

// Once per picture on the map.
static void updateTurn() {
  uint8_t lastC = cursorC, lastR = cursorR;
  panCamera();
  updateMapView();
  if (turn == AWTurn::Selected && (cursorC != lastC || cursorR != lastR)) {
    buildPath(cursorC, cursorR);
    prepareCursor();   // the cursor stays on the arrow's end (user, 2026-11-30)
  }
#ifdef AW_MEASURE
  if (arduboy.justPressed(A_BUTTON)) { nextTestView(); return; }
#endif
  if (!arduboy.justPressed(B_BUTTON)) return;
  if (turn == AWTurn::Selected) {
    if (!cursorOn || !canStop(cursorC, cursorR)) return;
    playSound(SoundConfirm);
    bool ambushed = arrowOn && cutAtAmbush();
    AWUnit &u = selected();
    if (arrowOn && pathLength) {
      walkPath();
      refog(u.c, u.r);   // the new view first
      refog(startC, startR);
    }
    // a story mission: the escorted unit (player 1's first) stops on the goal building
    if (!selUnit && onGoal(GoalEscort)) { winner = 1; return; }
    updateMapView();
    if (ambushed) dialog(TX(LOCA_ambush));
    unitMenu(ambushed);
    return;
  }
  if (cursorOn) {
    uint8_t i = unitAt(match.side, cursorC, cursorR);
    if (i != 255 && !unitOf(match.side, i).moved) {
      playSound(SoundConfirm);
      selSide = match.side;
      selUnit = i;
      startFortified = unitOf(selSide, i).fortified;
      floodRange();
      turn = AWTurn::Selected;
      arrowOn = false;
      return;
    }
    if (!unitOn(cursorC, cursorR)) {
      uint8_t b = buildingAt(cursorC, cursorR);
      if (b != 255 && ownerOf(b) == match.side + 1 && isShop(bldKind)) {
        shop(bldKind);
        return;
      }
    }
  }
  endTurnMenu();
}
