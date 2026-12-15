// Arduwars FX: a turn-based strategy game for the Arduboy FX and FX Mini.
// Grayscale: ArduboyG on timer 1 with park row sync (the bottom pixel row stays black), 4 shades from
// 2 layers per picture (L4_Contrast: layer 0 at half brightness, layer 1 at full brightness),
// 100 layers (50 pictures) a second. Every layer redraws the whole screen.
// On the device a gray flickers when it blinks under about 50 times a second: 3 layers at 100 did
// (FX Mini, 2026-11-26), and so does every layer that comes late.
// Art and maps live on the FX flash chip and are drawn with SpritesU.
#define ABG_IMPLEMENTATION
#define ABG_TIMER1
#define ABG_SYNC_PARK_ROW
// 100 layers a second: 8.8 ms per layer to think and draw. At 156 (ArduboyG's default, 5.2 ms) views
// with fog or many units come late.
#ifndef ABG_REFRESH_HZ   // DEFS="-DABG_REFRESH_HZ=156" ./run.sh build tries another rate
#define ABG_REFRESH_HZ 100
#endif
// The dim layer at screen setting 64 of 255 (ArduboyG's default is half, 127): half the setting still
// shone at about 70%, so dark and light gray looked alike. 32 made light gray almost white (FX Mini, 2026-11-27).
#define ABG_L4_DIM_CONTRAST 64
constexpr uint8_t Planes = 2;   // layers per picture
constexpr uint8_t PicturesPerSecond = ABG_REFRESH_HZ / Planes;
#include "ArduboyG.h"
#include <ArduboyFX.h>
#define SPRITESU_IMPLEMENTATION
#define SPRITESU_FX
#define SPRITESU_PLUSMASK
#define SPRITESU_RECT
#include "SpritesU.hpp"
#include "fxdata/fxdata.h"
#include "fxdata/mapTops.h"
#include "fxdata/arrowTiles.h"

ArduboyGBase_Config<ABG_Mode::L4_Contrast> arduboy;
ARDUBOY_NO_USB   // to upload, hold DOWN while switching on

#include "AWSounds.h"
#include "Match.h"
#include "MapView.h"
#include "Rules.h"

// Sends the layer just drawn. Returns true once per picture, after reading the buttons: then think.
// The thinking time counts toward the next layer.
static bool sendLayer() {
  // The screen and the FX chip share their wires: the screen listens only now.
  FX::enableOLED();
  arduboy.waitForNextPlane();
  FX::disableOLED();
  soundStep();
  if (!arduboy.needsUpdate()) return false;
  arduboy.pollButtons();
  pictureCount++;
  return true;
}

#include "Turn.h"
#include "AI.h"
#include "Story.h"
#include "Title.h"

// The won missions in the progress block, the second of the two save blocks (16 pages of 256 bytes on).
// Only a won mission writes it, 1 PLAYER and 2 PLAYER never touch it.
static void __attribute__((noinline)) progress(bool save) {
  FX::programSavePage += 16;
  if (save) FX::saveGameState(storyWon);
  else FX::loadGameState(storyWon);
  FX::programSavePage -= 16;
}

void setup() {
  arduboy.boot();
  GPIOR0 = GPIOR1 = GPIOR2 = 0;   // the hot variables (Match.h)
  cursorShown = true;
  FX::begin(FX_DATA_PAGE, FX_SAVE_PAGE);   // the save area: the match block, then the progress block
  progress(false);   // the won missions
  arduboy.audio.begin();   // the sound switch, kept in EEPROM
  soundBegin();            // music and beeps, moved on by sendLayer (AWSounds.cpp)
  FX::enableOLED();
  arduboy.startGray();
  FX::disableOLED();
}

// Title, match, results, title again. After a story mission the continent instead of the title.
void loop() {
  static bool next;   // back to the continent
  uint8_t map = titleScreens(next);
  wipe(false);
  startMatch(map);
  next = match.mission;   // a story mission: back to the continent after it, also after QUIT
  while (!winner) {
    if (aiTurn) { aiPlay(); continue; }
    drawMap();
    if (sendLayer()) updateTurn();
    if (fogSweeping) fogSweep(FogPerLayer);   // the rest of the sweep of your turn's start
    else fogStep(FogPerLayer);   // here, not in sendLayer: in a box or a fight the stack is too deep for it
  }
  if (winner == Quit) wipe(false);   // the save stays: CONTINUE starts that turn again
  else {
    playTheme(ThemeLose - (winner < 3 && (match.aiSide == NoAI || winner == viewer + 1)));   // the end tune
    if (!match.mission) results();   // a story mission: no stats, its card or scene follows at once
    match.day = 0;   // a finished match: no CONTINUE
    if (uint8_t m = match.mission)   // a lost mission stays open
      if (winner == 1) { setBit((uint8_t *)&storyWon, m - 1); progress(true); }
    FX::saveGameState(match);
  }
}
