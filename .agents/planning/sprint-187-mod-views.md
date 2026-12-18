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

- **A mod's UI lives in `view/`**, beside `server/`. Vue SFCs, TypeScript, the arclabs form.
  `terra prepare` builds it into a bundle with Vite (into `.terra/`, as the art bake), hashed.
- **Each surface is a sandboxed iframe** in our one Chromium page. Its own origin (`view://<mod>/`),
  `sandbox="allow-scripts"` with no same-origin, a CSP with no network, nothing of the parent
  reachable. Its only way out is the bridge (`postMessage`, checked at the seam against the
  declared shape).
- **A mod declares where its views mount**, in `mod.config.ts`:
  - `hud`: named regions (`top`, `top-left`, `top-right`, `bottom`, `bottom-left`, `bottom-right`,
    `center`). Never takes input.
  - `screens`: full screens a mod opens and closes for a player (`shop`, `scoreboard`). Take the
    mouse and keyboard while open.
  - `overlays`: over the world, with no input (`roundStart`, `death`, `gameOver`).
  The slots are the standard part; what's in them is the mod's.
- **The server is the authority.** The server half of a mod calls `views.set(player, "shop", data)`
  (and `views.open` / `views.close` for screens). The component reads it reactively
  (`useView<Shop>()`), `null` until sent. What the player does goes back as an intent
  (`view.send("buy", {item})`) to the mod's `views.on("buy", ...)`. No optimistic state.
- **`@terraverse/view`** is published: the kit's components (panel, button, counter, list, bar,
  banner, ...), the theme tokens as CSS variables, and the bridge (`useView`, `send`, `<terra-item>`).
  Ours become theirs: the game's own screens move to the same components over time.
- **Native stays native** where HTML can't do it: item icons and previews (`<terra-item>`, drawn by
  the engine from the art bake), markers in the world (later), input focus and capture, the core HUD
  (health, crosshair, hotbar) which a mod may hide but not replace yet.
- **Rules are the mod's too.** Holdout's survival (damage on, creative off) moves out of the menu's
  `world.mt` writes into `server.config.ts`, so any way of running a game gets its rules.
- **Each mod brings its own Vue.** ~40 KB gzipped a bundle; a size cap per mod (start at 1 MB).

## Steps

0. **Tie up 186.**
   - Rules declared by the server: `server.config.ts` `rules: { damage: true, creative: false }`,
     applied by the engine at start. `games.cpp` stops writing `world.mt` settings.
   - The yard clears and levels its footprint before building (trees, stray blocks), on open ground
     near spawn.
   - The player starts with the pistol loaded.
   - The camera clipping into terrain from the playtest: found and filed, or fixed if small.
   - Committed.
1. **Bundles.**
   - `terra prepare` finds `view/`, builds each declared view with Vite into `.terra/view/<mod>/`,
     with its hash. A broken view fails prepare with the file and line.
   - `terra dev` rebuilds on save; the page reloads that view alone.
   - `@terraverse/view` as a workspace package; its types in `@terraverse/types`.
2. **The host.**
   - The page serves `view://` from the prepared folder (CEF scheme handler), with the CSP.
   - `ViewHost.vue` mounts each declared view's iframe in its slot; HUD and overlays pass the mouse
     through.
   - The bridge: messages checked at the seam, a view's data in, its intents out, `null` until set.
   - A view that throws says so: a Notice naming the mod and the view, and the log. Never a blank.
3. **The API.**
   - `views.set / open / close / on`, on the wire (bump PROTOCOL), in the sidecar, typed in
     `server.d.ts`, documented in `apps/site/content/docs/mods/views.md` with checked examples.
   - The engine passes a mod's view data through `setUi` under the mod's own key.
4. **Input.**
   - An open screen takes the mouse and keyboard; Escape closes the top one; the world gets them
     back. Built on `bridge/keyboard.ts`, extended to iframes.
   - Two screens from two mods: the later one on top, and closing in order.
5. **Holdout on views.**
   - `registry/servers/holdout/mods/horde/view/`: the counters (points, round, left) in `top`, a
     round banner overlay, the game-over summary, and the death screen.
   - The death screen leaves the engine: `players.respawning` stays a rule, and the screen is the
     mod's. Survival's default death screen becomes a view of the game's own server.
   - Built from `@terraverse/view`, so it looks like ours.
6. **`<terra-item>`.** An item's icon drawn by the engine inside a view (the shop's guns). The first
   native primitive; the pattern the next ones follow.

## Checks

- `check:views`: a headless body joins a server whose mod declares a HUD view, a screen and an
  overlay; the mod sets data, opens and closes the screen; the body presses a button in it and the
  mod hears the intent. A broken view gives its Notice.
- `check:holdout` extended: the counters move with a kill, and the death overlay shows.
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
