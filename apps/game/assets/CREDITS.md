# Asset credits

## Music

Local development builds play the tracks in `assets/music/` in turn, crossfading, through the whole session (`interface/src/music`):

- **“If Gaia Was One Of Us Part Four” by Denovaire** ([artist](https://uppbeat.io/contributors/denovaire))
- **“The Farwatch Plains” by Ian Aisling** ([artist](https://uppbeat.io/contributors/ian-aisling))
- **“Kinetic” by Revo**: Music: 'Kinetic' by Revo on #Uppbeat https://uppbeat.io/c/revo
- **“Perspectives” by Kevin MacLeod** ([track](https://uppbeat.io/music/tracks/kevin-macleod/perspectives))

These files do not have a redistributable licence documented in this repository. They are excluded from production UI builds until permission to include the audio in open-source game downloads is recorded here. Attribution alone does not grant that permission.

## Interface fonts

**Silkscreen** by Jason Kottke and **JetBrains Mono** by JetBrains are bundled through `@fontsource`, both under the SIL Open Font License. They are used for display lettering and interface text, respectively.

## Terraverse default block textures

Good Vibes by Acaitart, licensed under [Creative Commons Attribution 4.0](https://creativecommons.org/licenses/by/4.0/).

Source: [Phyronnaz/VoxelAssets, GoodVibes](https://github.com/Phyronnaz/VoxelAssets/tree/f1bb6fb20e36a47b8dacbdf23c4a10b994b6f224/GoodVibes), revision `f1bb6fb20e36a47b8dacbdf23c4a10b994b6f224`.

Terraverse copies selected original PNG files with `tf_goodvibes_` prefixes and uses them for its block faces. The PNG artwork is unchanged. Dry grass and tundra apply colour tints at runtime. Animated water uses the source pack's water texture. A copy of the source licence is in `registry/textures/base/pack/GOODVIBES-LICENSE.txt`, beside the textures (the engine's since sprint 119).

Since sprint 9 the textures are fetched by `apps/game/scripts/bake/assets/goodvibes.py` from the same pinned revision. Most are copied unchanged (rocks, ores, lava, clay, trees, leaves, plants, from the pack's `minecraft` and `biomesoplenty` folders); the animated lava is scaled down. Some are **derived** from the pack's own art (changes made, as CC BY 4.0 requires noting):

- basalt, gneiss, slate, shale, limestone, salt: the pack's andesite, granite, stone and diorite, retinted;
- copper, tin, lead, magnetite and sulfur ores: the pack's iron or gold ore specks recoloured, on its stone (magnetite on retinted andesite);
- gold-bearing gravel: the gold ore's specks set into the pack's gravel.
- anorthosite, breccia, regolith and mare regolith (sprint 95): the pack's diorite, gravel and stone, retinted;
- ilmenite and KREEP ores: the iron or gold ore's specks recoloured, on retinted andesite or diorite.
- the plant blocks' bark, wood, leaf and flesh (sprint 113, `tf_flora_*`, by `apps/game/scripts/bake/flora-palette.py`): the pack's oak log, oak log top, oak leaves and cactus side, greyed and lightened for a palette to colour (the leaves' gaps filled grey).

Several leaf and plant textures are greyscale in the pack (meant to be tinted per biome); the game multiplies them by a green at runtime.


## Substances

`matter_substance.png` and `matter_liquid.png` (in `registry/textures/base/pack`, once `tf_matter_*.png`) are original to Terraverse, drawn for this game in sprint 18; substance blocks tint the first two per substance.

## Building materials

The textures of `@terraverse/materials` (in `registry/mods/materials/assets/textures`), sprint 119, are baked from the tints `tf_world` (the game's blocks before sprint 119) gave them at runtime: flint, aluminium, steel, rubber and glass multiply Terraverse's own `matter_substance.png` (glass also made see-through); timber is the Good Vibes oak log turned a quarter and coloured, and canvas the Good Vibes sandstone top coloured (derived, as above).


## tf_tools item icons

`apps/game/game/mods/tf_tools/textures/`: drawn for Terraverse, part of the game.

## The figure's motion

`apps/game/assets/motion/`, the motion store: the recorded strides and moves the figure plays, a clip a file
(`<role>/<variant>.json`), each one's `about` saying where it came from:

- **100STYLE** (Ian Mason, CC BY 4.0, [ianxmason.com/100style](https://ianxmason.com/100style)): walks and jogs
  back and to each side, its Neutral style; the crouched strides, its Crouched style; the mocap walk and jog.
- **The CMU Graphics Lab Motion Capture Database** ([mocap.cs.cmu.edu](http://mocap.cs.cmu.edu); created with funding
  from NSF EIA-0196217): the sprint (102_05, 127_07, 127_08), the mocap run (subject 9), the jump, punches and kicks.
- **NVIDIA Kimodo** (Kimodo-SOMA-RP-v1.2; code Apache-2.0, weights NVIDIA Open Model License, which claims nothing in
  its outputs): the walk, jog and run chosen now, generated on a developer's machine. Only what the bake distils from
  its output ships; the model never does.
