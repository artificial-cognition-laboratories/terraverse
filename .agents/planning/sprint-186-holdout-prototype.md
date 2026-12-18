# Sprint 186: Holdout, a first playable

Holdout is the first game made on the universe (`registry/servers/holdout/README.md`). It's here to push
the mod API and give us something to play beyond survival and creative. This sprint isn't the README's
game. It's the smallest loop that's a game: **pick Holdout from the list, join, a world is made, zombies
come in rounds, you shoot them for points, you die.** Mechanics roughly working, numbers untuned.

Built only on the public mod API, as the README says. What the API can't do yet is fixed in the API,
not worked round in the mod.

## Decisions

- **Holdout ships with the game and is played locally.** A *Games* section heads the Online tab's
  servers. Holdout is in it, with its title, a line about it and Play. Play starts Holdout's server on
  this machine and joins it, through the same `terra serve` and run secret the local servers use. Its
  worlds are kept in the home (`games/holdout/`), one world, made the first time. It's also open to
  friends, as hosting any world is. The public directory stays unwired.
- **The arena is built by the mod, not shipped as a map.** The first time, `horde` builds a small yard
  in code: a floor, walls, four boarded windows and a door. Then it copies it into its store, and
  pastes it back to reset between matches. So the map can't break when the world's generator changes,
  and no map tooling is needed yet. Deepcut and shipped structures come later.
- **The undead are fauna's.** `fauna:zombie` as the shambler, and `ghoul` later in the round curve.
  No new species, no evolution yet: `spawn({ genes })` with each kind's own genes.
- **Weapons are arms'.** You start with `arms:pistol` and rounds. The shotgun is a wall buy, and
  ammo is bought again from the same wall.
- **Survival rules.** No creative, players mortal, nothing placed or broken by players in the arena
  (a guard). Zombies come only from the mod, never found wild.
- **Dying is out for the round.** At 0 health you're dead and watch, not respawned at once. Next round,
  everyone dead stands again at the start. Everyone dead at once is the end: a summary, then the arena
  is reset and a new match starts. *Down and revive* is the next step, not this sprint's.

## Steps

0. **Tie up 185.**
   - A check that joins a headless player (`terraverse --body`): it holds F on a prompt, takes a
     creature's blow, shoots a creature in the head, and reads its HUD. This proves what only unit
     tests cover now.
   - The remaining docs examples marked ```` ```ts check ```` and passing. The client pages bannered
     *not yet*.
   - `creature.cpp` split under 400 lines: the driving to its own file.
   - The site deployed (`arc deploy site`).
1. **A game in the list.**
   - Staging prepares `registry/servers/holdout` into `.output/games/holdout` as it does the game's
     own server.
   - The engine lists the games it ships (`games.list`: title, description, ref).
   - `games.play` serves it from the home's `games/holdout/` on a free port, waits for its running
     record, and joins.
   - The Online tab shows them first, from the kit.
   - Its errors are catalogued: a server that won't start says why.
2. **Survival as a server's rule.**
   - `server.config.ts` says the mode (`mode: "survival"`), and the engine gives no creative and
     takes damage.
   - Wild creatures off for a server that says so (`creatures: { wild: false }`).
   - Its world code checked against the current TF version: a stale `system` is refused with the
     reason, not run.
3. **Dead until the round.** The engine lets a mod own respawning (`players.respawn: "mod"` in
   `server.config.ts`). The death screen then waits ("Out until the next round") instead of offering
   Respawn, and `player.revive()` brings them back where the mod puts them. Docs and types with it.
4. **The yard.** `horde` builds it once from code, keeps it in its store and pastes it back for each
   match. Spawn points outside each window, a guard over it all.
5. **The loop** (`mods/horde`):
   - **Rounds:** a count rising on a curve (6 + 3n), at most 12 alive at once, more health each round,
     a breather of 15 s between rounds.
   - **The horde:** each zombie spawned at a window, chasing the nearest living player and breaking
     boards to get in.
   - **Points:** 10 a hit, 50 a kill, 80 a headshot kill (from the hurt event's part).
   - **Spending:**
     - Hold F at a window to put a board back (10 points, capped each round).
     - The shotgun from the wall (1000; its ammo 500).
     - The door (750).
   - **HUD:** your points, the round and the zombies left (`ui:counter`); toasts for each round's start.
   - **The end:** everyone dead → `ui:summary` (rounds survived, kills, points), then reset after
     10 s.
6. **Checks.**
   - `bun check:holdout`: the prepared server boots headless, a joined body is placed in the yard,
     round 1 spawns its zombies, one is killed through the API and pays, and everyone dead ends the
     match and resets the yard.
   - By eye (the developer): play from the Online tab, solo and with `--profile two`.

## Not this sprint

Down and revive, evolution, other creature kinds, the Crate, perks, the generator, the Forge, drops,
building your own walls, Deepcut, cubes and limbs, a mod's own `.vue` panels, public servers.

## Risks

- **Pathing in a yard of boards.** Creatures path within 32 nodes and break what they bump into. One may
  stand at a wall it can't break, or pick the wrong window. Watch it at step 5; a mod-side fallback
  (`go` to its window first, then `chase`) is cheap.
- **Shots and creatures.** A shot hitting a creature was never tested by a player. Step 0's
  headless-player check comes first for that reason.
- **The holdout system's world code is TF27.** If the generator has moved past it, step 2 refuses it,
  and the code is made again for the current version.
