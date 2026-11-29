#pragma once
// The state of a running match, in one compact block. The save game stores this block as it is (FX::saveGameState).
// Everything that never changes during a match (terrain, building places and kinds) stays on the FX chip.

constexpr uint8_t MaxUnits = 24;      // per side
constexpr uint8_t MaxBuildings = 48;  // per map, all owners
constexpr uint8_t MaxMapSize = 32;    // width and height
constexpr uint8_t NoAI = 2;
constexpr uint8_t VsAI = 128;       // titleScreens: the map + VsAI for 1 PLAYER
constexpr uint8_t Continue = 255;   // titleScreens: CONTINUE, the saved match

enum class AWOwner : uint8_t { Neutral, Player1, Player2 };

// Unit kinds, game order: 0-2 infantry, 3-10 vehicles, 11-14 planes, 15-17 ships.
constexpr uint8_t FirstPlane = 11, FirstShip = 15, KindCount = 18;
constexpr uint8_t Assist = 4, APC = 10, Airlift = 14, Transport = 17;

// 3 bytes per unit. A bitfield never crosses a byte here, see the comment in the old DataClasses.h.
// The kind has 5 bits: 4 in the last byte, the 5th in the first (kind() and setKind()).
struct AWUnit {
  uint8_t c : 5;          // grid column
  uint8_t moved : 1;
  uint8_t fortified : 1;
  uint8_t kind16 : 1;     // kind 16 and up
  uint8_t r : 5;          // grid row
  uint8_t high : 1;       // on a mountain or a building: sees 1 farther (setHigh in Rules.h)
  uint8_t facing : 2;     // 0 front-right, 1 front-left, 2 back-left, 3 back-right: the step order of pathDir
  uint8_t kindLow : 4;
  uint8_t health : 4;
  __attribute__((noinline)) uint8_t kind() const { return kindLow | kind16 << 4; }
  void setKind(uint8_t k) { kindLow = k; kind16 = k >> 4; }
};

// 1 byte per building. Building i is building i of the map on the FX chip.
// Building kinds (map order): 0 HQ, 1 City, 2 Workshop, 3 Airport, 4 Shipyard, 5 Lab. The shops are 2-4.
constexpr uint8_t Lab = 5;
static bool isShop(uint8_t kind) { return uint8_t(kind - 2) < 3; }
struct AWBuilding {
  uint8_t owner : 2;      // AWOwner
  uint8_t capture : 6;    // capture points left
};

// Capture points, from Arduwars 1.1: infantry take their health off each turn they capture.
static uint8_t fullCapture(uint8_t kind) { return kind ? 15 : 20; }

struct AWMatch {
  uint8_t map;            // index in the map list
  uint8_t day;
  uint8_t side;           // whose turn: 0 player 1, 1 player 2
  uint8_t aiSide;         // the side the AI plays in 1 PLAYER, NoAI in hot seat
  uint16_t money[2];      // in hundreds: 10 shows as 1000
  int16_t viewX[2], viewY[2];   // each side's camera when its turn ended
  uint8_t unitCount[2];
  // For the results: enemy units each side destroyed, units bought, buildings taken, money spent in hundreds
  uint8_t destroyed[2], bought[2], captured[2];
  uint16_t spent[2];
  AWUnit units[2][MaxUnits];
  // Units inside a carrier, one bit per unit. They keep the carrier's tile (MapView.h: inside, loadOf).
  uint8_t cargo[2][(MaxUnits + 7) / 8];
  AWBuilding buildings[MaxBuildings];
};

AWMatch match;
uint8_t aiSeen[(MaxUnits + 7) / 8];   // the enemy units the AI has seen this turn, one bit per unit (not saved)
