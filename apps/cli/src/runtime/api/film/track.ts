import { err } from "../../../errors"

export type Vec3 = readonly [number, number, number]
/**
 * A place in a shot: a point of its set by name, one of its cast by name, or [x, y, z] from the set's origin;
 * or one of those and an offset from it.
 */
export type Spot = string | Vec3 | { readonly at: string | Vec3; readonly off: Vec3 }
export const EASES = ["linear", "in", "out", "inOut"] as const
export type Ease = (typeof EASES)[number]
type Span = number | readonly [number, number]

/** How it's seen, whatever the move. */
export type Lens = {
    /** mm of a full frame: 18 wide, 35 as the eye takes it in, 85 a portrait, 200 far off. Two: a zoom. Default 35. */
    lens?: Span
    /** Degrees, clockwise. */
    roll?: Span
    ease?: Ease
    /** Held in a hand: 0 a tripod (default), 1 someone walking. */
    shake?: number
    /** Its places' heights are over the land under each, rather than the set's origin. */
    ground?: boolean
    /** f-number: 1.4 throws what's behind out of focus, none keeps everything sharp. Filmed only. */
    aperture?: number
    /** Blocks to what's sharp. Default: what it looks at. */
    focus?: number
}

/** A shot's camera, as plain data: what every move comes to. */
export type Track = {
    readonly places: readonly Spot[]
    readonly looks: readonly Spot[]
    readonly ease: Ease
    readonly lens: readonly [number, number]
    readonly roll: readonly [number, number]
    readonly shake: number
    readonly lag: number
    readonly ground: boolean
    readonly aperture: number
    readonly focus: number
}

const LENS = ["lens", "roll", "ease", "shake", "ground", "aperture", "focus"]

/** The moves a camera makes: the `camera` global. Each is a Track; what one can't say, `camera.path` can. */
export const camera = Object.freeze({
    /** It stands still. */
    hold(e: { at: Spot; look: Spot } & Lens): Track {
        fields(e, "camera.hold", ["at", "look"])
        return track("camera.hold", [e.at], [e.look], e, "linear")
    },
    /** From one place to another, looking at one thing, or from one thing to another. */
    dolly(e: { from: Spot; to: Spot; look: Spot | readonly [Spot, Spot] } & Lens): Track {
        fields(e, "camera.dolly", ["from", "to", "look"])
        return track("camera.dolly", [e.from, e.to], looks(e.look), e, "inOut")
    },
    /** Through each place in turn, at an even pace, its look going through each of its own. */
    path(e: { through: readonly Spot[]; look: Spot | readonly Spot[] } & Lens): Track {
        fields(e, "camera.path", ["through", "look"])
        return track("camera.path", e.through, looks(e.look), e, "inOut")
    },
    /** Round something, `radius` off and `height` over it: `from` degrees (0 south of it, 90 west), `by` how many more. */
    orbit(e: { round: Spot; radius: Span; height: Span; from?: number; by: number; look?: Spot } & Lens): Track {
        fields(e, "camera.orbit", ["round", "radius", "height", "from", "by", "look"])
        const [r0, r1] = span(e.radius, "camera.orbit's radius")
        const [h0, h1] = span(e.height, "camera.orbit's height")
        const from = number(e.from ?? 0, "camera.orbit's from")
        const by = number(e.by, "camera.orbit's by")
        const steps = Math.max(2, Math.ceil(Math.abs(by) / 15))
        const places = Array.from({ length: steps + 1 }, (_, i): Spot => {
            const share = i / steps
            const a = (from + by * share) * Math.PI / 180
            const r = r0 + (r1 - r0) * share
            return moved(e.round, [-Math.sin(a) * r, h0 + (h1 - h0) * share, -Math.cos(a) * r])
        })
        return track("camera.orbit", places, [e.look ?? e.round], e, "linear")
    },
    /** Straight up or down over a place, from one height to another. */
    crane(e: { at: Spot; height: readonly [number, number]; look: Spot | readonly [Spot, Spot] } & Lens): Track {
        fields(e, "camera.crane", ["at", "height", "look"])
        const [h0, h1] = span(e.height, "camera.crane's height")
        return track("camera.crane", [moved(e.at, [0, h0, 0]), moved(e.at, [0, h1, 0])], looks(e.look), e, "inOut")
    },
    /** With one of the cast, `from` it (and on `to`, over the shot), a little behind its every turn (`lag`, s). */
    follow(who: string, e: { from: Vec3; to?: Vec3; look?: Vec3; lag?: number } & Lens): Track {
        fields(e, "camera.follow", ["from", "to", "look", "lag"])
        if (typeof who !== "string") throw wrong("camera.follow follows one of the cast, by name")
        const places = [e.from, ...(e.to ? [e.to] : [])].map(off => moved(who, off))
        return { ...track("camera.follow", places, [moved(who, e.look ?? [0, 0.8, 0])], e, "inOut"), lag: number(e.lag ?? 0.35, "camera.follow's lag") }
    },
})

