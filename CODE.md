# How the code works

Arduwars FX is a turn-based strategy game for the Arduboy FX and FX Mini. It is written in C++ for Arduino.
Start reading in [ArduwarsFX.ino](ArduwarsFX/ArduwarsFX.ino).

## The folders

| Folder or file | What is in it |
|---|---|
| [ArduwarsFX/](ArduwarsFX) | The game's code. |
| [ArduwarsFX/fxdata/](ArduwarsFX/fxdata) | Data for the second memory chip, the FX chip. You write `fxdata.txt` and `loca.txt` (the words on screen, but not map names, goals, story or credits). The build makes the rest. |
| [Assets/](Assets) | What the game is made from: pictures, maps, the story, the music. |
| [tools/](tools) | Python scripts that turn `Assets/` into chip data. |
| [run.sh](run.sh) | Builds the game and starts it in the Ardens emulator. |
| [ArduinoIDE/](ArduinoIDE/README.md) | How to build with the Arduino IDE. |
| [MapBuilder/](MapBuilder/README.md) | A web page to paint your own maps. |
| [Manual/](Manual) | The player's manual (PDF). |

## How the game runs

```
 switch on                         ArduwarsFX.ino   setup()
     |
     v
 start screen and menu  <----+     Title.h          (story map: Story.h)
     |                       |
     v                       |
 new match or saved match    |     Turn.h           startMatch()
     |                       |
     v                       |
 next turn  <-------+        |     Turn.h           startTurn(): save, get money
     |              |        |
 a player plays     |        |     Turn.h           updateTurn()
   or the computer  |        |     AI.h             aiPlay()
     |              |        |
 winner? -- no -----+        |
     | yes                   |
     v                       |
 result screen  -------------+     Title.h          results()
```

A story mission has no result screen. It goes back to the story map. If you give up, there is none too.
After the story's last mission the end credits roll.

**The map lists.** The menu lines VS AI and VS PLAYER each pick a map from their own list. A map says in its file
where it shows (`onePlayer`, `twoPlayer`) and under which heading (`category`). [tools/mapconv.py](tools/mapconv.py) sorts
each list by heading, then by name, and bakes the order and the names. A map without a heading goes last, under
OTHER. [Title.h](ArduwarsFX/Title.h) draws a heading as white letters on a black strip. The current heading stays
pinned in the top row while its maps scroll by, and the next heading comes up from below. The cursor skips headings.
A scroll bar shows where the cursor is in the list.

The game draws the screen 100 times a second. Between two drawings it reads the buttons and thinks.
The thinking must be short, or the picture flickers. So the computer player thinks in small pieces.

The screen only knows black and white. The game switches very fast between two pictures, one dimmer.
Your eye sees four shades.

## How the map is drawn

**Before the game.** [tools/mapconv.py](tools/mapconv.py) paints each map as one big picture: ground, roads,
buildings and sea. It cuts the picture into squares of 32 by 32 pixels. Equal squares are stored only once.
It paints the sea 16 times, each with different sun glints.

**Where a tile goes.** The map is a field of diamonds, each 48 pixels wide and 24 high. Tile (column c, row r)
sits at x = (c - r) * 24 and y = (c + r) * 12 on the map picture. The camera is the part of the picture you
see. The D-pad moves it 2 pixels each picture, 4 while you hold A. The cursor is the tile under the middle
of the screen.

**One layer.** Each layer is drawn in these steps, back to front:

```
 1 map squares     up to 15 squares from the FX chip    MapView.h  drawMap()
 2 fog             half of the pixels of a hidden tile  Rules.h    drawTiles()
 3 move range      gray checker and a moving outline    Rules.h    drawTiles()
 4 the draw list   units, flags, cursor, arrow,         MapView.h  drawMap()
                   tops of trees, mountains, buildings
 5 health numbers and capture bars
 6 top bar                                              Turn.h     drawTopBar()
```

**The draw list.** Units, flags and the cursor move, so they are not in the map picture. The game keeps a list
of them. Each item has a key: how far back its tile is (the number c + r). Items with a small key are drawn first.
Trees, mountains and buildings are tall. A unit right behind one must be partly hidden by it. So the list also
holds the top of the tall tile: a piece of its picture, drawn again over the unit.

**Make the list rarely.** Making the list takes time. The game makes it ahead, for the screen plus 32 pixels
around it. It makes it again only when the camera leaves that area or a unit changes. The cursor's part of the
list is made again when the cursor moves to another tile.

**Small things.** Every 10 pictures the sea takes the next of its 16 painted versions. Each unit has 4 facings
with 8 idle steps on the FX chip, and takes a new step every 8 pictures. A plane is drawn 14 pixels higher, with
a shadow on its tile. The fog is one bit per tile, for the player whose turn it is.

## The code files

