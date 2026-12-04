# Arduwars FX Map Builder

Paint maps for Arduwars FX in the browser. Open `index.html` from a web server (GitHub Pages, or `python3 -m http.server` in this folder). It loads nothing from other sites and works offline.

- Maps are saved in your browser (File, Save). They stay on this computer.
- File, Download map file gives a `.tmx` (Tiled format). File, Open a map file loads one.
- Put the `.tmx` into the game's `Assets/Maps` (or `Assets/Maps/Story`) and build the game.
- Scenery (barn, ruins, buoy) is placed anywhere, not on the tile grid. Click to place, drag to fine tune, the Move tool drags a piece, arrow keys nudge a pixel, Snap (or Shift) snaps to a tile, right-click removes.
- Grass, Tall grass and Trees are brushes: drag to scatter pieces, hold Option to take them away. Looks only.
- Dirt road: painted by tiles like the road, joins itself and the road. Looks only, no bridges.
- Cracked earth, Paving stones, Marsh and Ploughed soil (furrow direction in the inspector): painted by tiles ("Size" in the inspector paints a round patch), the edges fade by themselves. "Placement: Free" (or Shift) puts a patch right under the pointer, off the tiles. Looks only, on plains, grass and fields, and on flat roads when "Keep off roads" is unticked. Ploughed soil replaces the old field pieces, maps that have them still show them.
- Escort missions: set the win condition in the map settings, select one tile with Tile select and tick Goal tile. Any scenery can stand on it, the game shows only the picture.
- Custom Scenery: add your own picture with + (any size, see-through around it). It turns into 4 grays and is kept inside the map file. Place it anywhere, also on the black around the map. Flat ground never covers it. Forests, hills, mountains, bridges, buildings and scenery in front of it do. "Paint on top" draws it over all ground, buildings and scenery, units stay above it. A file with the same name replaces the picture. Rename it in the inspector, delete it there or with the X on its button (its placed copies go too). Looks only.
- `tiles.png`, `units.png` and `unitsEnemy.png` are copies of the game's art (`Assets/Maps/tiles.png`, `Assets/Sprites/unitsAldren_24x24.png` and `unitsEnemy_24x24.png`).
