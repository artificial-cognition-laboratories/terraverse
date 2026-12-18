# Sprint 187: Mod views

Terraverse is meant to carry a wide spread of high-quality games: survival, Holdout, Hunger Games,
stealth, an action RPG in the Path of Exile mould. Every one needs its own UI: a shop, a scoreboard, a
skill tree, a round banner, a game-over screen. A fixed set of primitives we write will always lag
what game makers need. So a mod ships its own UI, as Vue, sandboxed in the page. The engine supplies
what HTML can't do, and *terra components* are the rich defaults, built up over time.

The look that carries across games is the voxel world, not the menus. `@terraverse/view` is the
easiest place to start and looks native for free; nothing forces it.

Holdout is the first customer: its HUD, round banner, death and game-over screens move onto views.

## Decisions

The design is already written, docs-first: `apps/site/content/docs/mods/client.md` and
`structure/client.md`. `player.ui.hud`, `player.ui.open` and `player.ui.toast` already run for the
game's own `ui:` pieces (`ui:counter`, `ui:summary`, ...). This sprint makes a mod's own `.vue` pieces
work through the same calls. Where this plan and those pages differ, they're changed together.

- **A mod's pieces live in `view/`** (the docs said `client/`; `client/` stays for a client half's
  code, later). `view/<name>.vue` is a panel, `view/hud/<name>.vue` a HUD piece, each named
  `<prefix>:<name>`. Vue SFCs, `<script setup lang="ts">`.
- **Props in, events out.** A piece's `defineProps` are what the server sends; its `defineEmits` are
  what it asks for. `player.ui.open("horde:shop", props)` returns a panel with `update` and `on`;
  `player.ui.hud("horde:points", props, { at: "top-left" })`, `null` to take it away. Both checked
  against the `.vue` declarations as they cross. No optimistic state.
- **Built by `terra prepare`** with Bun's bundler and Vue's SFC compiler (not Vite: the same
  bundler as the server half, and it runs inside the compiled `terra`). One bundle a mod,
  `.terra/build/<prefix>/view.js` (+ `view.css`), hashed in the manifest.
- **Vue and the kit are the game's, not the mod's.** `vue` and `@terraverse/view` are external in a
  mod's bundle and served once by the game (`view.js` runtime). The kit's components (`Panel`,
  `Meter`, `Row`, `Button`, ...) are there in every `.vue` file without an import. So no 40 KB of Vue
  a mod, and every mod tracks the game's kit.
- **One sandboxed iframe a mod**, holding all its pieces. Its own origin (`view://<prefix>/`),
  `sandbox="allow-scripts"` with no same-origin, a CSP with no network. Its only way out is
  `postMessage`, checked at the seam.
- **Anchors, never positions** (`top-left`, `top`, `top-right`, `left`, `right`, `bottom-left`,
  `bottom`, `bottom-right`, `crosshair`). The game places and stacks every mod's HUD pieces; one
  never takes input. Panels open in the game's frame, centred, Esc closes and the server hears
  `close`.
- **Native stays native** where HTML can't: item icons (`<terra-item>`), markers in the world
  (later), input focus, the core HUD.
- **Rules are the server's** (done in step 0).

## Steps

0. **Tie up 186.**
   - Rules declared by the server: `server.config.ts` `rules: { damage: true, creative: false }`,
     applied by the engine at start. `games.cpp` stops writing `world.mt` settings.
   - The yard clears and levels its footprint before building (trees, stray blocks), on open ground
     near spawn.
   - The pistol starting empty and the camera clipping into terrain from the playtest: filed in
     TODO.md (a loaded gun needs `give` with item state; R loads it meanwhile).
   - Committed.
1. **Bundles.**
   - `terra prepare` finds `view/`, compiles every `.vue` in it into one bundle a mod,
     `.terra/build/<prefix>/view.js` and `view.css`, `vue` and `@terraverse/view` external. The
     manifest lists each piece (`name`, `kind`: panel or hud) and the bundle's hash. A broken piece
     fails prepare with the file and line.
   - `@terraverse/view` (`library/view`): the kit's components for mods, the runtime that mounts a
     mod's pieces in its frame and carries props and events, and its types. Built into the
     `view.js` runtime with Vue.
   - A `view` type frame for editors: `.vue` files see the kit's components and Vue.
   - `terra dev` rebuilds on save.
2. **The host.**
   - The page serves `view://` from the prepared folders and the runtime (CEF scheme handler),
     with the CSP.
   - One iframe a mod with pieces; HUD pieces drawn at their anchors, panels in the game's frame.
   - A piece that throws says so: a Notice naming the mod and the piece, and the log. Never a blank.
3. **The API.** `player.ui.hud` and `player.ui.open` take a mod's own pieces: props sent, events
   back (`panel.on`), checked against the `.vue` declarations, typed for the server half from them.
   PROTOCOL bumped if the wire changes. The docs lose their *not yet* for these.
4. **Input.**
   - An open panel takes the mouse and keyboard; Esc closes the top one; the world gets them back.
     Built on `bridge/keyboard.ts`, extended to the frames.
   - Two panels from two mods: the later one on top, closing in order.
5. **Holdout on views.**
   - `horde/view/`: its counters (points, round, left), a round banner, the game-over summary, and
     its death screen.
   - The death screen leaves the engine: `players.respawning` stays a rule, and the screen is the
     mod's. Survival's default becomes a piece of the game's own server.
   - Built from the kit, so it looks like ours.
6. **`<terra-item>`.** An item's icon drawn by the engine inside a piece (the shop's guns). The first
   native primitive; the pattern the next ones follow.

## Checks

- `check:views`: a headless body joins a server whose mod declares a HUD piece and a panel;
  the mod sends props, opens and closes the panel; the body presses a button in it and the
  mod hears the event. A broken piece gives its Notice.
- `check:holdout` extended: the counters move with a kill, and the death screen shows.
- A view can't reach the network, the parent page or another mod's view (a hostile fixture tries).
- The UI typecheck; `check:mods`; docs examples.

## Not this sprint

- Sending bundles to clients on join (hosted and remote servers). This sprint's views run where the
  bundle is on disk: local servers and games. Next: sent by hash like media, cached.
- Markers in the world (health bars, damage numbers, pins).
- Inventory and drag-and-drop bindings.
- Rebinding keys from a mod.
- A budget per view for repaints, shown in the debugger.
- Registry review of view bundles.

## Risks

- **Frame time.** The page re-uploads on repaint. Many iframes, or one animating, cost frames. Measure
  Holdout's HUD in `perf:boot`'s frame budget before and after.
- **Focus across iframes.** The fiddly part; step 4 is there for it alone.
- **Pushing code to players.** Not this sprint (local only), but the sandbox is built as if it were:
  no same-origin, no network, the bridge the only channel.
