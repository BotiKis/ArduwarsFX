# Add your own map to Arduwars FX

You made a map in the [Map Builder](https://botikis.github.io/ArduwarsFX/) and downloaded the `.tmx` file. This page shows every step from there to your Arduboy.

The game is one file. Your map goes inside it when you build the game on your computer. You do this once for each change. The first time takes some set-up. After that it is three commands.

## 1. What you need

- A Mac or a Windows PC.
- [Git](https://git-scm.com/downloads).
- [Python 3](https://www.python.org/downloads/) with the Pillow package.
- [arduino-cli](https://arduino.github.io/arduino-cli/latest/installation/).
- An Arduboy FX or Arduboy FX Mini, and a USB data cable. Or only the Ardens emulator, see step 6.

Install arduino-cli:

```bash
# Mac
brew install arduino-cli
```

```bash
# Windows
winget install ArduinoSA.CLI
```

Install Pillow:

```bash
python3 -m pip install Pillow
```

**On Windows** use **Git Bash** for every command on this page. It comes with Git. Write `python` where this page says `python3`.

## 2. Get the game (once)

```bash
git clone https://github.com/BotiKis/ArduwarsFX.git
cd ArduwarsFX
./run.sh setup
```

`./run.sh setup` loads the Arduboy support for arduino-cli. It needs the internet. The first time it can take a few minutes.

## 3. Put your map in

Copy your `.tmx` file into the folder `Assets/MapData`.

- Do not use the folder `Story`. Those are the story missions.
- The file name is the map name in the game. `my test map.tmx` shows as MY TEST MAP.
- The name has 11 letters at most. Use letters, numbers, spaces and hyphens.
- To change the name, rename the file.

## 4. Build the game

For the **Arduboy FX**:

```bash
./run.sh build
```

For the **Arduboy FX Mini**:

```bash
BOARD=arduboy-mini OUT=build/mini ./run.sh build
```

The FX and the FX Mini need their own build. An FX file on the Mini shows a white screen. The FX-C has its own file in the release (`...-FXC.arduboy`). It is the Mini build with other screen settings. To make it, build for the FX Mini with `DEFS="-DABG_DISCHARGE_CYCLES=8" BOARD=arduboy-mini OUT=build/fxc ./run.sh build`.

A build takes 2 to 10 minutes. It ends with a line like this:

```
FX data: 9867264 bytes
```

You get one file for each device:

| Device | File |
| --- | --- |
| Arduboy FX | `build/ArduwarsFX.arduboy` |
| Arduboy FX Mini | `build/mini/ArduwarsFX.arduboy` |

The build prints warnings about memory. They are normal.

Git now says that files in `ArduwarsFX/fxdata` changed. That is normal too. Do not commit them.

## 5. Check the map

Start the game. Choose **VS AI** or **VS PLAYER**. Your map is in the list under the heading you gave it in **Category**. A map with no category goes last, under OTHER.

- **Playable in** in the Map Builder decides the list. Tick VS AI, VS PLAYER or both. With both off the game hides the map.
- Each list needs at least one map.

## 6. Play it

**In the Ardens emulator.** Install [Ardens](https://github.com/tiberiusbrown/Ardens/releases). On a Mac put it in `/Applications/Ardens/`. Then run:

```bash
./run.sh
```

This builds the game and opens it in Ardens. If `run.sh` says it cannot find Ardens, make a file `local.env` next to `run.sh`. Put one line in it with the path of the program:

```
ARDENS="C:/path/to/Ardens.exe"
```

You can also open `build/ArduwarsFX.arduboy` from inside Ardens.

**On your Arduboy.**

1. Open the [Arduboy Web Flasher](https://bateske.github.io/ArduboyWebFlasher/) in Chrome or Edge.
2. Plug in the Arduboy with a USB data cable and turn it on. Stay in the menu.
3. Choose FILE SELECT and pick the `.arduboy` file for your device.
4. Press UPLOAD and pick the Arduboy.

A new upload clears your save. The game leaves out USB support to make room. So before another upload: switch the Arduboy off, hold **DOWN** and switch it on.

## 7. Change the map later

1. In the Map Builder choose **File, Open a map file**, or open the map from your saved maps.
2. Change it and download the `.tmx` again.
3. Put it into `Assets/MapData`. Replace the old file with the same name.
4. Build again and upload again.

To get a new version of the game itself, first remove what the build made, then update:

```bash
git restore ArduwarsFX/fxdata
git clean -fd ArduwarsFX/fxdata
git pull
```

Your `.tmx` files stay where they are.

## 8. When the build stops

The last line says which map file is the problem and what is wrong:

```
my very long map name.tmx: a map file name is up to 11 letters the game font holds, no apostrophe
```

Fix the map, download it again and build again. The **Checks** list in the Map Builder shows most problems before you build. When it says "The build takes this map", the build takes it.

| Limit | At most |
| --- | --- |
| Map size | 32 x 32 tiles |
| Buildings | 48 |
| HQs | 1 per side |
| Start units | 24 per side |
| Map name | 11 letters |
| Category | 17 letters |

The game shows the map name and the category in capitals. Use letters, numbers, spaces and hyphens. No apostrophe.

## 9. Share your map

Put the `.tmx` file into a zip, open [a new post on GitHub](https://github.com/BotiKis/ArduwarsFX/issues/new?title=Map%3A%20) and drag the zip into it. Write a few words about the map. You need a GitHub account. Good maps can become part of a later release. By posting a map you allow that.
