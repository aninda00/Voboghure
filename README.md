# Voboghure: The Wandering Dot

Voboghure is a terminal adventure about a dot whose wandering leaves a mark.
Explore a connected world, watch its memory trace your routes, and find rewards
that only curiosity can uncover. Runes and shifting mazes are part of the world,
but the path you make is the game's central mechanic.

## Build and run

```sh
make
./voboghure
```

Run the focused regression tests with `make test`.

Currently requires a POSIX UTF-8 terminal (Linux/macOS) with ANSI color support.
Maps have varied rectangular footprints from 89×49 to 119×59 cells, with
consistent passage density, maze districts, rooms, and loops. Normal play shows
a terminal-sized view that follows the player; a terminal of at least 56
columns by 24 rows is recommended. Windows PowerShell support is planned but
not implemented yet.

## Controls

- Arrow keys or `W`/`A`/`S`/`D`: move
- `+`/`-`: zoom in/out; `0`: reset zoom
- `/wander` then Enter: begin a local random walk; any key takes control back
- `/inventory` then Enter: view collected items
- `/tree` then Enter: view connected maps in a branching tree
- `/help` then Enter: list commands
- `/close` or `Esc`: close a command view
- `/rasengan north|east|south|west` then Enter: break an adjacent fragile wall
- `/ULTO` then Enter: speak the rune-word after finding the rune
- `/MIRROR` then Enter: turn a discovered mirror maze around
- `/ECHO` then Enter: begin the trial; follow the nearby clue's directions
  backward, one tile per step, to open a hidden chamber
- `/TIDE` then Enter: shift the discovered Tide rune's marked terrain
- `/WEIGH place` then Enter: put the carried bell on the marked scale
- `Q` or `Ctrl+C`: quit

Fragile walls are amber and breakable; ordinary walls are solid. Each fragile
wall seals an optional side passage with a hidden collectible, so breaking it
is the only way to reach that cache. Rasengan opens one adjacent fragile wall
per use.

The root map (`0`) connects to four neighbors by their boundary openings.
Each map has a stable address, such as `0.n` or `0.n.e`, and a separate
`maps/<address>.map` file. Maps are cached during play so collected items and
layout changes remain when revisiting. The inventory, path traces, hidden
discoveries, and map progress persist between sessions. Voboghure automatically
saves the current location, visited maps, items, runes, and changing terrain
to `voboghure.sav` after input and resumes that state on the next launch. Existing
saves are migrated automatically. Remove that file to begin a fresh game.
`/tree` loads and displays every map reachable from the root using L-shaped
branches and direction labels. Walls render as filled theme-colored blocks,
not `#` characters. After finding the rune, `/ULTO` can be used repeatedly to
toggle the root map's layout; each layout keeps every portal and uncollected
item reachable.

Voboghure's central mechanic is path-memory: traveled corridors leave a subtle
trace that strengthens as the dot returns. Optional hidden rewards are not
drawn on the map; they are discovered by approaching them, following clues, or
returning to the same place. `/wander` is an ordinary, interruptible
map-blind random walk, not an exploration shortcut. Use `+` to zoom in up to
3x, `-` to zoom out, and `0` to reset the view; movement and collision remain
at the same one-tile scale.

Each map has irregularly placed doorway openings, including reserved openings
for future maps. A reserved door with no destination is drawn closed and cannot
be entered. To attach a new map, add its map file at the reserved address with
a matching return doorway; the existing map does not need to be edited.
The Glass Dunes reveal `/MIRROR`; the Violet Archive clue explains `/ECHO`;
the Green Canopy marks `/TIDE` stones; and the Ember Below bell belongs on its
marked scale. A placed scale item is no longer counted in inventory.
The Echo sequence opens a sealed chamber containing an extra collectible.

The slash command handler is designed to grow with the game. Additional
abilities can use commands and new map elements without changing the map
network.

Map files start with `VOBOGHURE_MAP 1`, followed by address, title, theme, size,
spawn, optional rune coordinates and `rune_type`, gates, portal links, items,
hidden rewards such as `secret x y touch|near|revisit visits glyph description`,
and optional rune metadata (`tide_tile`,
`echo_sequence`, `echo_route`, `scale`, and `weigh_item`), then `tiles` and rows
of `#` solid walls, `w` fragile walls, and `.` paths. Current map sizes vary
from 89×49 to 119×59. A portal whose target file is absent is a reserved,
inaccessible doorway; present targets must have reciprocal links on the
destination map.

## Terminal art

Walls are filled ANSI color cells, traveled paths show a faint `·`, and the
player is the Unicode black circle `●`. Fragile walls use an amber fill; the
hidden rune is `ᚱ`. Map themes use different boundary and interior colors.
Movement updates only changed cells; full redraws are reserved for map
transitions, zoom changes, and terminal resizing.

See [`plan.md`](plan.md) for the design direction, inspirations, and roadmap.
