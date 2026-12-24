# Sprint 196: Delve, a loop worth playing

**Why.** Sprint 195 gave Delve its bones: a town, wilds in rings, the Warden, a HUD, a passive tree that's laid out but
does nothing, mana that's spent but buys little. Walking out of town today you meet creatures dotted at random, kill
them for a number, and nothing you earn changes what you can do. This sprint makes the loop: go somewhere on purpose,
take it, come back with something, spend it, and be able to go somewhere harder.

**The test.** A new hero leaves town with a sword and an ice bolt. They see smoke over the trees, find a camp in the
Fringe, take it (guards, a chief, a chest that opens only once it's clear), and claim it. They bring back coin and a
leather helm. In town they buy potions at the apothecary, put the helm on (and take less from a thrall's blow), spend
their level's point on +life (and see their orb grow), and set their sword alight at the forge. Two camps later they
can take the Barrows. Every step reads in seconds, and every number they spend shows up in a fight.

## The loop

1. **Town:** shops (forge, armourer, apothecary), the tree on G.
2. **Camps:** found by smoke and banner, harder by ring. Raid, open the chest, claim it.
3. **Rewards:** coin, gear, potions, XP; a claimed camp is a place to come back to and a quieter road.
4. **Spend:** gear and upgrades at the shops, points on the tree, both visibly changing the hero.
5. **Further out:** the next ring's camps need what the last ones paid for. The Warden past them all.
6. **Pressure:** now and then a claimed camp is retaken. Defend it or take it back.

The wilds' random spawning thins to a few wanderers on the roads; the fights a player chooses are at camps.

## Phases, in the order they're built

### A. Camps (the loop playable)
- Placed once per world in each ring, on fair ground, kept apart (≥ 80 m), and saved (`mod.store`).
- Two or three layouts per ring as scenes: palisade, tents, fire with smoke, banner, chest. Each camp has a name
  ("Frostclaw Camp").
- Guards from the ring's kinds, a chief (bigger genes, more health), held to the camp till a hero comes near.
- Cleared when its creatures are dead: the chest's prompt unlocks (held, then the loot's announced).
- Claimed: its banner turns to the town's, it stops spawning, the area round it calms. A counter by the coins:
  camps taken in this ring.
- Toasts as you arrive and when you clear one.

### B. Stats that do something (engine mechanism, game policy)
- A player's **stats** as native state a mod sets: max life, move speed, damage dealt (melee and spell, by element),
  damage taken (armour), mana is already the game's. `player.stats.set({ ... })`, the engine applying each where it
  lives (health max, the mover's speed, harm in arms/magic, the hit's reduction).
- Delve's tree nodes become real: each small and notable gives stats; the hero's stats are the sum of tree, gear and
  potions, recomputed as any changes. Open the tree (`OPEN = true`).
- A character readout (C or in the tree's column): life, mana, damage, armour, speed.

### C. Armour (engine)
- An item may be **worn**: `ItemDef.armour = { slot: "head" | "chest" | "legs" | "feet", protection }`. The inventory's
  four armour slots (already drawn) hold them; the engine keeps what's worn, reduces each hit by what's worn, and the
  figure is drawn wearing it (each piece a shape on its bone, drawn from code like any item).
- Form × material, as tools are: leather, bronze, iron sets. Protection from the material, never authored per piece.
- Upgrades: an armourer's level on a piece (+1 … +5), kept in the item's metadata, adding protection.

### D. Potions (consumables)
- An item may be **drunk**: `ItemDef.drink = { seconds }`: held use drinks it, the mod hears `players.on("drink")`.
- Delve's potions: life (heal over 3 s), mana, haste, frost ward, fire ward. Effects timed by the mod through stats.
- Two potion keys on the belt again once potions exist (the flasks come back, real this time).

### E. Shops and workbenches in town
- **Forge:** weapons and spell items (as now), and **imbuing**: a weapon set alight or charged with storm, its hits
  dealing extra fire or shock damage and its swing drawn with the effect. Kept in the item's metadata.
- **Armourer** (the shut building, opened): armour sets, and upgrading a worn piece.
- **Apothecary** (new building): potions.
- Each a panel in the inventory's look (the tree's frame), wares as cells with icons, cost under each.

### F. Magic, wider
- New spell shapes in the engine: **rapid** (a stream of small bolts while held), **homing** (bolts that turn to the
  nearest foe), **pierce** (through bodies), **multishot** (a fan). New items in `@terraverse/magic` using them.
- Spells hurt by element, so armour and wards mean something.

### G. Enemies that fight back
- **Attachments**: a creature holds or wears a shape on a bone (a club, a hammer, the Warden's halberd and lantern).
- **Attack table**: a species' moves (strike, slam, charge, throw, cast a spell), chosen by range and cooldown, each
  telegraphed (a wind-up the player can read). Casters use the same spells players do.
- Camp chiefs get one signature move each.

## Not this sprint
- Character choice at the start (classes as starting kits and a tree start point): after the tree's effects prove out.
- Block-built bodies, the Hailcaller's floater plan, membrane wings.
- Counter-raids beyond the simplest (a timer sending a group to a claimed camp).

## Rules held
- Engine mechanisms, mod policy: stats, armour, drinking, imbuing and spell shapes are native; prices, effects,
  amounts and what the tree gives are Delve's tables (`rules.ts`).
- Variants are tables: camp layouts, potions, armour sets, spell shapes.
- Every refusal reaches the player as a reason (a toast or the panel's notice).

## Built
- **A. Camps.** `delve/server/camps/`: nine sited once with the town (three a ring, level ground, ≥ 90 m apart and from
  the lair; kept in `mod.store` "camps"), three layouts (palisade, open, ruin) as scenes marking the same points, own
  blocks (hide, raider and town banners, chest) and effects (smoke, loot burst). A camp sleeps till a hero is 70 m off,
  stands its guards and chief round the fire, comes for them at 26 m or when hurt, leashed at 60 m; all dead, cleared;
  its chest (held F) pays all who fought, turns the banner, stops the smoke, and the town holds it. The wilds' random
  spawns thinned to wanderers. Engine: `world.effects.play/stop` (ops 713–714, `modapi/effects`). Admin
  `/delve camp|cull|open`. Checked headless by `tests/checks/delve.sh` (tests/game/delve.cpp, on a shared
  `tests/game/played.*` runner Holdout's check now uses too).
- **B. Stats.** Engine: `stats::Table` on `engine::World` (`engine/runtime/game/stats`), applied once to every blow as
  health is set (PlayerSAO/EntitySAO::setHP): × the striker's `dealt` of its element, × the struck player's `taken`
  (blows struck only, not falls). `PlayerHPChangeReason.element`; spells carry `element` (magic's eight given theirs),
  and a spell's hit on a creature now names its caster (it didn't: spell kills weren't anyone's). Op `player.stats`
  (715, `modapi/stats`): life (hp_max), speed (speed_walk), dealt/taken ×4. Delve: `server/build/` sums grants (the
  tree's lines read by a pattern table, `grants.ts`; gear) into stats, mana, regeneration, XP and coin found; the tree
  is open, a line no pattern reads shown "(soon)". `/delve stats`, checked in delve.sh.
- **C. Armour.** Engine: a "worn" list of four (head, chest, legs, feet), an item's `wear` kept as its group, moves
  into or out of it refused with a toast when it doesn't fit (`modapi/worn`, from the packet handler); op
  `player.worn` (716), event `playerWore` (16) → `players.on("wear")`. The inventory's four cells are real slots.
  Delve: leather, bronze and iron sets (`server/gear/`), armour by set × slot (rules), summed into the build; camp
  chests give a piece of their ring's set. Not yet: drawn on the figure, upgrades.
- **D. Potions.** Engine: an item's `drink` (group "drink"): right-clicked in hand (at nothing, or a block, when no
  prompt is looked at) one's taken and mods told (`modapi/drinks`, event `playerDrank` 17 → `players.on("drink")`).
  Delve: six potions (`server/gear/potions.ts`): life and mana back over 3 s, haste, frost and fire wards, might, each
  a timed grant to the build; three life potions in the loadout, more in camp chests. Not yet: belt keys, the HUD
  showing what's running.
- **E. Shops.** One `Shop` (town/shop.ts: wares, sale, panel) behind three (town/shops.ts): the forge (blades, spell
  items, and imbuing a plain sword), the armourer (each piece of each set), and a new apothecary stall in the square
  (potions); a shared `delve:shop` view in the inventory's look. Engine: an item's `imbue` (element, harm): a melee
  blow with it adds that harm of its element (stats::Table, scaled by their dealt); Delve's imbued blades are their
  own items (fire, storm, cold × short and long), each wearing its element's aura. `/delve shop`; a sale is checked
  in delve.sh. Holdout's check passes on the shared runner (both scripts now build at -j4).
- **F. Wider magic.** Engine: a bolt's `fan` (its `count` loosed at once, fanned), `homing` (degrees a second toward
  the nearest body ahead; its clients told where it is every 0.1 s) and `pierce` (bodies passed through, each struck);
  `reach::struck` now names the body. Magic mod (`server/wider.ts`): Wand of Needles (rapid frost, 0.14 s), Rod of
  Seekers (three homing orbs), Glacial Lance (pierces five), Ember Fan (five fireballs); all four for sale at the
  forge. Art sheet read; not seen flying: homing and pierce have no headless check yet.

## Morning report (2026-12-23)
Verified: engine builds; `delve.sh` passes (camps wake, clear, are taken; stats; a shop sale); `holdout.sh` passes on the
shared runner; terra's 248 tests; Delve and apps/cli typecheck; every scene sound; item art sheets read.
Not verified: wearing armour, drinking, imbued blows and the new bolts in a live fight; how any of it looks in game.
Not started: G (enemies with weapons and an attack table), armour drawn on the figure, potion belt keys.
In game, try: `/delve shop forge` (imbue a plain sword, the four new spells), the armourer and apothecary round the
square, a camp's smoke out in the Fringe.
