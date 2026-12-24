import { err } from "../../../errors"
import type { ManifestMod } from "../../../terra"
import type { ShapesT } from "../shape"
import type { BlockRow } from "./blocks"

/** The ways a connecting block joins, a bit each: toward +z, +x, −z, −x in the node's frame (z away, as 4dir faces). */
export const WAYS = 4

/**
 * Connected — blocks that join their neighbours (sprint 201): a fence, a wall, a pane, bars. Each is a post (its
 * shape) and an arm (`side`, drawn reaching to the shape's back, z 0), and is drawn sixteen ways, its arm turned toward
 * each neighbour it joins: one of its own group (`to`), a block that names the group without a side of its own (a
 * gate), or a whole solid block. The engine swaps between them as what's round it changes; every way but the post
 * alone is hidden and gives the block.
 */
export function Connected(opts: { shapes: ShapesT; drawn: (mod: ManifestMod, row: BlockRow, shape: unknown) => BlockRow }) {
    /** The group a block's `connects` names. */
    function group(name: string, connects: unknown): string {
        if (typeof connects !== "object" || connects === null) throw err("ARGUMENT_INVALID", { detail: `${name}: connects is { to, side? }` })
        const to: unknown = Reflect.get(connects, "to")
        if (typeof to !== "string" || !/^[a-z0-9_]+$/.test(to)) throw err("ARGUMENT_INVALID", { detail: `${name}: connects.to is a group's name, lower_case: "fence"` })
        return to
    }

    /** A block that joins: its sixteen ways, the first the block itself, each knowing its group and the rest. */
    function rows(mod: ManifestMod, row: BlockRow, shape: unknown, connects: unknown): BlockRow[] {
        const to = group(row.name, connects)
        const side: unknown = Reflect.get(connects as object, "side")
        const post = opts.shapes.handle(opts.shapes.of(shape, `${row.name}'s shape`))
        const arm = opts.shapes.handle(opts.shapes.of(side, `${row.name}'s connects.side`))
        const names = Array.from({ length: 1 << WAYS }, (_, mask) => mask === 0 ? row.name : `${row.name}__c${mask}`)
        return names.map((name, mask) => {
            // each arm turned as 4dir turns a block a quarter: from +z (its back) to +x, −z, −x
            const arms = Array.from({ length: WAYS }, (_, way) => way).filter(way => mask & (1 << way)).map(way => arm.turn([0, -90 * way, 0], [8, 8, 8]))
            const drawn = opts.drawn(mod, { ...row, name: name }, mask === 0 ? post : opts.shapes.api.union(post, ...arms))
            return { ...drawn, connects: { to: to, ways: names }, ...(mask === 0 ? {} : { twinOf: row.name }) }
        })
    }

    /** How it's shown in the inventory: a run of it, joined ahead and behind. */
    function shown(row: string, shape: unknown, connects: unknown): unknown {
        const arm = opts.shapes.handle(opts.shapes.of(Reflect.get(connects as object, "side"), `${row}'s connects.side`))
        return opts.shapes.api.union(shape, arm, arm.turn([0, 180, 0], [8, 8, 8]))
    }

    return { group: group, rows: rows, shown: shown }
}
