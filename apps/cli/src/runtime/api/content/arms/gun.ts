import { burstOf, shotOf, type BurstRow, type ShotRow } from "./burst"
import { checks } from "./checks"

/** How a gun works (arms::Action, in its order): what a press does, and what's done between shots. */
export const ACTIONS = ["single", "bolt", "lever", "pump", "revolver", "semi", "burst", "auto", "draw"] as const
const LOADS = ["whole", "each"] as const

/** A gun: what it fires, how it works, how many it holds. */
export type GunRow = {
    /** The item it's loaded with. */
    readonly round: string
    readonly shot: ShotRow
    /** Its place in ACTIONS. */
    readonly action: number
    /** Shots a second at most. */
    readonly rate: number
    /** Shots a press fires, for a burst. */
    readonly burst: number
    /** Shots each round fires (a shotgun's pellets). */
    readonly pellets: number
    /** Degrees each strays at most from where it's aimed, down its sights. */
    readonly spread: number
    readonly magazine: number
    /** s to load it again: the whole magazine, or each round. */
    readonly reload: number
    readonly each: boolean
    readonly kg: number
    /** How much nearer things are down its sights. */
    readonly zoom: number
    /** s its barrels take to come up to speed. */
    readonly spin: number
    /** s to draw it, for a bow. */
    readonly draw: number
    /** What it fires goes off where it lands; null: it's only a shot. */
    readonly bursts: BurstRow | null
    /** What it fires is left where it lands, mostly whole: an arrow. */
    readonly sticks: boolean
    readonly recoilless: boolean
    /** The effects it plays in place of its plain flash and spark (sprint 184): each an effect's name, or null. */
    readonly effects: { readonly muzzle: string | null; readonly tracer: string | null; readonly impact: string | null }
    /** What it sounds like firing: a mod's sound as declared ("arms:m1911"), its media's name once sealed; null: silent. */
    readonly sound: string | null
    /** What it sounds like being loaded, heard from the player: a mod's sound, as `sound`; null: silent. */
    readonly reloadSound: string | null
}

/** A gun as a mod writes it, checked. */
export function gunOf(name: string, v: unknown): GunRow {
    const gun = checks.object(name, "gun", v)
    const get = (field: string): unknown => Reflect.get(gun, field)
    if (get("auto") !== undefined) throw checks.invalid(name, 'gun.auto is gun.action now: "auto", "semi", "bolt"...')
    const action = checks.oneOf(name, "gun.action", get("action") ?? "semi", ACTIONS)
    const only = (field: string, of: readonly string[]) => {
        if (get(field) !== undefined && !of.includes(action)) throw checks.invalid(name, `gun.${field} is for a gun whose action is ${of.join(" or ")}`)
    }
    only("burst", ["burst"])
    only("spin", ["auto"])
    only("draw", ["draw"])
    const bow = action === "draw"
    return {
        round: checks.item(name, "gun.round", get("round"), "the item it's loaded with"),
        shot: shotOf(name, "gun", gun),
        action: ACTIONS.indexOf(action),
        rate: checks.within(name, "gun.rate", get("rate"), 0.05, 100),
        burst: action === "burst" ? checks.whole(name, "gun.burst", get("burst") ?? 3) : 1,
        pellets: checks.whole(name, "gun.pellets", get("pellets") ?? 1),
        spread: checks.within(name, "gun.spread", get("spread") ?? 0, 0, 45),
        magazine: checks.whole(name, "gun.magazine", get("magazine") ?? (bow ? 1 : undefined)),
        reload: checks.within(name, "gun.reload", get("reload") ?? (bow ? 0 : undefined), 0, 60),
        each: checks.oneOf(name, "gun.loads", get("loads") ?? "whole", LOADS) === "each",
        kg: checks.within(name, "gun.kg", get("kg"), 0.05, 100),
        zoom: checks.within(name, "gun.zoom", get("zoom") ?? 1.33, 1, 12),
        spin: checks.within(name, "gun.spin", get("spin") ?? 0, 0, 5),
        draw: bow ? checks.within(name, "gun.draw", get("draw"), 0.05, 10) : 0,
        bursts: get("bursts") === undefined ? null : burstOf(name, "gun.bursts", get("bursts")),
        sticks: checks.flag(name, "gun.sticks", get("sticks")),
        recoilless: checks.flag(name, "gun.recoilless", get("recoilless")),
        effects: effectsOf(name, get("effects")),
        sound: checks.sound(name, "gun.sound", get("sound")),
        reloadSound: checks.sound(name, "gun.reloadSound", get("reloadSound")),
    }
}

function effectsOf(name: string, v: unknown): GunRow["effects"] {
    if (v === undefined) return { muzzle: null, tracer: null, impact: null }
    const e = checks.object(name, "gun.effects", v)
    const one = (field: "muzzle" | "tracer" | "impact") => checks.effect(name, `gun.effects.${field}`, Reflect.get(e, field))
    return { muzzle: one("muzzle"), tracer: one("tracer"), impact: one("impact") }
}
