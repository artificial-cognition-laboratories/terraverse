import { err } from "../../../errors"
import type { ChannelT } from "../../channel"
import { Call } from "../../wire"
import { checks } from "../checks"
import type { Disposer } from "../handlers"
import type { GuardsT } from "./guards"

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
export function Blocks(opts: { channel: ChannelT; guards: GuardsT }) {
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
            set(pos: unknown, block: unknown): void {
                opts.channel.ask(Call["world.set"], world, ...checks.vec3(pos), checks.block(block))
            },
            fill(area: Area, block: unknown): void {
                opts.channel.ask(Call["world.fill"], world, ...checks.area(area), checks.block(block))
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
