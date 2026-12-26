# Neon Boulevard

![Twenty views of the city: streets, apartments, shops, club, metro and tower](docs/screenshots.jpg)

A first-person shooter in the spirit of the mid-90s classics, in full 3D. Summer 1996, one American city block in the middle of the night, and the new landlord is not from around here.

Written in C++17 with SDL3 and OpenGL 4.1. The code generates every model, sound, sign and the music at start-up. Walls, floors, streets, wood, cloth and leather also use 26 photo-scanned surfaces from [Poly Haven](textures/SOURCES.md), which are free for any use; without the `textures` folder the game paints those itself. Only the lettering uses fonts that come with the system: those of macOS, or the closest free ones on Linux.

## Build and run

Needs CMake, a C++17 compiler and SDL3 (`brew install cmake sdl3`). Made for macOS on Apple silicon. The code also builds on Linux, where it has only been run without a window (see below).

```bash
cmake -S . -B build && cmake --build build -j8
```

```bash
./build/neon-boulevard
```

The first start takes a minute or so because it computes the city's lighting and draws the cars and posters. Later starts reuse the saved results and take roughly 10 to 20 seconds, most of it for sculpting the people and creatures.

Every surface has 1024 pixels for four metres. That takes about 6 GB of memory while playing. Machines with less than 16 GB get 512, which takes about 3 GB; `NB_TILE=512` in front of the command forces that anywhere.

It is a dark game. Press **F** for the torch, or turn up **Brightness** in the options.

### Without a window

For test machines with a graphics card but no screen (Linux, EGL, FreeType and Fontconfig). It needs the SDL3 header files but not the library, and takes the same arguments, such as `--demo 12` or `--cams`.

```bash
cmake -S . -B build -DHEADLESS=ON -DSDL3_HEADERS=/path/that/holds/SDL3 && cmake --build build -j8
```

## The block

You start on an apartment roof. Get the blue card from the cinema's projection booth, the red card from the metro control room, then ride the tower lift to the roof and evict The Landlord.

You can walk into the apartments, video store, diner, cinema, arcade, mini-mart and gas station, nightclub, metro station, and the tower's lobby and office floor. There are six secrets. The nightclub has dancers, a DJ, a bartender and bouncers, and four shops have someone behind the counter. They are unarmed and can't be hurt. When shots fall they crouch with their hands over their heads, and get up again once it is quiet.

## Graphics

- Light from about 450 lamps, the moon and the sky is traced with two bounces at the first start, then stored with its direction, so bricks, tiles and skin catch it on the correct side.
- Surfaces have relief, roughness, dirt and water stains. Wet asphalt and polished floors mirror the scene.
- Tiles, plaster, paint and wallpaper are drawn to about two millimetres: thin stained grout, sand in the plaster, brush marks, paper seams.
- It rains. Drops fall past the lamps, ring the puddles and run down the windows; roofs, awnings and rooms stay dry.
- Street lamps, the torch, muzzle flashes and explosions throw real shadows with soft edges. Shadows of things that stand still are kept between frames.
- Bricks, shelves, tiles and brushed steel have real depth close up, with a second layer of fine grain on top.
- Contact shadows, haze around lamps, eye adaptation, bloom, colour grading and film grain are added per frame.
- With RENDER SCALE on AUTO the 3D picture gets a little smaller when frames come late and grows back when there is time to spare, to hold 60 frames a second. Text stays sharp.
- Creatures, hands and cars are sculpted from blended solids, with cloth folds, seams and dirt. Hair, eyebrows and the spider's bristles are real strands, drawn near the eye only. Folds sit where cloth really bunches: at the crotch, behind the knees, in the elbows and on top of the boots. Each body has five levels of detail, picked by how large it looks. Anything hidden behind walls is skipped, and so are small parts too far away to see.
- Enemies on foot lock each foot to the ground and step to where the body is going, so nothing slides. They take a firing stance with bent knees, lean into turns, recoil when firing and are thrown off aim by hits. The soldiers, the sergeants and the Landlord fall as jointed bodies: which way depends on where the shot landed, and they come to rest on stairs, kerbs and furniture. Their guns drop separately.
- Furniture, crockery, pans, taps and bathroom fittings are rounded shapes with smooth shading, not boxes. The arcade cabinets have sticks, buttons and side art, the coolers and snack machines hold real packs, the projection room has 35 mm projectors with reels and platters, the stairs have turned posts and balusters, and the back rooms have stocked shelves, lockers and a safe.
- The weapons and the gloved hands that hold them are sculpted the same way, with wear along the edges only. Explosions, sparks, dust, splinters and plasma bolts are lit and animated per frame.
- The plain rooms are furnished too: the apartment house has an old hotel lobby with letter boxes and a key rack, the stairwell has bicycles, windows and broken plaster, the metro control room has a lit track board, and the office has blinds, cabinets and a waiting corner.
- The cinema shows a film of its own, and the fountain on the plaza runs, with lamps under the water.
- Edges are smoothed after bright spots are toned down, so neon and lamps have clean outlines.
- Signs use real typefaces, and neon has the colours of real tubes. The posters are small ray-traced scenes.

