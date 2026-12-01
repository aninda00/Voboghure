# Voboghure project plan

**Title:** Voboghure  
**Subtitle:** The Wandering Dot  
**Motto:** “The wanderer creates the way.”

## Game direction

Voboghure is a terminal adventure about a wanderer whose movement leaves a
persistent memory in the world. The traces strengthen as a path is walked
again, and curiosity can reveal optional rewards that are invisible until
discovered. Mazes, runes, and items support this idea rather than making the
game only about reaching an exit.

The inspiration is in broad gameplay ideas only. Voboghure will use its own maps,
symbols, story, and visual identity.

## Research and design takeaways

- **Nokia's Bounce (2001):** a red ball navigates side-scrolling levels with
  simple directional controls. Borrow the immediacy and readability of
  controlling a small character; Voboghure is a grid adventure, not a physics
  platformer.
- **Atari 2600 Adventure:** a multi-room world, item-based exploration, keys,
  and hidden secrets. Borrow the feeling that a small world can reward
  curiosity and connect its spaces.
- **Diamond Rush:** puzzle-oriented stages, collectible treasures, doors, and
  hazards that shape progression. Borrow optional side paths and meaningful
  item-gated routes.
- **OpenBSD Tetris:** its screen renderer draws filled cells with terminal
  standout attributes, falling back to `[]` when needed. This shows a terminal
  game can render solid-looking tiles rather than marking every wall with a
  text symbol. Voboghure currently uses ANSI background-filled cells.

References:

- [Bounce (video game series)](https://en.wikipedia.org/wiki/Bounce_(video_game))
- [Adventure (1980 video game)](https://en.wikipedia.org/wiki/Adventure_(1980_video_game))
- [Diamond Rush](https://en.wikipedia.org/wiki/Diamond_Rush)
- [OpenBSD Tetris screen renderer](https://github.com/openbsd/src/blob/master/games/tetris/screen.c)

## Roadmap

### 1. Terminal foundation — done

- C program, keyboard input, terminal resizing, and clean exit.
- Build and run with `make` and `./voboghure`.

### 2. Authored maze world — in progress

- Author larger maps with varied footprints, adding maze volume rather than
  stretching tiles.
- Keep passage density consistent between the original core and expanded
  districts; use connected maze corridors, loops, chambers, and side rooms
  instead of sparse open blocks.
- Give each map a varied footprint and place doorway openings asymmetrically;
  include reserved, inaccessible openings for future map attachments.
- Keep a player-following viewport smaller than the full map so exploration
  remains local even on large terminals.
- Walls are filled terminal cells; walkable paths are empty cells.
- The player is a solid Unicode circle.
- Movement collides with walls; only named portals open the boundary.
- Traveled corridors leave persistent, strengthening path traces.
- Optional hidden rewards are found through proximity, returning to a place,
  or following environmental clues.

### 3. Rune and changing layout — implemented on the root map

- Find a hidden rune in a side passage to learn the code word `ULTO`.
- Use `/ULTO` repeatedly to toggle interior walls and paths after finding it.
- Keep the outer boundary and portals intact and carve a route to every portal
  and uncollected item after each toggle.

### 4. Addressable map network — initial version implemented

- Load each map from its own `maps/<address>.map` file.
- Use hierarchical addresses such as `0`, `0.n`, and `0.n.e`.
- Connect boundary portals with reciprocal links and preserve cached state
  while traveling between maps.
- Include a larger root map, four neighbors, and one grandchild, with
  rectangular footprints of varying sizes.
- Provide `/tree` to display all maps connected to the root.
- Leave reserved door addresses in existing maps so future neighbors can be
  added by creating the destination map with a matching return doorway.

### 5. Inventory and slash commands — initial version implemented

- Collect map items into a persistent inventory and view them with
  `/inventory`.
- Persist the current map, player location, collected items, rune progress, and
  terrain changes, path memory, and discovered secrets between launches.
- Add `/help` and `/close` so the command views are discoverable and usable.
- Use `/rasengan north|east|south|west` to break one adjacent fragile wall.
- Give fragile walls a purpose: each seals an optional cache branch whose
  collectible cannot be reached by walking around the wall.
- Render `/tree` with L-shaped branches and direction labels like the Unix
  `tree` command.
- Keep slash commands extensible for future navigation and world abilities.
- Add `/wander` as a player-facing local random walk that stops on any input
  and never consults map layouts.
- Add future abilities only with clear world rules and readable map feedback.
- Explain `/ECHO` feedback clearly: follow the nearby clue backward, one tile
  per direction; completing it opens the hidden chamber north of the rune.

### 6. Windows and terminal portability — planned

- Keep support for common POSIX terminals.
- Add a Windows console backend so a Windows build can run from PowerShell and
  Windows Terminal.
- Detect Unicode/color capabilities and provide a readable ASCII/monochrome
  fallback where practical.
- Document platform-specific build steps and test each available platform.
- “Any terminal” cannot be guaranteed; target mainstream terminals and report
  unsupported capabilities clearly.

### 7. More authored maps and world travel — planned

- Design distinct rooms and mazes with recognizable layouts and pacing.
- Expand the map graph with meaningful landmarks and progression.
- Make boundary transitions predictable and maintain world/map addresses.

### 8. More knowledge, items, and secrets — in progress

- Implement four clue-led runes: `MIRROR` turns a maze around, `ECHO` opens a
  sealed chamber through a directional sequence, `TIDE` shifts marked terrain,
  and `WEIGH` opens a gate when its bell is placed on a scale.
- Make rune clues fair but subtle, rewarding observation and deduction with an
  earned "aha" moment rather than arbitrary guessing.
- Add optional treasure, hidden quotes, landmarks, and secret paths.
- Introduce a new rune about every three or four new maps, pacing new abilities
  alongside world expansion.
- Add optional hidden code words and Easter eggs for players to discover; some
  may grant playful shortcuts such as passing through walls.
- Add hazards only when they deepen exploration rather than make movement
  frustrating.

### 9. Biomes, story, and polish — in progress

- Expand themed palettes and make each biome visually distinct.
- Let players zoom in on nearby spaces without changing movement scale or
  revealing unexplored terrain.
- Balance the maps, improve feedback, and write final build/run instructions.
