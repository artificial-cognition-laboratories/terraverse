// How a weapon's declared: its body and its parts that move, drawn in centimetres (draw.ts), how it's held, and what it is.
import { all, at, GRAIN, high, type P } from "./draw"
import { impact, muzzleFlash, tracer } from "./effects"

/** A part that moves: its shape at rest, and how far it goes (cm, degrees). */
export type Moving = {
    readonly shape: Shape
    readonly by?: readonly [number, number, number?]
    readonly about?: readonly [number, number, number?]
    readonly turn?: MovingDef["turn"]
}

export type Weapon = {
    /** What players see it called. */
    readonly called: string
    readonly body: Shape
    readonly moving?: Partial<Record<MovingPart, Moving>>
    /** The right hand, the left, and how high its sights are. */
    readonly hold: { readonly carry: "pistol" | "long"; readonly grip: P; readonly support?: P; readonly sight: number }
    readonly gun: GunDef
}

const vec = (p: readonly [number, number, number?]) => at(p[0], p[1], p[2])

/** What's thrown itself (a throwing axe): it's its own round, so they stack, and it's found where it lands. */
export function thrown(name: string, w: Omit<Weapon, "gun"> & { readonly gun: Omit<GunDef, "round"> }) {
    return gun(name, { ...w, gun: { ...w.gun, round: `arms:${name}` } }, { tool: false })
}

/** A gun, its plain flash, tracer and spark over any it gives. */
export function gun(name: string, w: Weapon, as: { readonly tool?: boolean } = {}) {
    const moving = Object.entries(w.moving ?? {}) as [MovingPart, Moving][]
    const whole = all(w.body, ...moving.map(([, m]) => m.shape))
    return content.items.create(`arms:${name}`, {
        ...as,
        description: w.called,
        shape: w.body,
        icon: art.icon(whole.turn(w.hold.carry === "long" ? 30 : 0), { size: 64 }),
        grain: GRAIN,
        hold: { carry: w.hold.carry, grip: at(...w.hold.grip), support: w.hold.support && at(...w.hold.support), sight: high(w.hold.sight) },
        moving: moving.length === 0 ? undefined : Object.fromEntries(moving.map(([part, m]) => [part, {
            shape: m.shape, turn: m.turn, by: m.by && vec(m.by), about: m.about && vec(m.about),
        }])),
        gun: { ...w.gun, effects: { muzzle: muzzleFlash.name, tracer: tracer.name, impact: impact.name, ...w.gun.effects } },
    })
}
