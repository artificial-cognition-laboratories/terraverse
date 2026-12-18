# Sprint 185: the API's surface, built out

Asked 17 Dec. Holdout (`registry/servers/holdout/README.md`) is the first game on the public mod API, and the
API stops where play begins. A mod can declare a gun and a creature, but it can't hear a shot land, spawn a body,
change a block, show a number or run code on a timer. The wire has 12 calls and 3 events, and some 40 verbs in
the docs throw `unwired`. This sprint fills the server half of the surface, so the people who'll build on it can
start, and brings the docs (`apps/site/content/docs/mods/`) in line with what's real.

**The test:** `mods/horde` plays a rough round entirely through the API. A timer starts the round, bodies spawn
at the windows and chase the nearest player, shots hurt them, kills pay points shown on the HUD, a bought door
opens, boards get repaired, and the round ends. No engine change in that mod's name.

## Decisions

- **Server first, client scripts next sprint.** A client `main.ts` is a second runtime. UI doesn't need it:
  panels, HUD pieces, stock pieces and prompts are all driven from the server (step 6). The client docs stay,
  with each page marked *not yet* rather than cut.
- **UI: the kit in a sandbox, the screen the game's.** A mod writes `.vue` files from the kit, and each mod's run
  in a sandboxed iframe with no bridge. The game owns placement (anchors, the panel frame), and the common pieces
  ship as data under `ui:`. Decided 17 Dec.
- **The wire is grouped by noun before it grows.** `wire/ops.ts` becomes one table per noun (`player.*`,
  `world.*`, `body.*`, `time.*`, `ui.*`), with numbers in ranges per noun. `sidecar/ops.h` stays generated.
  This comes first, because the call count roughly quadruples.
- **Events are subscribed, never broadcast.** The engine sends an event kind only while some mod holds a
  handler for it (`world.on("dig")`, a body's `on("hurt")`). A subscription is a call. This keeps the per-step
  window small when nobody listens. The rule in the docs, *a mod never polls blocks*, holds: block events are
  a region or a kind, never all of them.
- **Native decides how, the mod decides what.** A body gets a goal (a position, a player to chase, a block to
  break), and native pathing and gait do the moving. The mod never steers per tick. Damage, death and fitness
  inputs come back as events and reads.
- **Health is native, the rules are the mod's.** Players and bodies have health and a `hurt` event the mod may
  cancel or rescale. A down is the mod's (a state it sets: `player.down()` means prone, pistol only), because
  Holdout's downs aren't every game's.
- **Bodies take damage as cubes.** A hit names the bone, and losing a bone's cubes changes the gait (no legs:
  crawl). This is the faunagen voxel rig's own job: the engine side is built here, at the cheapest honest tier.
  Bone versus flesh is a per-cube flag. If this grows past a step, it gets split out (see Risks).
- **Anything not reached is still `unwired`, by name, and the docs say so.** No verb returns a pretend empty.

## Steps

1. **The wire by noun.** Regroup `ops.ts` and regenerate `ops.h`, with events subscribed by kind. Split
   `api/game/commands.ts` (at the limit) while it's open. Proof: `bun check:mods` green with nothing changed in
   behaviour.
2. **Time.** `time.on("tick")`, `schedule(after, fn)` and its disposer, `pause`, `resume`, `step`, all on the
   window clock the sidecar already has. Proof: the horde mod runs a 10 s breather and then announces round 1.
3. **Blocks.** `world.get`, `set`, `fill`, `replace`, `find` (in a box, by kind), `on("dig" | "place" |
   "change", region)`, and `guard(region, rule)` so players can't dig the map. `content.blocks.get/list`
   and `content.items.get/list` come along. Proof: a door bought with a command opens (its blocks set to air),
   and a guarded wall refuses a dig with a reason.
4. **Bodies.** `world.bodies.spawn(species, at, { genes })`, plus `goal(...)`, `get`, `list(region)`,
   `remove`, the genes read back, and the events `hurt`, `die` and `break` (a block). Includes native pathing
   to a goal and breaking blocks in the way. Proof: shamblers from a window walk to a player and tear boards
   off.
5. **Damage and arms.** Hit events from guns (who fired, what was hit, which bone, the shot), cubes lost and
   limbs that change the gait, and player health with `hurt`, `heal` and `down`. Inventory verbs: `give`,
   `take`, `count`, the held slot, and ammo. Proof: a headshot kills, a legless body crawls, and the kill
   handler pays points.
