# @terraverse/flora

The game's plant species: what a world's generator grows. Each is a lineage as the floragen lab writes one (its
kind, genes, tolerances and colours), declared with `content.plants.create`, and the generator places it wherever
its climate, water and light suit it, in clumps, with a few kin of its own beside it.

`server/species.json` is the starter set: the founders of one fixed seed, a few of every kind, and the lab's
favourites. It's data, kept as written: run `bash apps/game/scripts/bake/flora-starter.sh` to draw it again.

A world keeps each species in its own slot (`species.json` in the world's folder), so adding one, or taking this mod
away, moves no other's plants; a species gone leaves its plants as they were, and comes back as itself.
