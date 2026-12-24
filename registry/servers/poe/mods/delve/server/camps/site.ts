// Where the camps go (sprint 196): sited once, when the town is, and kept. Each ring's camps spread round it at
// even angles, nudged by chance, each tried at a few spots for ground level enough to build on, apart from every
// other camp and the Warden's lair.
import { RULES } from "../rules"
import { LAYOUTS, SIZE } from "./layouts"

const C = RULES.camps
export type Kept = { name: string; ring: string; at: Vec3; layout: number; claimed: boolean }

export function site(opts: { world: World; middle: Vec3; lair: Vec3 }): Kept[] {
    const out: Kept[] = []
    const taken = new Set<string>()
    const apart = (x: number, z: number) =>
        out.every(c => Math.hypot(c.at[0] - x, c.at[2] - z) >= C.apart)
        && Math.hypot(opts.lair[0] - x, opts.lair[2] - z) >= C.apart
    for (const [ring, r] of Object.entries(C.rings)) {
        const turn = Math.random() * Math.PI * 2
        for (let i = 0; i < r.count; i++) {
            for (let tries = 0; tries < 24; tries++) {
                const a = turn + (i / r.count) * Math.PI * 2 + (Math.random() - 0.5) * (Math.PI / r.count)
                const d = r.from + Math.random() * (r.to - r.from)
                const x = Math.round(opts.middle[0] + Math.cos(a) * d)
                const z = Math.round(opts.middle[2] + Math.sin(a) * d)
                const y = level(opts.world, x, z)
                if (y === null || !apart(x, z)) continue
                out.push({ name: named(taken), ring: ring, at: [x, y, z], layout: Math.floor(Math.random() * LAYOUTS.length), claimed: false })
                break
            }
        }
    }
    return out
}

/** The ground's height at a camp's middle, if its corners are near enough level (and on the disc); else null. */
function level(world: World, x: number, z: number): number | null {
    const h = SIZE / 2
    const heights: number[] = []
    for (const [dx, dz] of [[0, 0], [-h, -h], [h, -h], [-h, h], [h, h]] as const) {
        try {
            heights.push(world.ground(x + dx, z + dz))
        } catch (e) {
            const code = (e as { code?: string }).code
            if (code === "WRONG_WORLD" || code === "NOT_MADE") return null
            throw e
        }
    }
    if (Math.max(...heights) - Math.min(...heights) > C.level) return null
    return Math.round(heights.reduce((s, y) => s + y, 0) / heights.length)
}

function named(taken: Set<string>): string {
    const [a, b] = C.names
    for (;;) {
        const n = `${a![Math.floor(Math.random() * a!.length)]}${b![Math.floor(Math.random() * b!.length)]} Camp`
        if (!taken.has(n)) { taken.add(n); return n }
    }
}
