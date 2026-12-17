// The game's creatures (sprint 177): each declared once, and the game gives it an egg that hatches one. Made in the
// faunagen lab and kept as data (creatures.json, which the lab edits in the checkout), so a world has them as
// they're written here.

import table from "./creatures.json"

for (const [name, def] of Object.entries(table.creatures)) {
    content.creatures.create(`fauna:${name}`, def as CreatureDef)
}
