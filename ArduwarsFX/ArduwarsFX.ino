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

// Measuring build (MEASURE=1 ./run.sh, -DAW_MEASURE): dev readouts top left and a test army (Turn.h).
// The readouts: the worst work time per layer in microseconds (thinking and drawing) in the last
// second, then the layers that came late in the last second (more than 10 ms with sending). Must stay 0.
// A normal build has none of this.
#ifdef AW_MEASURE
uint16_t layerStart, worstTime, shownTime;
uint8_t pictures, lateLayers, shownLate;

static void drawNumber(uint8_t x, uint16_t n) {
  // White 3x5 digits on black at the top, straight into the screen buffer.
  static const uint8_t digits[] PROGMEM = {
    0x1f, 0x11, 0x1f,  0x12, 0x1f, 0x10,  0x1d, 0x15, 0x17,  0x15, 0x15, 0x1f,  0x07, 0x04, 0x1f,
    0x17, 0x15, 0x1d,  0x1f, 0x15, 0x1d,  0x01, 0x01, 0x1f,  0x1f, 0x15, 0x1f,  0x17, 0x15, 0x1f,
  };
  uint8_t *b = arduboy.getBuffer() + x;
  for (uint8_t i = 0; i < 21; i++) b[i] = 0;
  for (uint8_t i = 5; i-- > 0; n /= 10) {
    const uint8_t *d = digits + (n % 10) * 3;
    for (uint8_t j = 0; j < 3; j++) b[1 + i * 4 + j] = pgm_read_byte(d + j) << 1;
  }
}
#endif

// Sends the layer just drawn. Returns true once per picture, after reading the buttons: then think.
// The thinking time counts toward the next layer.
static bool sendLayer() {
#ifdef AW_SIM   // no screen, no sound, no waiting: every call is a picture
  arduboy.pollButtons();
  pictureCount++;
  return true;
#endif
#ifdef AW_MEASURE
  uint16_t took = micros() - layerStart;
  if (took > worstTime) worstTime = took;
  if (abg_detail::needs_display) lateLayers++;   // the timer already wants the next layer
  drawNumber(0, shownTime);
  drawNumber(22, shownLate);
#endif

  // The screen and the FX chip share their wires: the screen listens only now.
  FX::enableOLED();
  arduboy.waitForNextPlane();
  FX::disableOLED();
#ifdef AW_MEASURE
  layerStart = micros();
#endif
  soundStep();
  if (!arduboy.needsUpdate()) return false;
  arduboy.pollButtons();
  pictureCount++;
#ifdef AW_MEASURE
  if (++pictures == PicturesPerSecond) {
    pictures = 0;
    shownTime = worstTime;
    worstTime = 0;
    shownLate = lateLayers;
    lateLayers = 0;
  }
#endif
  return true;
}

// Map simulator build (SIM=1 ./run.sh build, -DAW_SIM, tools/ardens/sim.py): the AI plays both sides, no title,
// no screen. tools/ardens/sim.py finds this block in RAM by its tag, pokes the map and the seed in, sets go,
// reads the match at each turn start (turn, then it sets ack) and the winner. A normal build has none of it.
#ifdef AW_SIM
struct AWSim { char tag[4]; uint8_t size, map, seed, go, turn, ack; AWMatch *m; uint8_t *winner; uint8_t buys[2][KindCount]; };
volatile AWSim sim = { { 'A', 'W', 'S', 'M' }, sizeof(AWMatch) };
#endif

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
  FX::begin(FX_DATA_PAGE, FX_SAVE_PAGE);   // the save area: the match block, then the progress block
  progress(false);   // the won missions
  arduboy.audio.begin();   // the sound switch, kept in EEPROM
  soundBegin();            // music and beeps, moved on by sendLayer (AWSounds.cpp)
  FX::enableOLED();
  arduboy.startGray();
  FX::disableOLED();
#ifdef AW_SIM
  sim.m = &match;
  sim.winner = &winner;
#endif
#ifdef AW_MEASURE
  storyWon = 1;   // the speed test's STORY tour starts with mission 1 won, so it reaches the continent
#endif
}

// Title, match, results, title again. After a story mission the continent instead of the title.
void loop() {
  static bool next;   // back to the continent
#ifdef AW_SIM
  while (!sim.go) {}
  sim.go = 0;
  memset((void *)sim.buys, 0, sizeof(sim.buys));
  randomState = sim.seed;
  pictureCount = 0;   // the same seed plays the same match
  uint8_t map = sim.map;
#else
  uint8_t map = titleScreens(next);
#endif
  startMatch(map);
  next = match.mission;   // a story mission: back to the continent after it, also after QUIT
  while (!winner) {
#ifndef AW_MEASURE   // no room for the AI in the measuring build (the speed test plays 2 PLAYER)
    if (aiTurn) { aiPlay(); continue; }
#endif
    drawMap();
    if (sendLayer()) updateTurn();
    if (fogSweeping) fogSweep(FogPerLayer);   // the rest of the sweep of your turn's start
    else fogStep(FogPerLayer);   // here, not in sendLayer: in a box or a fight the stack is too deep for it
  }
#ifdef AW_SIM
  return;
#endif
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
