#!/usr/bin/env bash
# Build Arduwars FX and open it in the Ardens emulator. Runs on macOS and in Git Bash on Windows.
#   ./run.sh         build, then open in Ardens
#   ./run.sh build   build only (prints flash and RAM use)
#   ./run.sh order   build, then find a new order of the functions that makes the program smaller (about 2 minutes)
#   ./run.sh setup   first time on a machine: install board support
#   ./run.sh mapbuilder   copy the tile sheet and unit sheets into MapBuilder/ (run it after the art changes)
# Needs arduino-cli, and Python 3 with Pillow. Building in the Arduino IDE instead: ArduinoIDE/README.md.
set -e
cd "$(dirname "$0")"
[ -f local.env ] && . ./local.env   # per-machine settings, not in git (e.g. ARDENS=...)

GAME=${GAME:-ArduwarsFX}   # the sketch folder. GAME=... ASSETS=... OUT=... builds a test copy.
ASSETS=${ASSETS:-Assets}
ART=$ASSETS/Gamesprites
MAPS=$ASSETS/MapData
BOARD=${BOARD:-arduboy-fx}   # BOARD=arduboy-mini OUT=build/mini ./run.sh build: for the Arduboy FX Mini
OUT=${OUT:-build}
case "$(uname -s)" in MINGW*|MSYS*|CYGWIN*) WIN=1 ;; *) WIN= ;; esac
PY=$(command -v python3 || command -v python)

if [ "$1" = setup ]; then
  # MrBlinky's Arduboy board package. It brings Arduboy2 and ArduboyFX along.
  URL=https://raw.githubusercontent.com/MrBlinky/Arduboy-homemade-package/main/package_arduboy_homemade_index.json
  arduino-cli core update-index --additional-urls $URL
  arduino-cli core install arduboy-homemade:avr@1.4.1 --additional-urls $URL
  exit 0
fi

if [ "$1" = mapbuilder ]; then   # keeps the web Map Builder's art in sync with the game's
  cp $ART/map/tiles.png MapBuilder/tiles.png
  "$PY" tools/unitsheet.py --stills $ART/units/unitsAldren_24x24.png MapBuilder/units.png   # step 0 of the Aldren units
  "$PY" tools/unitsheet.py --stills $ART/units/unitsEnemy_24x24.png MapBuilder/unitsEnemy.png   # player 2
  echo "Map Builder art copied: tiles.png, units.png, unitsEnemy.png"
  exit 0
fi

# FX data.
# tools/mapconv.py bakes every Tiled map in Assets/MapData into the map pictures and the map list.
# tools/graysprite.py turns each 4-shade PNG into FX data that fxdata.txt includes.
# tools/arrowart.py turns the arrow sheet into the movement arrow's tiles on the FX chip.
# tools/fxdata-build.py (MrBlinky's Arduboy-Python-Utilities, version 1.15, commit a5076ae)
# packs fxdata/fxdata.txt into fxdata.bin and writes fxdata.h with the addresses for the code.
# Both go into the game repo, so the Arduino IDE builds it without Python.
"$PY" tools/mapconv.py $MAPS $GAME/fxdata
# tools/unitsheet.py makes the game's unit sheets (4 facings, 8 idle steps) from the Aldren and the enemy sheet.
"$PY" tools/unitsheet.py $ART/units/unitsAldren_24x24.png $ART/units/unitsEnemy_24x24.png $OUT/units
for S in unitsA_24x24 unitsB_24x24 unitsA2_24x24 unitsB2_24x24 unitsA3_24x24 unitsB3_24x24; do
  "$PY" tools/graysprite.py $OUT/units/$S.png $GAME/fxdata/${S%_*}.txt >/dev/null
  "$PY" tools/graysprite.py --done $OUT/units/still/$S.png $GAME/fxdata/${S%_*}Done.txt >/dev/null   # done for the turn: still