| File | Its job |
|---|---|
| [ArduwarsFX.ino](ArduwarsFX/ArduwarsFX.ino) | Switch on, the main loop, saving the won missions. |
| [Match.h](ArduwarsFX/Match.h) | Everything about the running match. This is also the save game. It also holds the few busiest variables, kept in spare CPU registers. |
| [Turn.h](ArduwarsFX/Turn.h) | Letters and boxes, a player's turn, orders, buying, starting a match, the hack on map 15. |
| [Rules.h](ArduwarsFX/Rules.h) | Walking, fighting, seeing, loading units onto carriers. Prices, strength and range of each unit, and who can hit whom. |
| [MapView.h](ArduwarsFX/MapView.h) | The camera, the cursor and drawing the map. |
| [Fog.h](ArduwarsFX/Fog.h) | The fog of war: which tiles you can not see. |
| [AI.h](ArduwarsFX/AI.h) | The computer player: it moves, fights, captures, carries stuck soldiers on an Airlift or a Lander, and buys by chance: most times the unit that would destroy the most of your army's cash value, sometimes another. |
| [Battle.h](ArduwarsFX/Battle.h) | The fight scene with its moving units. Hold A and it plays 3 times as fast. |
| [Story.h](ArduwarsFX/Story.h) | The story map, the talking scenes and the end credits roll. |
| [Title.h](ArduwarsFX/Title.h) | Start screen, menus and map lists, shop screen, credits card, result screen. |
| [AWSounds.cpp](ArduwarsFX/AWSounds.cpp) | Music and beeps. |
| [order.ld](ArduwarsFX/order.ld) | The order of the functions in program memory. [tools/order.py](tools/order.py) makes it. See trick 4. |
| [ArduboyG.h](ArduwarsFX/ArduboyG.h), [SpritesU.hpp](ArduwarsFX/SpritesU.hpp) | Borrowed code by Peter Brown (tiberiusbrown): gray shades and picture drawing. |

All `.h` files are pulled into `ArduwarsFX.ino`, so the compiler sees the game as one big file.
Only the music is compiled on its own.

## Where the data lives

The game has no classes of its own. It keeps its data in simple groups, called structs.

| Struct | What it holds | File |
|---|---|---|
| `AWMatch` | The whole match. There is one, called `match`. | Match.h |
| `AWUnit` | One unit: place, kind, health. Kinds 0 to 18, in this order: 0-2 soldiers, 3-9 vehicles, 10-13 aircraft, 14-17 boats, 18 Bulwark (a tough soldier). | Match.h |
| `AWBuilding` | One building: owner, how far it is captured. | Match.h |
| `AWMapHeader` | The size of the map and where to find it on the FX chip. | MapView.h |
| `AWDrawItem` | One thing to draw on the map. | MapView.h |
| `AWList`, `AWBattle`, `AWStory` | The menu, the fight scene, the story map. | Turn.h |

## How we made it fit

The Arduboy is tiny. It has 29,696 bytes for the program and 2,560 bytes of working memory (RAM).
The game uses 29,680 and 2,326. Here are the 10 biggest tricks.
A number shows how many bytes a trick saved when we measured it.

1. **Big things live on the FX chip.** Pictures, maps, words, story and music are there: about 9.8 MB.
   Moving only the music there saved 353 bytes.
2. **Strict compiler settings.** The compiler turns code into machine steps. 24 settings in
   [platform.local.txt](ArduinoIDE/platform.local.txt) tell it to make the program small. Saves 3,308 bytes.
   Only code that runs all the time is built to be fast. Building the code that lists what to draw
   on the map small instead saved about 680 bytes.
3. **USB is switched off.** The game does not talk to your computer. Saves 2,710 bytes and 138 bytes of RAM.
   To upload a new game, hold DOWN while you switch on.
4. **The functions sit in a clever order.** A call to a function less than 4 KB away takes 2 bytes of code.
   A farther call takes 4. [tools/order.py](tools/order.py) finds an order that keeps functions that call each
   other close, and writes it to [order.ld](ArduwarsFX/order.ld). `./run.sh order` makes it again. Saves 832 bytes.
5. **Your computer does the homework.** The build paints each map in advance and finds the routes the
   computer player follows. The Arduboy only looks them up. Preparing the start of a map this way saved 250 bytes.
6. **The screen's memory is scratch paper.** To find where a unit can walk, the game needs 954 bytes for a
   moment. It borrows them from the screen between two drawings, then wipes them.
7. **Tiny, shared memory.** A unit takes 4 bytes, a building 1 byte. The whole match takes 270 bytes.
   The top bar, the menu, the fight and the story map never show together, so they use the same bytes.
8. **Use things twice.** The shop is the menu screen with other words (saves 380 bytes). The health number
   on a unit is made of two boxes and a letter (saves 208 bytes).
9. **Small numbers.** Short numbers need less code. The place of a text on screen fits in 1 byte
   (saves 234 bytes). The place of a text on the FX chip fits in 2 bytes, not 3 (saves 264 bytes).
10. **The busiest variables live in spare CPU registers.** The CPU has 3 spare bytes of registers that nothing
    else uses. The game keeps its 8 busiest on/off switches and 2 busy numbers there. Reaching them takes 2 bytes
    of code, a normal variable takes 4 to 8. Six functions also reach their block of data through one pointer.
    Together this saves about 440 bytes.
