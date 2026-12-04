import type { MaterialsT } from "../art/material"
import { reader } from "../read"
import { node, type Node } from "./node"
import type { Turn, V3 } from "./vec"

const read = reader("SHAPE_INVALID")
const REACH = 256          // sixteenths: nothing hand-sized is more than 16 m from its origin
const AXES = { x: 0, y: 1, z: 2 } as const

/** What a mod holds: a shape, and the ways to make another from it. */
export type ShapeHandle = {
    cut(other: unknown): ShapeHandle
    and(other: unknown): ShapeHandle
    turn(deg: unknown, about?: unknown): ShapeHandle
    move(by: unknown): ShapeHandle
}

/**
 * Shapes — the `shape` global: solids in sixteenths of a metre, each part of a material.
 * Arguments are checked here, into nodes; a handle is only ever one we made.
 */
export function Shapes(opts: { materials: MaterialsT }) {
    const known = new WeakMap<object, Node>()

    function handle(n: Node): ShapeHandle {
        const h: ShapeHandle = Object.freeze({
            cut: (other: unknown) => handle(node.cut(n, of(other, "cut's argument"))),
            and: (other: unknown) => handle(node.and(n, of(other, "and's argument"))),
            turn: (deg: unknown, about?: unknown) => handle(node.turn(n, turn(deg, "turn's degrees"), about === undefined ? [8, 8, 0] : read.vec(about, "turn's about", REACH))),
            move: (by: unknown) => handle(node.move(n, read.vec(by, "move's argument", REACH))),
        })
        known.set(h, n)
        return h
    }

    /** The node behind a handle, or SHAPE_INVALID saying where one was expected. */
    function of(v: unknown, at: string): Node {
        const n = typeof v === "object" && v !== null ? known.get(v) : undefined
        if (!n) throw read.invalid(`${at} is a shape (what shape.box, shape.union… return)`)
        return n
    }

    // each primitive: its definition read into a node
    const def = (v: unknown, what: string, keys: readonly string[]) => {
        const d = read.object(v, `shape.${what} takes { ${keys.join(", ")} }`)
        for (const k of Object.keys(d)) if (!keys.includes(k)) throw read.invalid(`shape.${what} has no ${k}: it takes ${keys.join(", ")}`)
        return d
    }
    const mat = (v: unknown, what: string) => opts.materials.of(v, read.invalid, `shape.${what}'s material`)
    const size = (v: unknown, at: string) => read.number(v, at, 0.05, REACH)
    const optTurn = (v: unknown, at: string) => v === undefined ? null : turn(v, at)

    const api = Object.freeze({
        box(v: unknown): ShapeHandle {
            const d = def(v, "box", ["at", "size", "bevel", "rotate", "material"])
            const s = read.vec(d.size, "box.size", REACH)
            if (s.some(c => c <= 0)) throw read.invalid(`box.size is above 0 on every side: [w, h, depth]`)
            const bevel = read.number(d.bevel ?? 0, "box.bevel", 0, Math.min(...s) / 2)
            return handle(node.box({ at: read.vec(d.at, "box.at", REACH), size: s, bevel: bevel, turn: optTurn(d.rotate, "box.rotate"), mat: mat(d.material, "box") }))
        },
        capsule(v: unknown): ShapeHandle {
            const d = def(v, "capsule", ["from", "to", "r", "r2", "material"])
            const from = read.vec(d.from, "capsule.from", REACH), to = read.vec(d.to, "capsule.to", REACH)
            if (from.every((c, i) => c === to[i])) throw read.invalid("capsule.from and capsule.to are the same point: a rod needs a length")
            const r = size(d.r, "capsule.r")
            return handle(node.capsule({ from: from, to: to, r: r, r2: d.r2 === undefined ? r : size(d.r2, "capsule.r2"), mat: mat(d.material, "capsule") }))
        },
        cylinder(v: unknown): ShapeHandle {
            const d = def(v, "cylinder", ["at", "r", "h", "axis", "rotate", "material"])
            const axis = AXES[read.oneOf(d.axis ?? "z", "cylinder.axis", ["x", "y", "z"] as const)]
            return handle(node.cylinder({ at: read.vec(d.at, "cylinder.at", REACH), r: size(d.r, "cylinder.r"), h: size(d.h, "cylinder.h"), axis: axis, turn: optTurn(d.rotate, "cylinder.rotate"), mat: mat(d.material, "cylinder") }))
        },
        sphere(v: unknown): ShapeHandle {
            const d = def(v, "sphere", ["at", "r", "material"])
            return handle(node.sphere({ at: read.vec(d.at, "sphere.at", REACH), r: size(d.r, "sphere.r"), mat: mat(d.material, "sphere") }))
        },
        arc(v: unknown): ShapeHandle {
            const d = def(v, "arc", ["at", "radius", "r", "from", "to", "taper", "depth", "material"])
            const from = read.number(d.from, "arc.from", -720, 720), to = read.number(d.to, "arc.to", -720, 720)
            if (from === to) throw read.invalid("arc.from and arc.to are the same angle: the arc has no length")
            return handle(node.arc({
                at: read.vec(d.at, "arc.at", REACH), radius: size(d.radius, "arc.radius"), r: size(d.r, "arc.r"), from: from, to: to,
                taper: read.number(d.taper ?? 0, "arc.taper", 0, 1), depth: read.number(d.depth ?? 1, "arc.depth", 0.1, 4), mat: mat(d.material, "arc"),
            }))
        },
        prism(v: unknown): ShapeHandle {
            const d = def(v, "prism", ["points", "depth", "bevel", "z", "material"])
            if (!Array.isArray(d.points) || d.points.length < 3) throw read.invalid("prism.points is 3 or more [x, y] points, in order round the outline")
            const points = d.points.map((p: unknown, i) => {
                const q = read.vec(p, `prism.points[${i}]`, REACH)
                return [q[0], q[1]] as const
            })
            const depth = size(d.depth, "prism.depth")
            return handle(node.prism({ points: points, depth: depth, bevel: read.number(d.bevel ?? 0, "prism.bevel", 0, depth / 2), z: read.number(d.z ?? 0, "prism.z", -REACH, REACH), mat: mat(d.material, "prism") }))
        },
        union(...parts: unknown[]): ShapeHandle {
            if (parts.length === 0) throw read.invalid("shape.union takes one or more shapes")
            return handle(node.union(parts.map((p, i) => of(p, `union's shape ${i}`))))
        },
        blend(k: unknown, ...parts: unknown[]): ShapeHandle {
            if (parts.length === 0) throw read.invalid("shape.blend takes how far they melt together, then one or more shapes")
            return handle(node.blend(read.number(k, "blend's distance", 0.01, 16), parts.map((p, i) => of(p, `blend's shape ${i}`))))
        },
    })

    /** Fitted within `side` sixteenths, scaled about its origin, if it's bigger: a model of it. */
    function fitted(v: unknown, side: number): ShapeHandle {
        const n = of(v, "a shape to fit")
        const most = Math.max(...[0, 1, 2].map(i => n.bounds.hi[i]! - n.bounds.lo[i]!))
        return handle(most <= side ? n : node.scale(n, side / most))
    }

    return { api: api, of: of, handle: handle, fitted: fitted }
}

export type ShapesT = ReturnType<typeof Shapes>

function turn(v: unknown, at: string): Turn {
    if (typeof v === "number") return read.number(v, at, -720, 720)
    return read.vec(v, at, 720) satisfies V3
}
