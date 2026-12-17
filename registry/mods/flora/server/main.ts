// The game's plant species (sprint 176): each declared once, and the world's generator grows it wherever its climate
// suits it, its kin beside it. Drawn by the floragen lab's generator and kept as data (species.json, written by
// apps/game/scripts/bake/flora-starter.sh), so a world grows them as they're written here.

import starter from "./species.json"

for (const [name, def] of Object.entries(starter.species)) {
    content.plants.create(`flora:${name}`, def as PlantDef)
}
