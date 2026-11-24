# Pothik: The Wandering Dot

Pothik is a terminal adventure prototype about a wandering dot exploring a
connected world of maze-like maps. Cross a marked opening on a map boundary to
travel to its linked map. The root map also hides a rune that can turn its
walls into paths and paths into walls.

## Build and run

```sh
make
./pothik
```

Currently requires a POSIX UTF-8 terminal (Linux/macOS) with ANSI color support.
Maps are 49 by 25 cells, built as full mazes rather than enlarged copies of the
old layouts. A terminal of at least 56 columns by 34 rows is recommended.
Windows PowerShell support is planned but not implemented yet.

## Controls

- Arrow keys or `W`/`A`/`S`/`D`: move
- `/inventory` then Enter: view collected items
- `/tree` then Enter: view connected maps in a branching tree
- `/help` then Enter: list commands
- `/close` or `Esc`: close a command view
- `/rasengan north|east|south|west` then Enter: break an adjacent fragile wall
- `/ULTO` then Enter: speak the rune-word after finding the rune
- `/MIRROR` then Enter: turn a discovered mirror maze around
- `/ECHO` then Enter: begin the discovered Echo rune's directional trial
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
layout changes remain when revisiting. The item inventory lasts for the
current play session. `/tree` loads and displays every map reachable from the
root using L-shaped branches and direction labels. After finding the rune,
`/ULTO` can be used repeatedly to toggle the root map's layout; each layout
keeps every portal and uncollected item reachable.
The Glass Dunes reveal `/MIRROR`; the Violet Archive clue explains `/ECHO`;
the Green Canopy marks `/TIDE` stones; and the Ember Below bell belongs on its
marked scale. A placed scale item is no longer counted in inventory.
The Echo sequence opens a sealed chamber containing an extra collectible.

The slash command handler is designed to grow with the game. Additional
abilities can use commands and new map elements without changing the map
network.

Map files start with `POTHIK_MAP 1`, followed by address, title, theme, size,
spawn, optional rune coordinates and `rune_type`, gates, portal links, items,
and optional rune metadata (`tide_tile`, `echo_sequence`, `echo_route`, `scale`,
and `weigh_item`), then `tiles` and rows of `#` solid walls, `w` fragile walls,
and `.` paths. Current map files are 49 by 25. Portal links must have
reciprocal links on the destination map.

## Terminal art

Walls are filled ANSI color cells, corridors are empty terminal cells, and the
player is the Unicode black circle `●`. Fragile walls use an amber fill; the
hidden rune is `ᚱ`. Map themes use different boundary and interior colors.
Movement updates only changed cells; full redraws are reserved for map
transitions and terminal resizing.

See [`plan.md`](plan.md) for the design direction, inspirations, and roadmap.
