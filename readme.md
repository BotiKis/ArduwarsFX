# Arduwars FX

<p align="center"><img src="Assets/ReadmeAssets/header.png" width="830" alt="Arduwars FX, tactical strategy operations. Commander Mira rides a leaping tank between soldiers and fighter planes. Only for FX, Mini, FX-C."></p>

**Arduwars FX** is a turn-based strategy game for the [Arduboy FX and FX Mini](https://arduboy.com/), and the sequel to [Arduwars](https://github.com/BotiKis/Arduwars). Raise an army, hold the cities and take the enemy headquarters. Play the story, fight the computer, or share one Arduboy with a friend.

**Download:** [Arduwars FX 1.0](https://github.com/BotiKis/ArduwarsFX/releases) for the Arduboy FX and the Arduboy FX Mini. How to install it: [Put it on your Arduboy](#put-it-on-your-arduboy).

<p align="center"><img src="Assets/ReadmeAssets/report-1.png" width="672" alt="Report 01, the war, 40 years ago: A great war burns the continent. It ends with a treaty between four countries. It buys 40 years of peace."></p>

## Features

* A story campaign of 15 missions on a world map, with characters, scenes and different goals
* Play against the computer (VS AI) or against a friend on one Arduboy (VS PLAYER), on 20 maps in four categories
* 19 units on land, in the air and at sea
* A computer player that buys the units that hurt your army most (with some surprises), uses Bulwarks to capture and dig in, ferries soldiers with Airlifts and Landers, and finishes a capture before it fights
* Isometric maps with hills, mountains, rivers and fog of war
* Four shades of gray on a black and white screen, with music
* Your match is saved at the start of every turn
* A [Map Builder](MapBuilder/README.md) that runs in your browser, to draw your own maps and build them into the game

<p align="center"><img src="Assets/ReadmeAssets/report-2.png" width="672" alt="Report 02, the fog, 10 years ago: A gray fog rises in the far north. It never leaves. Boats that sail in come out fast. What hides there?"></p>

## Controls

| Button | On the map | In menus |
|---|---|---|
| **D-pad** | Move the map. The cursor stays in the middle. | Choose a line |
| **B** | Select a unit, move it, open a shop or the command box | Confirm |
| **A** | Hold it to move faster | Go back |

* **Changed your mind about a unit?** Press B on its own tile, then choose RETURN.
* **Attacking:** the D-pad picks the target, B fires, A goes back.
* **Map list:** VS AI and VS PLAYER each open a map list. The maps come in categories. The heading of the current category stays at the top while its maps scroll by, and a scroll bar on the right shows where you are. UP and DOWN skip the headings.
* **Story map:** the D-pad scrolls (faster with A held), B opens the mission box.
* **Story scenes:** B shows the next box, A skips the scene.
* **Credits:** UP and DOWN scroll the card, A goes back.
* **Start the story over:** hold LEFT and A on the title screen for 10 seconds.

<p align="center"><img src="Assets/ReadmeAssets/report-3.png" width="672" alt="Report 03, Kavosk, last winter: Chancellor Vree orders new tanks. Kavosk asks why. Her answer: the numbers are very clear."></p>

## How a turn works

<p align="center"><img src="Assets/ReadmeAssets/move.gif" width="528" alt="A tank is selected, its move range lights up, an arrow shows the way and the tank drives there"></p>

1. Select one of your units with B. The tiles it can reach light up.
2. Move the cursor. An arrow shows the way. Press B to move.
3. Give an order:
   * **ATTACK** when an enemy is in range.
   * **CAPTURE** with infantry or a Bulwark on a building that is not yours.
   * **FORTIFY** when a land unit stayed where it was. It digs in for more defense.
   * **LOAD** and **UNLOAD** to carry units. The Assist and the Airlift take 1 foot unit (infantry or Bulwark), the Lander takes 2 foot units or vehicles over water.
   * **MOVE** or **SKIP TURN** to end the unit's turn.
4. When you are done, press B on an empty tile and choose **END TURN**.

<p align="center"><img src="Assets/ReadmeAssets/battle.gif" width="528" alt="The battle scene: both sides fire at each other and lose health"></p>

* **Fights:** a hurt unit hits weaker. Cover from hills, forests, mountains and buildings helps. Close range units strike back.
* **Money:** every city you own pays you at the start of your turn. Spend it at your workshop, airport or shipyard.
* **Healing:** units rest on your own buildings. Planes need an airport, ships a shipyard.
* **Fog:** you only see what your units and buildings see. Walk into a hidden enemy and it is an ambush.

<p align="center"><img src="Assets/ReadmeAssets/report-4.png" width="672" alt="Report 04, Varenza, last spring. Nil: We are neutral. Noll: And busy. Our shipyards work day and night. Every buyer is a friend of ours."></p>

## How to win

Take the enemy headquarters, or destroy every enemy unit. Story missions and your own maps can add a goal for player 1: hold out for some days, capture one building, or bring someone safely to a place.

The [manual](Manual/ArduwarsFX-Manual.pdf) explains every rule.

<p align="center"><img src="Assets/ReadmeAssets/report-5.png" width="672" alt="Report 05, Aldren, last week: Commander Mira counts her army: a few tanks, some good sailors and one loud radio operator. That will do."></p>

## Units

Your army stands on the left, the enemy on the right.

<table>
<tr>
<td align="center" valign="top" width="25%"><img src="Assets/ReadmeAssets/units/soldier.gif" width="192" alt="Soldier"><br><b>SOLDIER</b><br>Cheap infantry. Takes buildings.</td>
<td align="center" valign="top" width="25%"><img src="Assets/ReadmeAssets/units/mech.gif" width="192" alt="Mech"><br><b>MECH</b><br>Infantry with a much harder punch.</td>
<td align="center" valign="top" width="25%"><img src="Assets/ReadmeAssets/units/bulwark.gif" width="192" alt="Bulwark"><br><b>BULWARK</b><br>A slow foot unit with defense 6. Hits land and sea, takes buildings and digs in.</td>
<td align="center" valign="top" width="25%"><img src="Assets/ReadmeAssets/units/specops.gif" width="192" alt="SpecOps"><br><b>SPECOPS</b><br>Elite infantry. Fast and deadly.</td>
</tr>
<tr>
<td align="center" valign="top" width="25%"><img src="Assets/ReadmeAssets/units/scout.gif" width="192" alt="Scout"><br><b>SCOUT</b><br>A quick car that sees far.</td>
<td align="center" valign="top" width="25%"><img src="Assets/ReadmeAssets/units/assist.gif" width="192" alt="Assist"><br><b>ASSIST</b><br>Carries 1 foot unit and heals its neighbors.</td>
<td align="center" valign="top" width="25%"><img src="Assets/ReadmeAssets/units/tank.gif" width="192" alt="Tank"><br><b>TANK</b><br>The backbone of a land army.</td>
<td align="center" valign="top" width="25%"><img src="Assets/ReadmeAssets/units/bigtank.gif" width="192" alt="BigTank"><br><b>BIGTANK</b><br>Heavy armor and a very big gun.</td>
</tr>
<tr>
<td align="center" valign="top" width="25%"><img src="Assets/ReadmeAssets/units/artillery.gif" width="192" alt="Artillery"><br><b>ARTILLERY</b><br>Shells land units and ships from afar.</td>
<td align="center" valign="top" width="25%"><img src="Assets/ReadmeAssets/units/rocket.gif" width="192" alt="Rocket"><br><b>ROCKET</b><br>Long range against planes and ships.</td>
<td align="center" valign="top" width="25%"><img src="Assets/ReadmeAssets/units/missiles.gif" width="192" alt="Missiles"><br><b>MISSILES</b><br>Long range against everything: land, air and sea.</td>
<td align="center" valign="top" width="25%"><img src="Assets/ReadmeAssets/units/heli.gif" width="192" alt="Heli"><br><b>HELI</b><br>Flies and can hit everything.</td>
</tr>
<tr>
<td align="center" valign="top" width="25%"><img src="Assets/ReadmeAssets/units/fighter.gif" width="192" alt="Fighter"><br><b>FIGHTER</b><br>Rules the sky. Only fights aircraft.</td>
<td align="center" valign="top" width="25%"><img src="Assets/ReadmeAssets/units/bomber.gif" width="192" alt="Bomber"><br><b>BOMBER</b><br>The hardest blow from above.</td>
<td align="center" valign="top" width="25%"><img src="Assets/ReadmeAssets/units/airlift.gif" width="192" alt="Airlift"><br><b>AIRLIFT</b><br>Flies 1 foot unit anywhere. No weapons.</td>
<td align="center" valign="top" width="25%"><img src="Assets/ReadmeAssets/units/cruiser.gif" width="192" alt="Cruiser"><br><b>CRUISER</b><br>Guards the sea against ships and planes.</td>
</tr>
<tr>
<td align="center" valign="top" width="25%"><img src="Assets/ReadmeAssets/units/battleship.gif" width="192" alt="Battleship"><br><b>BATTLESHIP</b><br>Huge guns that reach far.</td>
<td align="center" valign="top" width="25%"><img src="Assets/ReadmeAssets/units/lander.gif" width="192" alt="Lander"><br><b>LANDER</b><br>Carries 2 foot units or vehicles over water.</td>
<td align="center" valign="top" width="25%"><img src="Assets/ReadmeAssets/units/gunboat.gif" width="192" alt="Gunboat"><br><b>GUNBOAT</b><br>A small boat that hits ships only.</td>
</tr>
</table>

Artillery, Rocket, Missiles and Battleship can not move and attack in the same turn.

<p align="center"><img src="Assets/ReadmeAssets/report-6.png" width="672" alt="Report 06, Aldren, last night. Pip, radio log: The treaty ends at midnight. All quiet. Wait. Engines? In our valley? Commander! Wake up!"></p>

## Put it on your Arduboy

Arduwars FX runs on the **Arduboy FX** and the **Arduboy FX Mini**. Each needs its own file. The **Arduboy FX-C** has a third file with screen settings for its newer display. The gray picture on the FX-C is not tested on a real device yet.

1. Download the file for your device from the [releases page](https://github.com/BotiKis/ArduwarsFX/releases): `ArduwarsFX-1.0.1-FX.arduboy` for the FX, `ArduwarsFX-1.0.1-FXMini.arduboy` for the FX Mini, `ArduwarsFX-1.0.1-FXC.arduboy` for the FX-C.
2. Open the [Arduboy Web Flasher](https://bateske.github.io/ArduboyWebFlasher/) in Chrome or Edge.
3. Plug in the Arduboy with a USB data cable and turn it on. Stay in the menu.
4. Choose FILE SELECT and pick the file. Press UPLOAD and pick the Arduboy.

A new upload clears your save. The game leaves out USB support to make room. So before another upload: switch the Arduboy off, hold **DOWN** and switch it on.

## Add your own maps

Make a map in the [Map Builder](https://botikis.github.io/ArduwarsFX/) and download the `.tmx` file. Copy it into `Assets/MapData` and build the game with `./run.sh build`. Upload the new `.arduboy` file to your Arduboy like above. Your map shows in the VS AI or VS PLAYER list.

Every step, for Mac and Windows: [Add your own map](MapBuilder/ADD-YOUR-MAP.md).

## Build it yourself

* [Build it in the Arduino IDE](ArduinoIDE/README.md)
* Or run `./run.sh setup` once, then `./run.sh`. This needs [arduino-cli](https://arduino.github.io/arduino-cli/) and Python 3 with Pillow, and opens the game in the [Ardens](https://github.com/tiberiusbrown/Ardens) emulator.
* [How the code works](CODE.md)
* [Map Builder](MapBuilder/README.md)

## Credits

* **Boti Kis**: director, designer, lead developer
* **Pharap** and **bitb4nger**: code of the first Arduwars, which this game grew from
* **Peter Brown (tiberiusbrown)**: the ArduboyG grayscale library, SpritesU and the Ardens emulator
* **MrBlinky**: the Arduboy FX libraries and tools
* Big thanks to **Advance Wars By Web**, **Bateske** and the **Arduboy team**

### Mapmakers

These maps are rebuilt from [Advance Wars By Web](https://awbw.amarriner.com/) with their creators' permission.

| In the game | Original map | Creator |
|---|---|---|
| AIR BLOCK | [Airplane Blockades](https://awbw.amarriner.com/prevmaps.php?maps_id=50278) | tst5383 |
| ALEA EST | [Alea Iacta Est](https://awbw.amarriner.com/prevmaps.php?maps_id=61764) | Bamboozle |
| CAUSTIC | [Caustic Finale](https://awbw.amarriner.com/prevmaps.php?maps_id=36927) | Hellraider |
| CONTACT | [Contact](https://awbw.amarriner.com/prevmaps.php?maps_id=37675) | SmackCakes2 |
| MIND TRAP | [Mind Trap](https://awbw.amarriner.com/prevmaps.php?maps_id=10419) | SmackCakes |
| NATURE | [Force of Nature](https://awbw.amarriner.com/prevmaps.php?maps_id=58876) | mori8 |
| NORMANDIE | [1vs1 Normandie](https://awbw.amarriner.com/prevmaps.php?maps_id=67073) | wyj_0081 |

### Generative AI

Arduwars FX uses generative AI. This is where.

* **Unit art:** the units on the map and in the battle scene. Tools: Nano Banana (Google's Gemini image model), Sprite Fusion and Retro Diffusion.
* **Character art:** the story portraits, the end picture and the color pictures in this readme and in the manual, the cover included. Tool: Nano Banana.
* **Sprites and other pictures:** most other sprites (flags, badge, sandbags, some buildings, map decoration) come from Sprite Fusion and Retro Diffusion. The world map, the battle backgrounds and the art of the start screen come from Nano Banana.
* **Videos:** the teaser and the trailer. Nano Banana made the key pictures and Gemini Omni Flash made the clips from them. One tall shot of the trailer was extended with an outpaint tool on Hugging Face.
* **Code:** written with Claude, an AI assistant from Anthropic, in Claude Code. Commits made this way carry a Co-Authored-By line.
* **Music:** all of it, composed with Claude as note lists. The game's own sound code plays them.
* **Texts (story, manual, readme):** written by Boti Kis, polished with Claude.

Boti drew the terrain tile base and some sprites by hand, for example the Lab, the Workshop, the shipyard and the mountains. Many of the AI pictures were edited and finished by hand and by script.

### Third-party credits

* **ArduboyG** and **SpritesU** by Peter Brown, MIT license. The license text is in `ArduwarsFX/ArduboyG-LICENSE.txt`.
* **Arduboy2** (Chris J. Martinez, Kevin Bates, Josh Goebel, Scott Allen, Ross O. Shoger) and **ArduboyFX** (MrBlinky) come with MrBlinky's Arduboy board package. They are not part of this repository.
* `tools/fxdata-build.py` is MrBlinky's Arduboy-Python-Utilities, version 1.15, CC0.
* The muzzle flash and impact effects of the battle scene are ported from the open pixel art effects library of [Sprite Fusion](https://www.spritefusion.com/) (MIT, by Hugo Duprez).
* The Arduboy logo on the header picture is the official Arduboy logo. The donate button shows the PayPal logo.

## License

The code is under the [BSD 3-Clause License](LICENSE). The maps in the Mapmakers table are rebuilt from other creators' maps. The license does not cover them: ask their creators.

The Arduwars art is for Arduwars FX maps and fan projects. Do not offer it as an asset pack of its own. Do not use it to train AI models.

## Do you like Arduwars FX?

Arduwars FX is free and should never be monetized.
Anyhow I would appreciate any little donation if you think this game was worth playing.

[![Donate with PayPal](Assets/ReadmeAssets/donate.gif)](https://paypal.me/BotiKis)

## Gameplay & Screenshots

<p align="center"><img src="Assets/ReadmeAssets/title.gif" width="528" alt="The moving title screen of Arduwars FX"></p>

<p align="center"><img src="Assets/ReadmeAssets/screens.png" width="830" alt="Eight game screens: 1 the menu, 2 the map list with categories, 3 a story scene, 4 the story map, 5 a battle map, 6 the orders of a unit, 7 the workshop, 8 the battle scene"></p>
