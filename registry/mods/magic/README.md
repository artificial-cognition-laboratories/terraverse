# @terraverse/magic

Items that cast (sprint 184). Each declares a `spell` (what casting it does, run by the engine's
`server/game/magic`) and the effects it plays (`content.effects`, made of voxels, drawn by each client).
A spell brings what it reaches to its temperature: frost freezes water, fire sets wood alight. The rest is
the world's matter.

| Item | Spell |
|---|---|
| Staff of the Long Winter | Frost nova: all round you, chilled to 240 K, thrown back |
| Emberwake | Fireball: flies, bursts where it lands, sets it alight |
| Ashbringer | Flame slam: a half circle of fire on the ground before you |
| Rimecleaver | Ice shard: fast, chills and shatters where it strikes |

The effects are tuned in the effects lab (`bun dev:effects`): copy one there, tune it, and paste it back.
Rarity and affixes are only in the names for now.
