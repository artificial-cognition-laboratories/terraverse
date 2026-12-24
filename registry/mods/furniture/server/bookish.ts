// Books on a shelf (sprint 201): a row of spines of every colour and height, for a bookshelf (storage.ts), a book
// stack and a desk's corner. A book's a box of linen-bound boards, dyed.
import { box } from "./kit"

const SPINES = ["#6e2a24", "#2e4468", "#4a6230", "#5a3a24", "#a8862e", "#4e2e5c", "#26221e", "#9a5226"]
const bound = SPINES.map(c => art.material({ matter: "cellulose", base: [c, c] }))

/** A shelf's row of books standing from `y`, along x from 2 to 14; `row` shifts which colours and heights come where. */
export function BOOKS(y: number, row: number): Shape[] {
    const out: Shape[] = []
    let x = 2
    for (let k = 0; x < 14; k++) {
        const wide = 1 + ((k + row) % 3 === 0 ? 1 : 0), tall = 3 + ((k * 7 + row * 3) % 3) * 0.5
        out.push(box([x + wide / 2, y + tall / 2, 8.5], [wide, tall, 13], bound[(k + row * 3) % bound.length]!))
        x += wide
    }
    return out
}
