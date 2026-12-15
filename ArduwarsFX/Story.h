#pragma once
// Story mode: a continent map with up to 16 missions against the AI, scenes before and after them.
// The script is Assets/Story/story.txt, tools/story.py packs it (storyMissions, storyText: see Match.h).
// - The continent (512x256, Assets/Story/continentIso_128x128.png) scrolls freely with the D-pad.
//   Won missions show a flag, open ones (not won, all they need won) a dot with a blinking ring, the chosen one in the cursor.
//   Both can be chosen: a won one's name box has the tab PRESS B TO REPLAY and a victory badge on its right end.
//   The map is free, A held pans twice as fast. Let go of the D-pad with an open mission near the screen's middle: it is
//   chosen and the map glides to it. The chosen one's name box has the tab PRESS B TO START MISSION. B opens a list box under its name:
//   START MISSION, QUIT TO MENU, BACK (asks QUIT TO MENU? NO, YES; the name box shows the goal meanwhile). With none chosen: STORY, QUIT TO MENU, BACK.
// - A scene: the characters stand at the bottom left (your side) and right, 48x48, the box over their lower
//   half. The speaker shows bright, the other one dark (portraitsDone). The letters type in, one per picture,
//   B shows them all, then the next box.
// The state lives in `story`, in the top bar's bytes (Turn.h).

constexpr uint8_t DPad = UP_BUTTON | DOWN_BUTTON | LEFT_BUTTON | RIGHT_BUTTON;
constexpr uint8_t FogMission = 10;   // GRAY WALL (mission 11) lifts the fog
constexpr uint8_t SnapDistance = 32;   // pixels (across plus down) from the screen's middle that pick a mission
constexpr uint8_t EndCardStop = 40;   // the roll stops with the end picture's rows 40-103 on screen, rows 0-39 rise behind the last lines

