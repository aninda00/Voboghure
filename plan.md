# Pothik project plan

**Title:** Pothik  
**Subtitle:** The Wandering Dot  
**Motto:** “The wanderer creates the way.”

## Game direction

Pothik is a terminal adventure about finding a way through a world of rooms and
mazes. Maps have visible walls and empty walkable paths. Hidden knowledge,
runes, and items can change the layout itself; exploration should reveal
routes rather than just fill empty space.

The inspiration is in broad gameplay ideas only. Pothik will use its own maps,
symbols, story, and visual identity.

## Research and design takeaways

- **Nokia's Bounce (2001):** a red ball navigates side-scrolling levels with
  simple directional controls. Borrow the immediacy and readability of
  controlling a small character; Pothik is a grid adventure, not a physics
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
  text symbol. Pothik currently uses ANSI background-filled cells.

References:

- [Bounce (video game series)](https://en.wikipedia.org/wiki/Bounce_(video_game))
- [Adventure (1980 video game)](https://en.wikipedia.org/wiki/Adventure_(1980_video_game))
- [Diamond Rush](https://en.wikipedia.org/wiki/Diamond_Rush)
- [OpenBSD Tetris screen renderer](https://github.com/openbsd/src/blob/master/games/tetris/screen.c)

## Roadmap

### 1. Terminal foundation — done

- C program, keyboard input, terminal resizing, and clean exit.
- Build and run with `make` and `./pothik`.

### 2. Authored maze world — in progress

- Build full 49-by-25 mazes from authored wall/path patterns, not enlarged
  copies of earlier small maps.
- Give each place a distinct route structure, loops, chambers, and side rooms.
- Walls are filled terminal cells; walkable paths are empty cells.
- The player is a solid Unicode circle.
- Movement collides with walls; only named portals open the boundary.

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
- Include a 49-by-25 root map, four neighbors, and one grandchild.
- Provide `/tree` to display all maps connected to the root.

### 5. Inventory and slash commands — initial version implemented

- Collect map items into a session inventory and view them with `/inventory`.
- Add `/help` and `/close` so the command views are discoverable and usable.
- Use `/rasengan north|east|south|west` to break one adjacent fragile wall.
- Give fragile walls a purpose: each seals an optional cache branch whose
  collectible cannot be reached by walking around the wall.
- Render `/tree` with L-shaped branches and direction labels like the Unix
  `tree` command.
- Keep slash commands extensible for future navigation and world abilities.
- Add future abilities only with clear world rules and readable map feedback.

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
- Add optional hidden code words and Easter eggs for players to discover; some
  may grant playful shortcuts such as passing through walls.
- Add hazards only when they deepen exploration rather than make movement
  frustrating.

### 9. Biomes, story, and polish — in progress

- Expand themed palettes and make each biome visually distinct.
- Add a lightweight journal or save file if discoveries need persistence.
- Balance the maps, improve feedback, and write final build/run instructions.
