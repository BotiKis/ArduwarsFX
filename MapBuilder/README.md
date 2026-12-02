# Arduwars FX Map Builder

Paint maps for Arduwars FX in the browser. Open `index.html` from a web server (GitHub Pages, or `python3 -m http.server` in this folder). It loads nothing from other sites and works offline.

- Maps are saved in your browser (File, Save). They stay on this computer.
- File, Download map file gives a `.tmx` (Tiled format). File, Open a map file loads one.
- Put the `.tmx` into the game's `Assets/Maps` (or `Assets/Maps/Story`) and build the game.
- Scenery (barn, ruins, buoy) is placed anywhere, not on the tile grid. Click to place, drag to fine tune, the Move tool drags a piece, arrow keys nudge a pixel, Snap (or Shift) snaps to a tile, right-click removes.
- Dirt road: painted by tiles like the road, joins itself and the road. Looks only, no bridges.
- `tiles.png` and `units.png` are copies of the game's art (`Assets/Maps/tiles.png`, `Assets/Sprites/units_24x24.png`).
