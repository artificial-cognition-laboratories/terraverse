import { err } from "../../../errors"
import type { ChannelT } from "../../channel"
import { Call } from "../../wire"
import { checks } from "../checks"
import type { Disposer } from "../handlers"
import type { GuardsT } from "./guards"
import { lay } from "../shape/lay"
import { quarters } from "../shape/quarters"
import { forms, type Axis, type Form, type Laying } from "../shape/forms"
import type { Node } from "../shape"

type Vec3 = readonly [number, number, number]
type Area = { readonly min: Vec3; readonly max: Vec3 }

/** A build as data (world.copy): its size, the blocks in it by name, and each cell (base64). Keep it in a store. */
export type Structure = { readonly size: Vec3; readonly palette: readonly string[]; readonly cells: string }

// windows a load waits for its land before it gives up: a minute at 10 a second
const LOAD_WINDOWS = 600

/**
 * Blocks — a world's blocks as mods read and build them: `world.get`, `set`, `fill`, `replace`,
 * `find`, `load` and `guard`. Each call names its world, and the engine refuses a place on
 * another (WRONG_WORLD), land nobody has made (NOT_MADE) and more than 64³ at once.
 */
/** How a block's set: a stock form (stairs, a slab, a pane) turned to face a side, or quarters of its own; else whole. A block with a grain (a log) runs along `axis`. */
export type Setting = Form | Laying

/**
 * `shape`: the node behind a shape handle (the `shape` global's), for `lay`.
 */
export function Blocks(opts: { channel: ChannelT; guards: GuardsT; shape: (v: unknown, at: string) => Node }) {
    // loads waiting for their land: asked after each window until it's made
    let loading: { world: string; box: readonly number[]; left: number; resolve: () => void; reject: (e: unknown) => void }[] = []

    function of(world: string) {
        return {
            get(pos: unknown): string {
                const p = checks.vec3(pos)
                const name = opts.channel.ask(Call["world.get"], world, ...p)
                if (name === null || name === undefined) throw err("NOT_MADE", { detail: `${JSON.stringify(p)} on ${world}: load it first` })
                if (typeof name !== "string") throw err("PROTOCOL", { detail: "world.get didn't answer a name" })
                return name
            },
            copy(area: Area): Structure {
                const json = opts.channel.ask(Call["world.copy"], world, ...checks.area(area))
                if (typeof json !== "string") throw err("PROTOCOL", { detail: "world.copy didn't answer a structure" })
                const s: Structure = JSON.parse(json)
                return Object.freeze({ size: Object.freeze(s.size), palette: Object.freeze(s.palette), cells: s.cells })
            },
            /** Its least corner at `at`. `air: "keep"` leaves what's there where the structure has air. */
            paste(structure: unknown, at: unknown, e?: { air?: "keep" | "replace"; rotate?: number }): void {
                if (typeof structure === "string") checks.unwired("pasting a structure a mod ships (assets/structures/)")
                if (e?.rotate !== undefined && e.rotate % 360 !== 0) checks.unwired("pasting a structure turned")
                const data = checks.data(structure, "a structure")
                opts.channel.ask(Call["world.paste"], world, ...checks.vec3(at), data, e?.air === "keep")
            },
            set(pos: unknown, block: unknown, e?: Setting): void {
                opts.channel.ask(Call["world.set"], world, ...checks.vec3(pos), checks.block(block), wired(e), grain(e))
            },
            fill(area: Area, block: unknown, e?: Setting): void {
                opts.channel.ask(Call["world.fill"], world, ...checks.area(area), checks.block(block), wired(e), grain(e))
            },
            /**
             * A shape (the `shape` global's, in sixteenths) laid with its origin at a node's least corner: each node it
             * fills some of set to its block, cut to what it fills. `block`: what parts not made of art.block are.
             */
            lay(shape: unknown, at: unknown, e?: { block?: unknown }): void {
                const n = opts.shape(shape, "world.lay's shape")
                const [ox, oy, oz] = checks.vec3(at)
                const block = e?.block === undefined ? null : checks.block(e.block)
                for (const l of lay.nodes(n, block))
                    opts.channel.ask(Call["world.set"], world, ox + l.at[0], oy + l.at[1], oz + l.at[2], l.block, wired({ quarters: l.quarters }))
            },
            replace(area: Area, from: unknown, to: unknown): void {
                opts.channel.ask(Call["world.replace"], world, ...checks.area(area), checks.block(from), checks.block(to))
            },
            find(area: Area, block: unknown): readonly Vec3[] {
                const flat = opts.channel.ask(Call["world.find"], world, ...checks.area(area), checks.block(block))
                if (!Array.isArray(flat) || flat.length % 3 !== 0) throw err("PROTOCOL", { detail: "world.find didn't answer positions" })
                const out: Vec3[] = []
                for (let i = 0; i < flat.length; i += 3) out.push(Object.freeze([Number(flat[i]), Number(flat[i + 1]), Number(flat[i + 2])] as const))
                return Object.freeze(out)
            },
            /** Have the land over an area made, if it isn't. Resolves once it is. */
            async load(area: Area): Promise<void> {
                const box = checks.area(area)
                await opts.channel.ready()
                if (opts.channel.ask(Call["world.made"], world, ...box) === true) return
                opts.channel.tell(Call["world.emerge"], world, ...box)
                return new Promise<void>((resolve, reject) => {
                    loading.push({ world: world, box: box, left: LOAD_WINDOWS, resolve: resolve, reject: reject })
                })
            },
            guard(area: Area, rule: unknown): Disposer {
                return opts.guards.add(world, area, rule)
            },
        }
    }

    /** Inside a window: settle the loads whose land is made now. */
    function step(): void {
        const still: typeof loading = []
        for (const l of loading) {
            if (opts.channel.ask(Call["world.made"], l.world, ...l.box) === true) l.resolve()
            else if (--l.left <= 0) l.reject(err("NOT_MADE", { detail: `the land over ${JSON.stringify(l.box)} on ${l.world} wasn't made in a minute` }))
            else {
                // asked again while it isn't: the engine's emerge queue is bounded and turns away what doesn't fit,
                // so a large area asked for once is only partly made, and the rest never would be
                opts.channel.tell(Call["world.emerge"], l.world, ...l.box)
                still.push(l)
            }
        }
        loading = still
    }

    return { of: of, step: step }
}

export type BlocksT = ReturnType<typeof Blocks>

/** A setting as the wire carries it: its shape, or nil for a whole block. */
// the way its grain runs, for the engine: nil when it's not said (standing, as a block comes)
function grain(e: Setting | undefined): Axis | null {
    const a = e?.axis
    if (a === undefined) return null
    if (a !== "x" && a !== "y" && a !== "z") throw err("ARGUMENT_INVALID", { detail: `a block's axis is x, y or z, not ${JSON.stringify(a)}` })
    return a
}

function wired(e: Setting | undefined): string | null {
    if (e?.quarters !== undefined && (typeof e.quarters !== "bigint" || e.quarters < 0n || e.quarters > quarters.WHOLE))
        throw err("ARGUMENT_INVALID", { detail: "a block's quarters are 64 bits, x + 4z + 16y" })
    const q = forms.quarters(e)
    return q === quarters.WHOLE ? null : quarters.wire(q)
}