/** Whether it's one of camera's: a shot's camera, checked at the seam. */
export function isTrack(v: unknown): v is Track {
    return typeof v === "object" && v !== null && Array.isArray(Reflect.get(v, "places")) && Array.isArray(Reflect.get(v, "looks")) && Array.isArray(Reflect.get(v, "lens"))
}

/** A spot, apart: whose it is or where, and how far off. */
export function apart(s: Spot): { at: string | Vec3; off: Vec3 } {
    return typeof s === "string" || Array.isArray(s) ? { at: s as string | Vec3, off: [0, 0, 0] } : (s as { at: string | Vec3; off: Vec3 })
}

function track(what: string, places: readonly Spot[], looked: readonly Spot[], e: Lens, ease: Ease): Track {
    if (!Array.isArray(places) || !places.length) throw wrong(`${what} goes through at least one place`)
    if (e.ease !== undefined && !EASES.includes(e.ease)) throw wrong(`${what}'s ease is ${EASES.join(", ")}`)
    const lens = span(e.lens ?? 35, `${what}'s lens`, 4)
    const positive = (v: number | undefined, field: string) => {
        if (v !== undefined && !(number(v, `${what}'s ${field}`) >= 0)) throw wrong(`${what}'s ${field} is 0 or more`)
        return v ?? 0
    }
    return Object.freeze({
        places: places.map((p, i) => spot(p, `${what}'s place ${i}`)), looks: looked.map(l => spot(l, `${what}'s look`)),
        ease: e.ease ?? ease, lens: lens, roll: span(e.roll ?? 0, `${what}'s roll`),
        shake: positive(e.shake, "shake"), lag: 0, ground: e.ground === true, aperture: positive(e.aperture, "aperture"), focus: positive(e.focus, "focus"),
    })
}

/** One look, or a list of them: [x, y, z] is a place, not a list of three. */
function looks(l: Spot | readonly Spot[]): readonly Spot[] {
    return Array.isArray(l) && !l.every(n => typeof n === "number") ? (l as readonly Spot[]) : [l as Spot]
}

function moved(s: Spot, by: Vec3): Spot {
    const { at, off } = apart(s)
    const b = vec(by, "an offset")
    return { at: at, off: [off[0] + b[0], off[1] + b[1], off[2] + b[2]] }
}

export function spot(s: unknown, what: string): Spot {
    if (typeof s === "string") return s
    if (Array.isArray(s)) return vec(s, what)
    if (typeof s === "object" && s !== null) {
        const at: unknown = Reflect.get(s, "at")
        return Object.freeze({ at: typeof at === "string" ? at : vec(at, what), off: vec(Reflect.get(s, "off") ?? [0, 0, 0], `${what}'s off`) })
    }
    throw wrong(`${what} is a name, [x, y, z], or { at, off }`)
}

function vec(v: unknown, what: string): Vec3 {
    if (!Array.isArray(v) || v.length !== 3 || !v.every(n => typeof n === "number" && Number.isFinite(n))) throw wrong(`${what} is [x, y, z], not ${JSON.stringify(v)}`)
    return [v[0], v[1], v[2]]
}

function number(v: unknown, what: string): number {
    if (typeof v !== "number" || !Number.isFinite(v)) throw wrong(`${what} is a number, not ${JSON.stringify(v)}`)
    return v
}

function span(v: Span, what: string, least = -Infinity): readonly [number, number] {
    const both = Array.isArray(v) ? v : [v, v]
    if (both.length !== 2) throw wrong(`${what} is a number, or [from, to]`)
    const [a, b] = [number(both[0], what), number(both[1], what)]
    if (Math.min(a, b) < least) throw wrong(`${what} is at least ${least}`)
    return [a, b]
}

function fields(e: unknown, what: string, own: readonly string[]): void {
    if (typeof e !== "object" || e === null) throw wrong(`${what} takes { ${own.join(", ")} }`)
    const odd = Object.keys(e).find(k => !own.includes(k) && !LENS.includes(k))
    if (odd) throw wrong(`${what} has no ${odd}: ${[...own, ...LENS].join(", ")}`)
}

const wrong = (detail: string) => err("FILM_INVALID", { detail: detail })
