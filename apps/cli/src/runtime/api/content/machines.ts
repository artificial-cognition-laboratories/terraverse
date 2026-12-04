import type { ShapesT } from "../shape"
import { reader } from "../read"
import type { ItemsT } from "./items"

type P3 = readonly [number, number, number]

/** A machine as the engine is sent it: its parts by their grids' corners, its joints between them by place in the list. The first is its root. */
export type DesignRow = {
    readonly parts: readonly { readonly item: string; readonly corner: P3 }[]
    readonly joints: readonly { readonly from: number; readonly to: number; readonly joint: string; readonly at: P3; readonly axis: P3; readonly travel: string; readonly firmness: string; readonly control: { readonly by: string; readonly degrees: number } | null }[]
}

const read = reader("MACHINE_INVALID")
const REACH = 256
const HELD = 64 // the most a held thing is on a side (art's voxels, the engine's MAX_SIDE)
// the engine's (piece::JOINTS, TRAVELS, FIRMNESSES): it refuses what it doesn't have
const JOINTS = { fixed: "fixed", free: "rotary", hinge: "hinge", steered: "steers", driven: "driven", "steered-driven": "steers_driven", sprung: "sprung", control: "control" } as const
const STICKS = ["pitch", "roll", "yaw"] as const
const MOST_DEGREES = 60 // piece::MOST_DEGREES
const TRAVELS = ["short", "medium", "long"] as const
const FIRMNESSES = ["soft", "medium", "firm"] as const
const AXES = { x: [1, 0, 0], y: [0, 1, 0], z: [0, 0, 1] } as const

/** Machines — parts set where they go and joined: placed from the creative menu whole. */
export function Machines(opts: { items: ItemsT; shapes: ShapesT }) {
    function create(name: unknown, def: unknown): { readonly name: string } {
        const said = String(name)
        const d = read.only(def, `${said}: a machine`, ["description", "icon", "parts", "joints"])
        const placed = read.object(d.parts, `${said}: parts is { frame: { part, at? }, … }, the first its root`)
        const names = Object.keys(placed)
        if (names.length === 0) throw read.invalid(`${said}: a machine has a part`)
        const parts = names.map(id => {
            const p = read.only(placed[id], `${said}: parts.${id}`, ["part", "at"])
            const at = p.at === undefined ? [0, 0, 0] as const : read.vec(p.at, `parts.${id}.at`, REACH)
            if (!at.every(Number.isInteger)) throw read.invalid(`${said}: parts.${id}.at is whole sixteenths, as its cells are`)
            const of = opts.items.partOf(p.part)
            if (!of) throw read.invalid(`${said}: parts.${id}.part is what content.parts.create returned`)
            const o = of.origin
            return { item: of.name, at: at, shape: of.shape, corner: [at[0] + o[0], at[1] + o[1], at[2] + o[2]] as const }
        })
        const index = (v: unknown, at: string) => {
            const i = names.indexOf(String(v))
            if (i < 0) throw read.invalid(`${said}: ${at} is one of its parts (${names.join(", ")}), not ${JSON.stringify(v)}`)
            return i
        }
        if (!Array.isArray(d.joints ?? [])) throw read.invalid(`${said}: joints is a list`)
        const joints = ((d.joints ?? []) as unknown[]).map((v, i) => {
            const at = `joints[${i}]`
            const j = read.only(v, `${said}: ${at}`, ["from", "to", "joint", "at", "axis", "spring", "control"])
            const from = index(j.from, `${at}.from`), to = index(j.to, `${at}.to`)
            if (from === to) throw read.invalid(`${said}: ${at} joins ${names[from]} to itself`)
            const kind = read.oneOf(j.joint, `${at}.joint`, Object.keys(JOINTS) as (keyof typeof JOINTS)[])
            if (j.spring !== undefined && kind !== "sprung") throw read.invalid(`${said}: ${at}.spring: only a sprung joint has one`)
            const s = j.spring === undefined ? {} : read.only(j.spring, `${said}: ${at}.spring`, ["travel", "firmness"])
            if ((j.control === undefined) !== (kind !== "control")) throw read.invalid(`${said}: ${at}.control: a control joint has one, and only it`)
            const c = j.control === undefined ? null : read.only(j.control, `${said}: ${at}.control`, ["by", "degrees"])
            return {
                from: from, to: to, joint: JOINTS[kind],
                // about the joined part's own origin: a wheel's drawn round its axle
                at: j.at === undefined ? parts[to]!.at : read.vec(j.at, `${at}.at`, REACH),
                axis: AXES[read.oneOf(j.axis ?? "z", `${at}.axis`, ["x", "y", "z"] as const)],
                travel: read.oneOf(s.travel ?? "medium", `${at}.spring.travel`, TRAVELS),
                firmness: read.oneOf(s.firmness ?? "medium", `${at}.spring.firmness`, FIRMNESSES),
                control: c && {
                    by: read.oneOf(c.by, `${at}.control.by`, STICKS),
                    degrees: read.number(c.degrees, `${at}.control.degrees`, -MOST_DEGREES, MOST_DEGREES),
                },
            }
        })
        // what isn't joined would ride the root silently: said instead
        const reached = new Set([0])
        for (let grew = true; grew;) {
            grew = false
            for (const j of joints) if (reached.has(j.from) !== reached.has(j.to)) { reached.add(j.from).add(j.to); grew = true }
        }
        const loose = names.filter((_, i) => !reached.has(i))
        if (loose.length) throw read.invalid(`${said}: nothing joins ${loose.join(", ")} to ${names[0]}`)
        const whole = opts.shapes.api.union(...parts.map(p => opts.shapes.handle(p.shape).move([...p.at])))
        // held, a model of it if it's too big to hold (an aircraft); placed, it's whole
        const held = opts.shapes.fitted(whole, HELD - 1)
        return opts.items.declare(name, { description: d.description, shape: whole, held: held, icon: d.icon, view: "iso" }, () => ({
            part: null, design: { parts: parts.map(p => ({ item: p.item, corner: p.corner })), joints: joints },
        }))
    }

    return { create: create }
}

export type MachinesT = ReturnType<typeof Machines>
