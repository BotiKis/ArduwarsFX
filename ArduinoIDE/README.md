# Build Arduwars FX in the Arduino IDE

The game fills the whole program memory. It fits only with the compiler settings in `platform.local.txt`.
Without them the IDE says "Sketch too big".

## Set up once

1. In the Arduino IDE, add this Boards Manager URL (File > Preferences):
   `https://raw.githubusercontent.com/MrBlinky/Arduboy-homemade-package/main/package_arduboy_homemade_index.json`
2. Install **Arduboy Homemade** version **1.4.1** in the Boards Manager.
3. Copy `platform.local.txt` into the folder of that board package:
   - macOS: `~/Library/Arduino15/packages/arduboy-homemade/hardware/avr/1.4.1/`
   - Windows: `%LOCALAPPDATA%\Arduino15\packages\arduboy-homemade\hardware\avr\1.4.1\`
   - Linux: `~/.arduino15/packages/arduboy-homemade/hardware/avr/1.4.1/`
4. If a `platform.local.txt` is there already, keep a copy of it. Then replace it.
5. Remove or move away your own copy of the **Arduboy2** library, if you installed one
   (`Documents/Arduino/libraries/Arduboy2`). The IDE takes it instead of the board package's copy, and the
   game is then about 100 bytes too big.
6. Start the Arduino IDE again.

The settings apply to every sketch you build with this board package. Put your old file back to undo them.

## Build and upload

1. Open `ArduwarsFX/ArduwarsFX.ino`.
2. Choose the board **Arduboy FX** or **Arduboy FX Mini**. They need different builds: an FX build on the Mini
   shows a white screen.
3. Upload. The IDE sends only the program.
4. The pictures, maps and texts live on the FX chip: `ArduwarsFX/fxdata/fxdata.bin` (game data, the last 8 KB
   are the save block). Put it on the chip as development data, or pack it with the program into a
   `.arduboy` file.

## Change pictures, maps, story or music

The files in `ArduwarsFX/fxdata/` are made from `Assets/`. The script `run.sh` in the main folder remakes
them and builds the game. It needs `arduino-cli` and Python 3 with Pillow.
