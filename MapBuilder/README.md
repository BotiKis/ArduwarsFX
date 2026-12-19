# Arduwars FX Map Builder

Version 1.0. Paint maps for Arduwars FX in the browser: **https://botikis.github.io/ArduwarsFX/**

The [guide](guide.html) explains painting, win conditions, limits, and how to build the game with your map. Online it is the Help menu.

## Run it on your computer

Start a web server in the main folder of the game, then open http://localhost:8000/MapBuilder/

```bash
python3 -m http.server 8000
```

The page loads nothing from other sites. Your maps are saved in your browser.

## Your map in the game

Put the `.tmx` into `Assets/MapData` and run `./run.sh build`. All steps, from the download to your Arduboy: [ADD-YOUR-MAP.md](ADD-YOUR-MAP.md).

## More about the tools

- Scenery (barn, ruins, buoy) is placed anywhere, not on the tile grid. Click to place, drag to fine tune, the Move tool drags a piece, arrow keys nudge a pixel, Snap (or Shift) snaps to a tile, right-click removes.
- Grass, Tall grass and Trees are brushes: drag to scatter pieces, hold Option to take them away. Looks only.
- Dirt road: painted by tiles like the road, joins itself and the road. Looks only, no bridges.
- Cracked earth, Paving stones, Marsh and Ploughed soil (furrow direction in the inspector): painted by tiles ("Size" in the inspector paints a round patch), the edges fade by themselves, also under hills, mountains and forest (the texture lies on the ground around them). "Placement: Free" (or Shift) puts a patch right under the pointer, off the tiles. Looks only, on plains, grass and fields, and on flat roads when "Keep off roads" is unticked. Ploughed soil replaces the old field pieces, maps that have them still show them.
- Map settings: under "Playable in" tick VS AI, VS PLAYER or both (both off hides the map) and give the map a Category (its heading in the map lists, up to 17 letters, empty goes last under OTHER). Every map has a win condition. In VS AI and VS PLAYER it is Player 1's goal.
- Escort: set the win condition in the map settings, select one tile with Tile select and tick Goal tile. Any scenery can stand on it, the game shows only the picture.
- Custom Scenery: add your own picture with + (any size, see-through around it). It turns into 4 grays and is kept inside the map file. Place it anywhere, also on the black around the map. Flat ground never covers it. Forests, hills, mountains, bridges, buildings and scenery in front of it do. "Paint on top" draws it over all ground, buildings and scenery, units stay above it. A file with the same name replaces the picture. Rename it in the inspector, delete it there or with the X on its button (its placed copies go too). Looks only.
- Hold position: select a Player 2 unit and tick "Hold position" in the inspector. The AI never moves it, it attacks what comes into its reach and guards its tile. A red HOLD tag shows it. Only in VS AI matches.
- Mountain range: a big mountain, 2 by 2 tiles, in Scenery. Place it anywhere on land, like a ruin. Looks only: the tiles under it keep their own rules, so paint mountains under it.

## Files

- `index.html` is the builder, `guide.html` the guide, `guide/` its pictures. No build step.
- `tiles.png`, `units.png` and `unitsEnemy.png` are copies of the game's art (`Assets/Gamesprites/map/tiles.png` and the sheets in `Assets/Gamesprites/units/`). `./run.sh mapbuilder` in the main folder refreshes them.
- `fonts/` (Silkscreen, IBM Plex) and `vendor/` (JSZip) are third party, their licenses are next to them.
- `.github/workflows/pages.yml` in the main folder puts this folder online, with the maps of `Assets/MapData` as examples.
