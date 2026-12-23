# Sprint 198: every item's assets baked at prepare

**Why.** A world's blocks and items are made into what the game shows them as while it runs: on the main thread,
every session, on every machine. Measured 2026-12-23 (trace perf-1798049829): the creative inventory's icons, 6.7 ms
an item, in 40% of frames for minutes after joining (each item's picture decoded, cropped, scaled, encoded and written
to a session folder, a block's four times); the block textures' recipes (`stone.png^[multiply:…`) composed at load,
the 189 ms hitch; a flat item's held mesh extruded from its picture; the herbs' atlas and its mips built at world
start. None of it depends on anything but the content, which is fixed once a server's prepared.

**The rule.** A server's content is turned into everything the game shows once, when it's prepared (`terra prepare`),
and the game only reads it. Nothing is generated at runtime. A prepared asset that's missing is an error naming the
mod, the item and the asset (`ASSET_NOT_BAKED`), never a quiet generation.

## What's made at runtime today

| What | Where | Made from | Cost |
|---|---|---|---|
| A UI icon, and a block's top, bottom and side for the page | `shell/bridge/items.cpp`: `describe` → `served` → `writeIcon` | Its texture string: a file's first frame, or the texture source's image read back from the GPU; `[inventorycube{…` composed | 1.5–7 ms an item; written per session |
| A tile's texture from a recipe (`^[multiply`, `^[colorize`, `^[overlay`, `^[sheet`, `^[fill`…) | `render/textures/texturesource.cpp`, `imagesource.cpp` | Files and modifiers | The block textures' load hitch |
| The texture arrays the block meshes sample | `render/map/mesh/node_visuals.cpp` (`addArrayTexture`) | Every tile's image | At load |
| A flat item's held mesh | `render/items/held.cpp`, `wieldmesh.cpp` (extrusion) | Its picture | When first held |
| The herbs' atlas and its coverage-keeping mips | `views/game/sward/atlas.cpp` (2026-12-23) | Every plantlike node's tile | At world start |

Already right: a mod's own art (`art.texture`, `art.icon`, `art.surface`, `art.rings`, held shapes) is drawn by
`terra prepare` into `.terra/build/<mod>/art/` and only looked up at a boot (sprint 157, `runtime/api/art/store.ts`).

## The design

**One baker, in the engine.** The engine already holds every way an asset is made (the image modifiers, the inventory
cube, extrusion, the atlas's mips): the bake runs that same code, so what's baked is what the game drew, byte for byte,
and the game's own content (`assets/world/*.json`, the matter table, crops and herbs: registered natively, not by a
mod) is baked beside the mods' through the same path. `terraverse --bake <server folder>` boots the server's content
(the registry, then its mods through the sidecar, which finds their art baked), runs the baker over every node and
item, writes the bake and exits. `terra prepare` runs it as its last step, after the mods' own art.

**What it writes**, into `.terra/assets/` (content-addressed: a file's name is its bytes' hash, so two items with one
picture share it and a rebake rewrites only what changed), and its index `assets.json`:
- **tiles**: every node's six tiles, overlays and specials, each recipe resolved into a plain PNG, the definition's
  texture string replaced by that file's name;
- **ui**: each listed item's icon at the size the page draws (`ICON_MOST`), its first frame only, and a cube's three
  faces; the creative catalogue (category, formable, mass) beside them, so the page's list is one read;
- **held**: a flat item's extruded voxels, as art's held shapes are (`.vox`);
- **atlases**: the herbs' sprites and their mips (one file with every level), the block textures' array layers.

**What reads it.**
- The server sends the bake to clients as media, as it does a mod's pictures; a client caches it by hash, so a second
  join downloads nothing.
- The texture source loads tiles as plain files: no recipe reaches it. A recipe left in a definition at runtime is a
  bug, asserted.
- The page's icons are served straight from the bake (`shell://item/<hash>.png`): `Items::warm` and `writeIcon` go.
- Held items, the herbs' atlas and the texture arrays load their baked files.

**What stays at runtime**, because it isn't an item's: an object's texture changed while it plays (`content_cao`'s
damage flash, a mod setting an entity's texture by recipe). Those are noted, out of scope here, and become their own
question.

## Steps

1. **The baker leaf** (`engine/build/bake/`, or client-side under `client/render/bake/` since it uses the image
   source): given the node and item tables and an image source, write tiles and the index. `terraverse --bake`.
   Check: a prepared `.output/server` has `assets.json`, every tile of every node a plain file.
2. **Tiles read from the bake.** The server sends `assets/` as media and rewrites each definition's tiles to the
   baked names before it's sent; the client's texture source never sees a recipe. Check: the block textures' load
   hitch gone in `bun perf:boot`; the look shots unchanged.
3. **UI from the bake.** Icons, faces and the catalogue served from the bake; `Items::warm`, `writeIcon`, the session
   icon folder removed. Check: no `UI: an item icon` zone; the inventory opens at once on a fresh profile.
4. **Held and atlases.** Extruded held voxels, the herbs' atlas with its mips, the texture arrays' layers, baked.
   Check: no image work in a session's trace past the bake's reads.
5. **terra and the gate.** `terra prepare` runs the bake; `bun check:mods` and a headless boot fail on an unbaked
   server; staging prepares `.output/server` (it already does) so the game's own content ships baked; a published mod
   carries nothing new (its server bakes it on prepare).

## Open

- The bake's time on a cold prepare (every tile composed once, ~900 herb sprites): measured in step 1.
- A client of a server that isn't ours receives the bake as media: its size over the wire, measured in step 2.