// noinline: copied into drawScene its locals would sit on the stack in every fight (14 bytes).
static __attribute__((noinline)) void drawStory() {
  uint8_t plane = arduboy.currentPlane();
  int16_t cx = story.camX * 2;   // 4x2 frames of 128x128, no mask, those off screen return at once
  bool card = (story.speaker | 1) == 3, roll = story.speaker == 3;   // the intro's cards: white letters on black, nobody stands. 3: the end credits roll
  if (card) arduboy.fillScreen(0);
  else {   // the continent at its sea's wave step (tools/continentwater.py: 8 frames a step), then the fog
    for (uint8_t f = 0; f < 8; f++)
      drawSquare((f & 3) * 128 - cx, (f >> 2) * 128 - story.camY, 128, continentIso + 4, f + (story.seaStep & 7) * 8);
    if (!(storyWon >> FogMission & 1)) {   // the fog over Zerakh: the 3 slices twice, drifting 0-3 pixels, each its own beat
      static const uint8_t fogSpots[] PROGMEM = { 55, 62, 87, 66, 115, 68, 25, 28, 57, 28, 89, 28 };   // x - 300, y: the lower row first
      for (uint8_t i = 0; i < 6; i++) {
        uint8_t t = pictureCount + i * 85;
        drawFX(300 + pgm_read_byte(fogSpots + i * 2) + (((t & 128 ? ~t : t) & 127) >> 5) - cx, pgm_read_byte(fogSpots + i * 2 + 1) - story.camY,
               48, 48, continentFog, i < 3 ? i : i - 3);
      }
    }
  }
  uint8_t count = card ? 0 : fxPeek(storyMissions), pick = 255;   // no marks on a black card
  uint16_t best = SnapDistance;
  for (uint8_t m = 0; m < count; m++) {
    int16_t x = missionByte(m, MisX) * 2 - cx, y = missionByte(m, MisY) - story.camY;
    bool won = bitAt((uint8_t *)&storyWon, m);
    if (!won && !bitAt((uint8_t *)&story.open, m)) continue;   // won and open ones can be chosen
    if (m == story.chosen) drawFX(x - 24, y - 12, 48, 24, cursor, 0);
    uint16_t d = abs(x - 64) + abs(y - 28);   // from its resting place near the screen's middle
    if (d < best) { best = d; pick = m; }
    if (won) {   // the won flag waves (6 steps, each mission its own), its pole's foot on the spot
      uint8_t f = (story.wave >> 3) + m;
      while (f >= 6) f -= 6;   // up to 20 with 16 missions
      drawFX(x - 7, y - 25, 32, 32, storyFlag, f);
    }
    else {
      if (pictureCount & 16) {   // a 10x10 black ring blinks around it
        SpritesU::fillRect(x - 5, y - 5, 10, 10, 0);
        SpritesU::fillRect(x - 4, y - 4, 8, 8, 1);
      }
      SpritesU::fillRect(x - 2, y - 2, 4, 4, 0);
    }
  }
  // the D-pad held: nothing chosen. Let go: the open or won one nearest the middle, if near. Not while a box shows.
  if (!story.box) story.chosen = Arduboy2Base::currentButtonState & DPad ? 255 : pick;
  if (story.speaker > 3) {   // no scene: the chosen mission's name at the bottom (its goal while the list box shows), its tab top right
    if (story.chosen > 15) return;
    AWText name = missionText(story.chosen, MisName);
    if (story.box) name += textLength(name) + 1;   // the goal comes right after the name (tools/story.py)
    bool won = bitAt((uint8_t *)&storyWon, story.chosen);
    printAt(6, drawBox(1, 45, 126, 18, won ? TX(LOCA_replay) : TX(LOCA_select)) + 4, name);
    if (won) drawFX(99, 31, 32, 32, victoryBadge, 0);   // the victory badge over the box's right end
    return;
  }
  for (uint8_t side = 0; side < 2; side++)
    if (story.faces[side] != 255)
      drawFX(side * 80, 0, 48, 48, side == story.speaker ? portraits : portraitsDone, story.faces[side] * 2 + side);
  uint8_t top = card ? 18 : drawBox(1, 34, 126, 29, story.box, fxPeek(TextBase + story.box - 1));   // the tab's place before the name
  int16_t y = top + 3;   // the first line's row
  if (roll) {   // the end credits: the lines rise from the bottom row, the end picture rises with them and stops
    uint16_t end = 59 + fxPeek(TextBase + story.box - 1), s = story.open >> 2;   // the lines' height (tools/story.py), a pixel every 4 pictures
    if (s > end) s = end;
    drawFX(0, end - s - EndCardStop, 128, 128, endCard, 0);
    y = 59 - s;
  }
  printX = 4;
  uint8_t n = story.typed;
  n = n > 127 ? 255 : n * 2;   // 2 letters a picture
  story.full = true;
  textWhite = card;
  seekText(story.box + textLength(story.box) + 1);
  for (char c; (c = FX::readPendingUInt8()) != 0; ) {
    if (!n-- && !roll) { story.full = false; break; }   // the roll shows all its letters
    if (c == '\n') { printX = 4; y += 7; }
    else if (uint16_t(y) < 60) { printY = y; printChar(c); }   // a letter needs 5 rows on screen
  }
  FX::readEnd();
  textWhite = false;
  if (story.full && pictureCount & 16) SpritesU::fillRect_i8(119, 57, 3, 3, 0);   // B for more
}

// Moves the continent a quarter of the way to mission m's spot (at once with `now`). camX counts 2 pixels
// (0-192), camY 1 (0-192). ponytail: it stops up to 3 steps short, nobody sees it.
static void storyCamera(uint8_t m, bool now) {
  for (uint8_t i = 0; i < 2; i++) {
    uint8_t &cam = (&story.camX)[i], to = missionByte(m, MisCam + i);
    cam = now ? to : cam + ((int16_t(to) - cam) >> 2);
  }
}

