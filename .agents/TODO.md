# TODO

> agents do not add to this file. only remove items once completed.

## Platform

- make it easy for llms to be able to do things in game.
    - be able to open the game without a window
    - able to open in multiple scenarios
- add all dev controls (build, stage, ...) 

## Game

- establish sound synth pipeline
- remember game state like 1st or 3rd person
- deploy a relay for reliable multiplayer (£8/pm on compute engine)

## Debugger

## Mods

- figure out how to allow shaders to work
 
## Physics

- ropes
- boats

## Asset Generation

- figure out a way to produce high quality music and sound FX

## Terragen

## Geology

- make all land composed of matter and elements, this allows us to make clays, silts as gradients throughout the world.

## Flora


## Water

- water runs naturally through carved land

# Movement

- complete basic movement library
- creative mode flight controls to get into orbit.

- bug: player is able to accelerate toward cursor while in the air if holding shift. after the player has left the floor they should carry on their path unless otherwise acted on.


## Interaction Mechanics

- remove 1m digging entirely
- make it easy to edit the world with various tools
- make it easy to construct static and dynamic objects using harvested and processed materials.

## Settings Menu

- really robust text search.
- TestMoves.testBonesStayOut: the roll sinks 0.21 into the ground since the motion work (a0368e1f); its limit was loosened to 0.25 for release 2026-12-02. Bring it back under 0.2 and drop the TEMP.