done
# tools/battleart.py makes the battle scene's unit sheet (2 facings, player 2 from the enemy sheet) from the side views.
"$PY" tools/battleart.py $ART/battle/battleUnits_48x48.png $OUT/units $ART/battle/battleUnitsEnemy_48x48.png
"$PY" tools/graysprite.py $OUT/units/battleUnits_48x48.png $GAME/fxdata/battleUnits.txt >/dev/null
"$PY" tools/graysprite.py $ART/battle/battleBacks_64x64.png $GAME/fxdata/battleBacks.txt >/dev/null   # opaque: no mask
"$PY" tools/graysprite.py --blink $ART/map/cursor_48x24.png $GAME/fxdata/cursor.txt >/dev/null   # the cursor and its blink
for S in map/hackCard_128x40 map/marks_16x16 map/sandbags_24x8 battle/battleFx_32x32 story/storyFlag_32x32 story/victoryBadge_32x32 story/continentFog_48x48; do
  N=${S#*/}
  "$PY" tools/graysprite.py $ART/$S.png $GAME/fxdata/${N%_*}.txt >/dev/null
done
"$PY" tools/graysprite.py $ART/menus/menuBack_128x64.png $GAME/fxdata/menuBack.txt >/dev/null   # opaque: no mask
"$PY" tools/graysprite.py --mask $ART/story/endCard_128x128.png $GAME/fxdata/endCard.txt >/dev/null   # the end credits picture
"$PY" tools/titlelayers.py $GAME/fxdata $ART/menus/title-0*.png >/dev/null   # the start screen's layers
for S in pinup_56x64 headings_80x16 plates_80x16 shopMoney_56x8 shopBand_128x16; do   # menu screen and shop: always with a mask, so any art draws the same way
  "$PY" tools/graysprite.py --mask $ART/menus/$S.png $GAME/fxdata/${S%_*}.txt >/dev/null
done
"$PY" tools/arrowart.py $ART/map/arrow_48x24.png $GAME/fxdata >/dev/null   # the movement arrow's tiles
"$PY" tools/tunes.py $GAME/AWSounds.cpp $ASSETS/Music/tunes.txt $GAME/fxdata >/dev/null   # the music's notes
# Story mode: tools/story.py checks the story script and packs it (it also stops the build on a bad letter),
# makes the portraits' mirrored copies for the right side, the dim copies show who listens.
if [ -f $ASSETS/Story/story.txt ]; then
  "$PY" tools/story.py $ASSETS/Story $ART/story $MAPS $GAME/fxdata $OUT/story
  "$PY" tools/graysprite.py $OUT/story/portraits_48x48.png $GAME/fxdata/portraits.txt >/dev/null
  "$PY" tools/graysprite.py --done $OUT/story/portraits_48x48.png $GAME/fxdata/portraitsDone.txt >/dev/null
  "$PY" tools/continentwater.py $ART/story/continentIso_128x128.png $OUT/story/continentIso_128x128.png   # the sea's 8 wave steps
  "$PY" tools/graysprite.py $OUT/story/continentIso_128x128.png $GAME/fxdata/continent.txt >/dev/null   # opaque: no mask
fi
# The game holds the font only from space to underscore: no lower case and no `{|} in a text (~ only marks a role line).
grep -n "^LOCA_.*'[^']*[a-z\`{|}][^']*'" $GAME/fxdata/loca.txt && { echo "loca.txt: a text has a letter the font does not hold (see above)"; exit 1; }
"$PY" tools/fxdata-build.py $GAME/fxdata/fxdata.txt >/dev/null
# fxdata.bin: data and the save block, as Ardens and a single-game upload want it. The package carries
# them apart (fxdata-data.bin, fxdata-save.bin), so a cart builder places the save block itself.

# Board: Arduboy FX or FX Mini, default options: Arduboy optimized core, Cathy3K bootloader (29,696 bytes for the game).
# They reach the FX chip on different pins: an FX build on the Mini shows a white screen.
# --library builds with the board package's Arduboy2, never the old one in the user library folder.
PLIBS="$(arduino-cli config get directories.data)/packages/arduboy-homemade/hardware/avr/1.4.1/libraries"
# The game only fits with the compiler settings in ArduinoIDE/platform.local.txt (one place for them,
# the Arduino IDE uses the same file). The build cache does not notice changed settings, so run.sh keeps
# its own in $OUT/cache, apart from the Arduino IDE's. Mixed caches gave wrong sizes.
FLAGS=$(sed -n 's/^compiler\.cpp\.extra_flags=//p' ArduinoIDE/platform.local.txt | tr -d '\r')
[ -n "$FLAGS" ] || { echo "ArduinoIDE/platform.local.txt: no compiler.cpp.extra_flags line"; exit 1; }
# The link line has the same settings plus the order of the functions in program memory: $GAME/order.ld,
# made by tools/order.py. Functions that call each other sit close, so most calls take 2 bytes instead of 4.
ELFFLAGS=$(sed -n 's/^compiler\.c\.elf\.extra_flags=//p' ArduinoIDE/platform.local.txt | tr -d '\r')
[ -n "$ELFFLAGS" ] || { echo "ArduinoIDE/platform.local.txt: no compiler.c.elf.extra_flags line"; exit 1; }
[ -n "$DEFS" ] && { FLAGS="$FLAGS $DEFS"; ELFFLAGS="$ELFFLAGS $DEFS"; }   # extra settings to try on a device, e.g. DEFS="-DABG_REFRESH_HZ=156". Use its own OUT.
compile() {   # $1: one more link setting
  arduino-cli compile --fqbn arduboy-homemade:avr:$BOARD \
    --build-path $OUT/cache \
    --library "$PLIBS/Arduboy2" \
    --build-property "compiler.c.extra_flags=$FLAGS" \
    --build-property "compiler.cpp.extra_flags=$FLAGS" \
    --build-property "compiler.c.elf.extra_flags=$ELFFLAGS $1" \
    --output-dir $OUT $GAME
}
compile
if [ "$1" = order ]; then
  # A new function order: 6 searches, each built, the smallest stays as $GAME/order.ld (the old one if none beats it).
  # An old order keeps working after code changes, it only gets a little worse. Run this when program memory is tight.
  TOOLS=$(ls -d "$(arduino-cli config get directories.data | tr '\\' '/')"/packages/arduino/tools/avr-gcc/*/bin | tail -1)
  case "$OUT" in /*|?:*) ABS=$OUT ;; *) ABS=$PWD/$OUT ;; esac
  [ -n "$WIN" ] && ABS=$(cygpath -m "$ABS")
  compile "-Wl,-Map=$ABS/order.map" >/dev/null
  for S in 1 2 3 4 5 6; do "$PY" tools/order.py "$TOOLS" $OUT/ArduwarsFX.ino.elf $OUT/order.map $OUT/order$S.ld $S & done
  wait
  cp $GAME/order.ld $OUT/order0.ld
  BEST=0; LEAST=999999
  for S in 0 1 2 3 4 5 6; do
    cp $OUT/order$S.ld $GAME/order.ld
    compile >/dev/null
    N=$("$TOOLS/avr-size" $OUT/ArduwarsFX.ino.elf | awk 'NR==2 {print $1 + $2}')
    echo "order $S: $N bytes"
    [ $N -lt $LEAST ] && { LEAST=$N; BEST=$S; }
  done
  cp $OUT/order$BEST.ld $GAME/order.ld
  compile
fi
cp $GAME/fxdata/fxdata.bin $OUT/
mv $GAME/fxdata/fxdata-data.bin $GAME/fxdata/fxdata-save.bin $OUT/   # only the package needs them, not the game repo
echo "FX data: $(wc -c < $OUT/fxdata.bin | tr -d ' ') bytes"

# ArduwarsFX.arduboy: game and FX data in one package, as uploaders load it.
DEVICE=ArduboyFX; [ $BOARD = arduboy-mini ] && DEVICE=ArduboyMini
(cd $OUT && printf '{"schemaVersion":3,"title":"Arduwars FX","binaries":[{"title":"Arduwars FX","filename":"ArduwarsFX.ino.hex","flashdata":"fxdata-data.bin","flashsave":"fxdata-save.bin","device":"'$DEVICE'"}]}' > info.json \
  && rm -f ArduwarsFX.arduboy && "$PY" -m zipfile -c ArduwarsFX.arduboy info.json ArduwarsFX.ino.hex fxdata-data.bin fxdata-save.bin)

case "$1" in build|order) exit 0 ;; esac

# Find Ardens: ARDENS from local.env, else the Mac app, else Ardens on PATH.
if [ -z "$ARDENS" ]; then
  if [ -x /Applications/Ardens/Ardens.app/Contents/MacOS/Ardens ]; then
    ARDENS=/Applications/Ardens/Ardens.app/Contents/MacOS/Ardens
  else
    ARDENS=$(command -v Ardens.exe || command -v Ardens || true)
  fi
fi
[ -n "$ARDENS" ] || { echo "Ardens not found. Put ARDENS=/path/to/Ardens in local.env"; exit 1; }

# Load the .elf so the Ardens debugger shows source and symbols, and the FX data beside it.
case "$OUT" in /*|?:*) ABS=$OUT ;; *) ABS=$PWD/$OUT ;; esac
ELF="$ABS/ArduwarsFX.ino.elf"
BIN="$ABS/fxdata.bin"
if [ -n "$WIN" ]; then
  taskkill //IM Ardens.exe //F >/dev/null 2>&1 || true
  ELF=$(cygpath -w "$ELF")
  BIN=$(cygpath -w "$BIN")
else
  pkill -x Ardens 2>/dev/null || true
fi
"$ARDENS" file="$ELF" file="$BIN" >/dev/null 2>&1 &
disown
echo "Ardens started"