## Controls

| Key | Action |
| --- | --- |
| Mouse / left button | Look / fire |
| W A S D | Move |
| Shift | Walk |
| Space / Ctrl or C | Jump / crouch |
| E | Use doors, lifts, toilets, phones, machines |
| Q | Boot |
| 1-7 or wheel | Weapons |
| Right button | Set off pipe bombs |
| R | Reload |
| F | Torch |
| J | Jetpack, once found |
| Tab | Map and objective |
| M | Music on or off |
| F2 | 1996 mode: chunky pixels and few colours |
| F5 / F9 | Save / load |
| F11 or Alt+Enter | Full screen |
| Esc | Pause |

Saves and checkpoints live in memory: they are gone when you quit.

## Test modes

```bash
./build/neon-boulevard --check
```

Lists anything in the city that cannot be walked to (secrets are expected here), enemies stuck in walls, and broken sounds.

```bash
./build/neon-boulevard --bot 900 --skill 1 --seed 4
```

A scripted player tries to finish the level without opening a window. `--demo 60` shows the same player in the real window.

```bash
./build/neon-boulevard --scene bench --size 2560x1440
```

Measures drawing time in five views. `--scene pose`, `people`, `guns` and `fx` render creatures, townspeople, weapons and effects on their own, for checking them close up. `NB_CLOCK=19` in front of a `--cams` command sets the game's clock, which picks the scene of the cinema film. `--help` lists the other options. Fights and looks draw from separate random numbers: `NB_LOOK=2` in front of a `--bot` command changes only the looks, and the result must stay the same.

## Source

| File | What it holds |
| --- | --- |
| `src/city.cpp` | The whole block: streets, buildings, furniture, pickups, enemy positions |
| `src/world.*`, `src/bake.cpp` | Geometry, collision, navigation, light baking |
| `src/render.*`, `src/shaders.h` | OpenGL renderer and its shaders |
| `src/surfaces.cpp`, `src/textures.*`, `src/img.h` | Generated materials |
| `src/scans.*`, `textures/` | Photo-scanned surfaces and the JPG reader |
| `src/packs.cpp` | Labels of the goods in the shops |
| `src/signs.cpp`, `src/type.*`, `src/photo.h` | Signs, lettering, and the pictures on posters |
| `src/sculpt.*`, `src/bodies.*`, `src/creatures.cpp` | Sculpting tool, skeletons, enemies and hands |
| `src/arms.cpp` | The weapons in the player's hands |
| `src/people.*` | Townspeople: faces, hair, clothes, dancing and ducking |
| `src/cars.*` | Car shapes and their markings |
| `src/models.*`, `src/audio.*` | Props and pickups; sounds and music |
| `src/motion.*` | Footsteps, recoil, flinching and falling bodies |
| `src/game.*`, `src/ai.cpp` | Player, weapons, enemies, doors, lift, checkpoints |
| `src/view.cpp`, `src/hud.cpp`, `src/main.cpp` | Scene drawing, HUD and map, menus and main loop |
| `src/bot.*` | The scripted test player |

## Licence

The code is under the [MIT licence](LICENSE). The photo-scanned surfaces in `textures/` come from Poly Haven and are [CC0](textures/SOURCES.md).