// A scene from storyText (see tools/story.py) over the continent as it stands.
static void playScene(AWText at) {
  AW_NEAR(story);
  scene = AWScene::Story;
  story.wave = story.seaStep = 0;   // the flags and the sea stand still in a scene
  story.faces[0] = story.faces[1] = 255;
  story.open = 0;   // no dots while it plays
  story.chosen = 255;   // nor the cursor on a won mission
  while (true) {
    seekText(at);
    uint8_t step = FX::readPendingUInt8(), arg = FX::readEnd();
    if (!step) break;
    if (step & 0x40) { storyCamera(arg, true); at += 2; continue; }   // the intro: the camera jumps to a mission's spot
    uint8_t side = step & 3;   // 2: a card
    if (step & 0x10) { story.faces[side] = arg; at += 2; continue; }
    story.speaker = side;
    story.box = at + 2;   // after the step and the name tab's place
    story.typed = 0;
    while (true) {
      drawScene();
      if (!sendLayer()) continue;
      if (story.typed < 250) story.typed++;
      if (side == 3 && story.open < 1280) story.open++;   // the roll's pictures, enough for 36 lines (no box uses story.open in a scene)
      if (backed()) goto skip;   // A skips the rest of the scene
      if (confirmed()) {
        if (story.full) break;
        story.typed = 250;
      }
    }
    if (side == 3) break;   // the roll ends the scene: its text is longer than textLength counts
    at = story.box + textLength(story.box) + 1;
    at += textLength(at) + 1;
  }
skip:
  story.speaker = 255;
}

// The continent until START on an open mission (returns it) or QUIT (returns -1).
static int8_t storyMap() {
  AW_NEAR(story);
  scene = AWScene::Story;
  story.speaker = 255;
  uint8_t count = fxPeek(storyMissions);
  story.open = story.wave = 0;
  story.box = 0;   // no list box
  story.chosen = 255;
  for (uint8_t m = 0; m < count; m++) {
    uint16_t needs = missionByte(m, MisNeeds) | missionByte(m, MisNeedsHigh) << 8;
    if (!bitAt((uint8_t *)&storyWon, m) && (needs & storyWon) == needs) {
      setBit((uint8_t *)&story.open, m);
      if (story.chosen > 15) story.chosen = m;   // the first open one
    }
  }
  if (story.chosen > 15) story.chosen = 0;   // all won: the camera rests on the first mission
  storyCamera(story.chosen, true);
  playTheme(fxPeek(missionThemes + 1 + story.chosen));   // the chapter of the first open mission
  while (true) {
    drawScene();
    if (!sendLayer()) continue;
    if (++story.wave >= 48) story.wave = 0;
    if (++story.seaTick >= 20) { story.seaTick = 0; story.seaStep++; }
    // the D-pad slides it 2 pixels a picture (4 with A held), once per picture: both layers show the same part
    uint8_t b = Arduboy2Base::currentButtonState;
    for (uint8_t i = !(b & A_BUTTON); i < 2; i++) {   // twice with A held
      if (b & LEFT_BUTTON && story.camX) story.camX--;
      if (b & RIGHT_BUTTON && story.camX < 192) story.camX++;
      if (b & UP_BUTTON && story.camY > 1) story.camY -= 2;
      if (b & DOWN_BUTTON && story.camY < 191) story.camY += 2;
    }
    if (story.chosen < 16) storyCamera(story.chosen, false);   // a chosen one (only after letting go): the map glides to it
    if (confirmed()) {   // B: the list box. None chosen: no START, STORY on top. A won one plays again
      static const AWText options[] PROGMEM = { TX(LOCA_start), TX(LOCA_quitToMenu), TX(LOCA_back) };
      bool none = story.chosen > 15;
      story.box = 1;   // the D-pad steps through the box, the mission stays chosen
      int8_t c = showBox(none ? TX(LOCA_mainMenu) : missionText(story.chosen, MisName), options, none ? 6 : 7);   // BACK (2) or A (-1) closes it
      if (c == 1)   // QUIT TO MENU asks again: NO, YES
        c = showBox(TX(LOCA_quitMenuAsk), noYes, 3) == 1 ? 3 : -1;
      story.box = 0;
      if (c == 0) return story.chosen;
      if (c == 3) return -1;
    }
  }
}
