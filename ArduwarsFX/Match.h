#pragma once
// The state of a running match, in one compact block. The save game stores this block as it is (FX::saveGameState).
// Everything that never changes during a match (terrain, building places and kinds) stays on the FX chip.

// The CPU's 3 spare registers (GPIOR0 to 2: nothing in the board package or the libraries uses them) hold the
// variables the game touches most. A switch in GPIOR0 is set, cleared or tested in 2 bytes instead of 6 to 8,
// a byte in GPIOR1 or 2 is read or written in 2 bytes instead of 4. Together about 300 bytes of program memory.
// setup() gives them their start values. The names are macros: use them for nothing else.
struct AWFlags {
  uint8_t textWhite : 1;     // the title screens print white on black
  uint8_t arrowOn : 1;       // draw the arrow
  uint8_t mapChanged : 1;    // set when units or owners change: the draw list is made again
  uint8_t cursorShown : 1;   // false while a walk or a box shows
  uint8_t aiTurn : 1;        // the AI plays the side whose turn it is
  uint8_t rangeOn : 1;       // draw the range
  uint8_t walking : 1;
  uint8_t unloading : 1;     // the selected unit gets out of a carrier: one tile, then it waits
};
#define awFlags (*(volatile AWFlags *)&GPIOR0)
#define textWhite awFlags.textWhite
#define arrowOn awFlags.arrowOn
#define mapChanged awFlags.mapChanged
#define cursorShown awFlags.cursorShown
#define aiTurn awFlags.aiTurn
#define rangeOn awFlags.rangeOn
#define walking awFlags.walking
#define unloading awFlags.unloading
#define selSide (*(uint8_t *)&GPIOR1)   // the selected unit's side
#define printX (*(uint8_t *)&GPIOR2)    // where the next letter goes

// AW_NEAR(block), as the first line of a function that touches many fields of a global block: the function
// reaches them through one pointer, 2 bytes per field instead of 4. The empty asm hides the address from the
// compiler, which would undo it. It pays only in some functions (others get bigger): measure before adding one.
template<class T> static inline __attribute__((always_inline)) T *awHide(T *p) { __asm__ __volatile__("" : "=b"(p) : "0"(p)); return p; }
#define AW_NEAR(block) auto &block = *awHide(&::block)

constexpr uint8_t MaxUnits = 24;      // per side
constexpr uint8_t MaxBuildings = 48;  // per map, all owners
constexpr uint8_t MaxMapSize = 32;    // width and height
constexpr uint8_t NoAI = 2;
constexpr uint8_t VsAI = 128;       // titleScreens: the map + VsAI for 1 PLAYER
constexpr uint8_t Continue = 255;   // titleScreens: CONTINUE, the saved match
constexpr uint8_t StoryMission = 64;  // titleScreens: StoryMission + mission index, a story mission (Story.h)

enum class AWOwner : uint8_t { Neutral, Player1, Player2 };

// Unit kinds, game order: 0-2 infantry, 3-9 vehicles, 10-13 planes, 14-17 ships, then the BULWARK. AIRLIFT, LANDER, GUNBOAT
// and BULWARK new in Arduwars FX. The BULWARK walks like infantry but is not one (moveClass, canBoard, the workshop's shop).
constexpr uint8_t FirstPlane = 10, FirstShip = 14, KindCount = 19;
constexpr uint8_t Assist = 4, Airlift = 13, Lander = 16, Bulwark = 18;
static_assert(KindCount <= 24, "the attack table has 24 bits, the draw list 5 kind bits");

// 4 bytes per unit. A bitfield never crosses a byte here, see the comment in the old DataClasses.h.
// Room for 24 kinds: a 20th and more go into unitMove, unitPrice, unitSight, unitStats and attackTable (Rules.h),
// the art tools (unit sheets in groups of 8), tools/mapconv.py and the Map Builder. Planes and ships move up then:
// check the kind numbers in Airlift and in Battle.h's idle step.
struct AWUnit {
  uint8_t c : 5;          // grid column
  uint8_t moved : 1;
  uint8_t fortified : 1;
  uint8_t seen : 1;       // an enemy unit the AI has seen this turn
  uint8_t r : 5;          // grid row
  uint8_t high : 1;       // on a mountain or a building: sees 1 farther (setHigh in Rules.h)
  uint8_t facing : 2;     // 0 front-right, 1 front-left, 2 back-left, 3 back-right: the step order of pathDir
  uint8_t type;           // the unit kind
  uint8_t health;
  uint8_t kind() const { return type; }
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
  AWUnit units[2][MaxUnits];
  // Units inside a carrier, one bit per unit. They keep the carrier's tile (MapView.h: inside, loadOf).
  uint8_t cargo[2][(MaxUnits + 7) / 8];
  AWBuilding buildings[MaxBuildings];
  uint8_t mission;        // story mode: the mission 1-16, 0 none
  uint8_t goal[3];        // the win condition: a Goal, then the day or the goal's tile (Take, Escort)
  uint16_t goalLine;      // the text number of the line that tells it (maps other than story missions), 0 none
};

AWMatch match;
uint16_t storyWon;   // story mode: the won missions (up to 16), a bit each, in their own save block (progress, ArduwarsFX.ino)

// A story mission's record on the FX chip (storyMissions, tools/story.py): map, goal, goal values (the day,
// or the tile of the building to take), needs (a bit per mission, missions 9-16 in the last byte), spot on the continent (x halved), the continent's
// camera on it, then 16-bit offsets in storyText: name, scene before, scene after. The start setup is the map's.
enum : uint8_t { MisMap, MisGoal, MisNeeds = 4, MisX, MisY, MisCam, MisName = 9,
                 MisBefore = 11, MisAfter = 13, MisNeedsHigh = 15, MissionSize = 16 };
enum : uint8_t { GoalHQ, GoalDays, GoalTake, GoalEscort, GoalDestroy };   // as tools/story.py. Destroy: no code, every match ends so
uint8_t fxPeek(uint24_t at);   // MapView.h (shared with AWSounds.cpp)
static __attribute__((noinline)) uint8_t missionByte(uint8_t m, uint8_t field) {
  return fxPeek(storyMissions + 2 + m * MissionSize + field);   // after the count and the first story map
}
