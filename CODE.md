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

The game draws the screen 100 times a second. Between two drawings it reads the buttons and thinks.
The thinking must be short, or the picture flickers. So the computer player thinks in small pieces.

The screen only knows black and white. The game switches very fast between two pictures, one dimmer.
Your eye sees four shades.

## The code files

| File | Its job |
|---|---|
| [ArduwarsFX.ino](ArduwarsFX/ArduwarsFX.ino) | Switch on, the main loop, saving the won missions. |
| [Match.h](ArduwarsFX/Match.h) | Everything about the running match. This is also the save game. |
| [Turn.h](ArduwarsFX/Turn.h) | Letters and boxes, a player's turn, orders, buying, starting a match. |
| [Rules.h](ArduwarsFX/Rules.h) | Walking, fighting, seeing. Prices, strength and range of each unit. |
| [MapView.h](ArduwarsFX/MapView.h) | The camera, the cursor and drawing the map. |
| [Fog.h](ArduwarsFX/Fog.h) | The fog of war: which tiles you can not see. |
| [AI.h](ArduwarsFX/AI.h) | The computer player. |
| [Battle.h](ArduwarsFX/Battle.h) | The fight scene. |
| [Story.h](ArduwarsFX/Story.h) | The story map and the talking scenes. |
| [Title.h](ArduwarsFX/Title.h) | Start screen, menus, shop screen, result screen. |
| [AWSounds.cpp](ArduwarsFX/AWSounds.cpp) | Music and beeps. |
| [ArduboyG.h](ArduwarsFX/ArduboyG.h), [SpritesU.hpp](ArduwarsFX/SpritesU.hpp) | Borrowed code by Peter Brown (tiberiusbrown): gray shades and picture drawing. |

All `.h` files are pulled into `ArduwarsFX.ino`, so the compiler sees the game as one big file.
Only the music is compiled on its own.

## Where the data lives

The game has no classes of its own. It keeps its data in simple groups, called structs.

| Struct | What it holds | File |
|---|---|---|
| `AWMatch` | The whole match. There is one, called `match`. | Match.h |
| `AWUnit` | One unit: place, kind, health. | Match.h |
| `AWBuilding` | One building: owner, how far it is captured. | Match.h |
| `AWMapHeader` | The size of the map and where to find it on the FX chip. | MapView.h |
| `AWDrawItem` | One thing to draw on the map. | MapView.h |
| `AWList`, `AWBattle`, `AWStory` | The menu, the fight scene, the story map. | Turn.h |

## How we made it fit

The Arduboy is tiny. It has 29,696 bytes for the program and 2,560 bytes of working memory (RAM).
The game uses 29,680 and 2,276. Here are the 10 biggest tricks.
A number shows how many bytes a trick saved when we measured it.

1. **Big things live on the FX chip.** Pictures, maps, words, story and music are there: about 5 MB.
   Moving only the music there saved 353 bytes.
2. **Strict compiler settings.** The compiler turns code into machine steps. 21 settings in
   [platform.local.txt](ArduinoIDE/platform.local.txt) tell it to make the program small. Saves 2,894 bytes.
   Only code that runs all the time is built to be fast. Building the code that lists what to draw
   on the map small instead saved about 680 bytes.
3. **USB is switched off.** The game does not talk to your computer. Saves 2,766 bytes and 140 bytes of RAM.
   To upload a new game, hold DOWN while you switch on.
4. **Your computer does the homework.** The build paints each map in advance and finds the routes the
   computer player follows. The Arduboy only looks them up. Preparing the start of a map this way saved 250 bytes.
5. **The screen's memory is scratch paper.** To find where a unit can walk, the game needs 954 bytes for a
   moment. It borrows them from the screen between two drawings, then wipes them.
6. **Tiny data.** A unit takes 3 bytes, a building 1 byte. The whole match takes 232 bytes.
7. **Screens share memory.** The top bar, the menu, the fight and the story map never show together.
   So they use the same bytes.
8. **Use things twice.** The shop is the menu screen with other words (saves 380 bytes). The health number
   on a unit is made of two boxes and a letter (saves 208 bytes).
9. **Small numbers.** Short numbers need less code. The place of a text on screen fits in 1 byte
   (saves 234 bytes). The place of a text on the FX chip fits in 2 bytes, not 3 (saves 264 bytes).
10. **One copy of shared code.** The compiler likes to paste a small helper into every spot that uses it.
    We tell it to keep one copy. For four map helpers this saves about 400 bytes.
