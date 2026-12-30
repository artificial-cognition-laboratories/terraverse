import { burstOf, type BurstRow } from "./burst"
import { checks } from "./checks"
import { gunOf, type GunRow } from "./gun"

// What an item or a block is as arms (sprint 154): the numbers a mod gives the engine's mechanisms, checked
// into rows the engine reads. A shot is a mass at a speed, slowed by the air: a bullet, a pellet, a fragment.

/** A grenade: thrown, it goes off after its fuse, or on the first thing it touches. */
export type GrenadeRow = {
    /** s from its throw */
    readonly fuse: number
    /** m/s it's thrown at */
    readonly throw: number
    readonly strikes: boolean
    readonly burst: BurstRow
}

/** A spout (sprint 189): a stream of one substance, poured while it's held, landing as the world's matter. */
export type SpoutRow = {
    /** The substance it pours: "water", "basalt" (lava when hot). */
    readonly matter: string
    readonly kelvin: number
    /** Drops a second, and litres in each. */
    readonly rate: number
    readonly litres: number
    /** m/s each leaves at, and degrees it strays at most. */
    readonly speed: number
    readonly spread: number
    /** Litres it holds. */
    readonly tank: number
    /** The effect each drop plays from the muzzle; null for none. */
    readonly effect: string | null
}

/** A detonator: sets off the charges its holder placed within range (m). */
export type DetonatorRow = { readonly range: number }

/** A charge: a block that goes off, when it's set off. */
export type ChargeRow = BurstRow

/** The arms an item declares: each null when it isn't that. */
export type ItemArms = { readonly gun: GunRow | null; readonly grenade: GrenadeRow | null; readonly detonator: DetonatorRow | null; readonly spout: SpoutRow | null }

export const arms = {
    /** What `def` says it is as arms; refused, naming the field, when a number isn't one. */
    item(name: string, def: object): ItemArms {
        const read = <T>(field: string, of: (v: unknown) => T): T | null => {
            const v: unknown = Reflect.get(def, field)
            return v === undefined ? null : of(v)
        }
        const out: ItemArms = {
            gun: read("gun", v => gunOf(name, v)),
            grenade: read("grenade", v => grenadeOf(name, v)),
            detonator: read("detonator", v => ({ range: checks.positive(name, "detonator.range", Reflect.get(checks.object(name, "detonator", v), "range")) })),
            spout: read("spout", v => spoutOf(name, v)),
        }
        if ([out.gun, out.grenade, out.detonator, out.spout].filter(a => a !== null).length > 1)
            throw checks.invalid(name, "an item is one of a gun, a grenade, a detonator or a spout")
        if (Reflect.get(def, "form") !== undefined && (out.gun || out.grenade || out.detonator || out.spout))
            throw checks.invalid(name, "a hand tool of a form isn't arms too")
        return out
    },
    /** What a block's `charge` says; null when it has none. */
    charge(name: string, def: object): ChargeRow | null {
        const charge: unknown = Reflect.get(def, "charge")
        if (charge === undefined) return null
        checks.positive(name, "charge.joules", Reflect.get(checks.object(name, "charge", charge), "joules"))
        return burstOf(name, "charge", charge)
    },
    /** A gun, a grenade or a burst with each sound it names as its media's name (`sound` throws for one that isn't). */
    heard: {
        gun: (g: GunRow, sound: Sound): GunRow => ({ ...g, sound: sound(g.sound), reloadSound: sound(g.reloadSound), bursts: g.bursts && arms.heard.burst(g.bursts, sound) }),
        grenade: (g: GrenadeRow, sound: Sound): GrenadeRow => ({ ...g, burst: arms.heard.burst(g.burst, sound) }),
        burst: (b: BurstRow, sound: Sound): BurstRow => ({ ...b, sound: sound(b.sound) }),
    },
}
type Sound = (name: string | null) => string | null

function grenadeOf(name: string, v: unknown): GrenadeRow {
    const grenade = checks.object(name, "grenade", v)
    return {
        fuse: checks.within(name, "grenade.fuse", Reflect.get(grenade, "fuse"), 0, 60),
        throw: checks.positive(name, "grenade.throw", Reflect.get(grenade, "throw")),
        strikes: checks.flag(name, "grenade.strikes", Reflect.get(grenade, "strikes")),
        burst: burstOf(name, "grenade", v),
    }
}

function spoutOf(name: string, v: unknown): SpoutRow {
    const spout = checks.object(name, "spout", v)
    const matter: unknown = Reflect.get(spout, "matter")
    if (typeof matter !== "string" || matter === "") throw checks.invalid(name, "spout.matter is the substance it pours")
    const litres = checks.within(name, "spout.litres", Reflect.get(spout, "litres"), 0.001, 10)
    const tank = checks.within(name, "spout.tank", Reflect.get(spout, "tank"), 0.001, 1000)
    if (tank < litres) throw checks.invalid(name, "its tank holds a drop at least")
    return {
        matter: matter,
        kelvin: checks.within(name, "spout.kelvin", Reflect.get(spout, "kelvin") ?? 293, 1, 4000),
        rate: checks.within(name, "spout.rate", Reflect.get(spout, "rate"), 0.1, 60),
        litres: litres,
        speed: checks.within(name, "spout.speed", Reflect.get(spout, "speed"), 0.1, 200),
        spread: checks.within(name, "spout.spread", Reflect.get(spout, "spread") ?? 0, 0, 45),
        tank: tank,
        effect: checks.effect(name, "spout.effect", Reflect.get(spout, "effect")),
    }
}
