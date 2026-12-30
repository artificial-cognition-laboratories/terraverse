# TODO

> agents do not add to this file. only remove items once completed.



## Platform

## Game

- atlas_world stalls: `tests/game/atlas_world.cpp`'s "what the generator places is terra's land…" loads 0 blocks in 120 s on TF30, every run since 8c07b341b (skipped for v0.1.36). Under gdb one emerge thread waits inside `MapgenTerra::bodyLand` (its `m_building` lock held, so every other emerge thread queues on it) while terragen's `Crew` helpers (`base/parallel.cpp`) all sit idle in `m_wake.wait`: a lost wake-up or a wait inside building a body's land. A world loading the same way would hang; fix it and drop the skip.

- Matter step got slower with sprint 194's substances: ~140 awake cells step in ~9 ms (was under 5). `tests/game/magic.cpp` bound raised to 12 ms for v0.1.36 (TEMP); bring it back down.

- Holes where near land meets far on steep ground, in a small window: at 960x540 with `voxel_pixels` 3, sky shows through a cliff about 150 blocks off (at 1080p that cliff is all near land). Seen filming sprint 207; `terral film photo first_light/dusk@0.5 --size 960x540` in registry/servers/films with those settings.

- add ":mod x" commands for in game mod management.
- add ":time pause" + ":time play" commands to time mod.
- remember game state like 1st or 3rd person
- reach a decent perf baseline. 90fps, 1440p locally. currently 60fps 1080p.
- add realistic explosions, magic and so on.
- generate full sound library
- add luantis terrain gen as the default option in create world. and set terragen to be the "realistic" option. 
- add a button for rear facing camera view

## Debugger

- add movement view.
  - see all the different movements.
  - add extra to the generation pipeline
  - adjust different constants to tune the movement

## CLI

## Mods

- give an item with its state (`player.give(item, n, data)`), so a game can hand out a loaded gun (Holdout's pistol starts at 0/15)
- third-person camera passes into terrain and trees, rather than being pulled in by them (Holdout playtest, 18 Dec)

## UI

- fix buggy input when typing commands in the palette. 

## FaunaGen

- realistic animals
- good enemy lineages

## Physics

- ropes
- boats
- rockets

## Asset Generation

## Weather

- render weather.

## Terragen

## Geology

- make all land composed of matter and elements, this allows us to make clays, silts as gradients throughout the world.

## Flora

## Water

- water runs naturally through carved land

## Movement

- walking and running : already decent
- look into using a standard body format 
- roll dash
- standing variations.
- behind cover in various positions
- prone
- holding guns
- aiming with guns
- hitting with various swords and axes
- sitting in vehicle.
- sitting on bike

## Sounds

- gun sounds
- engine sounds
- leaves rustling
- wind
- animal sounds

## Interaction Mechanics

- make it easy to edit the world with various tools
- make it easy to construct static and dynamic objects using harvested and processed materials.

## Settings Menu

- really robust text search.

## Health