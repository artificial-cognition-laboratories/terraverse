// Props (sprint 190): things to put in a map. Each is its blocks (blocks.ts) and a thing declared from them
// (content.things), which any scene places by name, whole, facing a side:
//   scene.thing("lamp 1", "props:lamp_post", { at: [x, z] })
// Lights first: a map at night is only what's lit.
import { Blocks } from "./blocks"

const blocks = Blocks()

/** A lamp post: an iron post three high, its lantern on top. Lights a street, about 13 out. */
content.things.create("props:lamp_post", { cells: [
    { at: [0, 1, 0], block: blocks.post }, { at: [0, 2, 0], block: blocks.post }, { at: [0, 3, 0], block: blocks.post },
    { at: [0, 4, 0], block: blocks.lantern },
] })

/** A lantern on its own: on a wall's face (`wall.thing`), beside a door, or on a table. */
content.things.create("props:lantern", { cells: [{ at: [0, 0, 0], block: blocks.lantern }] })

/** A lamp hung from a ceiling: put it under the ceiling, `up: storey.height` from its floor. */
content.things.create("props:ceiling_lamp", { cells: [{ at: [0, 0, 0], block: blocks.ceilingLamp }] })

/** An oil drum, rusted, with a fire burning in it: the street's light where the lamps are out. */
content.things.create("props:fire_barrel", { cells: [{ at: [0, 1, 0], block: blocks.barrel }, { at: [0, 2, 0], block: blocks.fire }] })