6. **UI, driven from the server.** Three parts, all on the one design in `docs/mods/structure/client.md`:
   - **The game owns the screen.** HUD anchors (`top-left` … `crosshair`), stacking each anchor's pieces in mod
     load order, the panel frame (title, close, Esc → `close`), focus and the keyboard. A HUD piece never takes
     input.
   - **Stock pieces and prompts, as data.** `ui:counter`, `ui:bar`, `ui:text`, `ui:list`, `ui:summary`,
     `player.ui.toast`, and `world.prompt(area, { text, cost, hold }, fn)`: the game shows "Hold F: …" when a
     player in reach looks at the area, times the hold, and calls the mod once. Headless bodies and agents read
     all of it as data.
   - **A mod's own `.vue` panels and HUD pieces.** Compiled at `terra prepare` with the kit as their only
     import, sent as assets, and run in a sandboxed iframe for each mod (opaque origin, no bridge, no network).
     Props go in and events come out over `postMessage`, checked by the host page against the files'
     `defineProps`/`defineEmits`. The kit and `theme.css` are bundled inside, so it's the game's look.
     `player.ui.open/hud` and the typed `Panel` handle come from the declarations (typegen).

   Proof: Holdout shows points and the round with `ui:counter`, a "Hold F: Open the door · 750" prompt opens a
   door, its own `.vue` ammo piece sits at `bottom-right`, and a hostile test panel can't reach the bridge.
7. **Matter, sound and the rest of the world.** `world.matter` (`ignite`, `inject` a substance, read `heat` at
   a spot); `content.substances/mixtures/reactions` read-only, declaring them only if cheap; `world.sound(name,
   at)`; and `climate`/`weather` reads. Proof: the generator mod lights fuel in a block and reads its heat.
8. **State and maps.** `mod.store` (async, data only, as the docs already say) and `world.copy/paste` of a
   region. Holdout's open question 3 (how a map is stored) gets an answer here. `structures`, `keep` and
   `game.reset/snapshot` are built only if that answer is copy/paste; otherwise they stay unwired, named.
9. **The docs.** Every page in `docs/mods/api/` is checked against `packages/types` and the runtime: each verb
   is real, renamed, or marked *not yet*. There are new pages for bodies, ui and events. `server.md` gains
   the subscription rule. A doc example that doesn't typecheck against the generated types is a failure
   (see Checks).

## Checks

- `bun check:mods` grows a test mod that calls each new verb and asserts the engine's answer, on a headless
  server.
- New: the docs' code blocks are extracted and typechecked against `globals.gen.ts`, so the docs can't drift
  from the types again.
- `bun check:wiki`, `check:vehicle` and the probes stay green (the wire regroup touches everything).
- Protocol bump for the new packets (UI, bodies' damage).
- By eye (the developer, in game): the horde round from the test above, solo and with `--profile two`.

## Not this sprint

- **Client mods:** the second runtime (panels, client sound and effects, cameras, input, agents). Next sprint,
  with Holdout's HUD moving over if it's better there.
- **Evolution itself:** breeding is Holdout's code, written on top of `spawn({ genes })` and the events.
- **`game.worlds`, `game.system`, `world.regenerate`, `planet`:** multi-world servers, nothing Holdout needs.
- **Fire spreading through wood, and spitter acid:** that's the matter's own work, not the API's.

## Risks

- **Too big for one sprint.** Steps 4–5 (bodies taking damage as cubes, pathing to break blocks) are the real
  engine work, and could be a sprint on their own. If step 4 isn't proven by mid-sprint, split: 185 is the wire,
  time, blocks, UI and docs; 186 is bodies and damage.
- **Holdout's open questions 1–3** (setting, building your own walls, map storage) don't block the API, except
  that 3 shapes step 8.

## Where it ended (2026-12-18)

Built and checked live by `bun check:mods` (each step a line of its own): the wire by noun, time, blocks,
bodies, damage, the stock UI and prompts, matter, sound and weather, copy and paste. The docs say what's
real and what's *not yet*, and `bun check` typechecks every ```ts check example against library/types.

Owed, each throwing NOT_WIRED where a mod reaches it:
- **A mod's own `.vue` panels and HUD pieces** (step 6, part 3): compiled at prepare, a sandboxed frame
  each. With next sprint's client mods.
- **Cubes lost and limbs that change the gait** (step 5): shots name the part they strike (head, body,
  legs) and the head takes 2.5×; the body itself doesn't change yet.
- Pasting a structure turned, or one a mod ships; `keep`, `regenerate`, `game.reset/snapshot`. A map is a
  structure kept in a store, which answers Holdout's open question 3.
- `world.matter` pressure, contents, take, release and on(reaction); climate as long-run averages.
- Player `body`/`control`, roles and grants, ban; `used`, `arrived` and `left` events.
- Checked only by unit tests, there being no player in the headless check: player health, inventory
  verbs, HUD pieces and toasts. A prompt held, and a shot's part, want the developer in game.
- `creature.cpp` is 466 lines, over the limit: split owed (driving out to its own file).
