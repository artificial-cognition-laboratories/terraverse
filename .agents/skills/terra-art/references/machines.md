# Parts and machines

A **part** is a thing made whole (a wheel, an engine, a seat, a frame); a **machine** is parts
joined. The reference is `registry/mods/vehicles/server/` (`looks.ts`, `parts.ts`, `main.ts`).

- **Axes differ from an item's picture:** x is ahead, y up, z to its right. Everything faces +x.
- **Draw a part round where it's joined:** a wheel's axle is its origin, along z. A joint's `at`
  defaults to the joined part's origin.
- **At most 64 sixteenths a side.** Bars thinner than r 0.8 break up.
- **`mass` is stated** (kg), and shared by what its cells are made of: a tube at this grain is a solid bar.
- **A wheel on a spring needs a hub:** frame –sprung→ hub –steered or driven→ wheel. A wheel is
  found by being round about a level axle: keep tread knobs small and even.
- **`at` is whole sixteenths**, and every part must be joined to the first, the root.
- **Form shades the cells by itself:** hollows darken, edges lighten, cells vary. Give a material 5 or 6
  colours with real steps between them, or none of it shows. `worn: "#8b8a86"` is bare metal on rubbed edges.
- Look at `.terra/art/<prefix>.<machine>.png` for the whole thing, large; the sheet has it small.
- `bun check:vehicle` (from apps/game) drives the buggy on a headless server: run it after changing its parts.
