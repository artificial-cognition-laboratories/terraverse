// The map check: a scene laid into a grid, looked at as someone on foot would find it. Each problem names its place.
// Four questions:
//   - standing: every solid block holds to the ground through solid blocks (nothing floats);
//   - reached: with every door open, every place (each storey, each region) can be walked to from the start;
//   - sealed (when the scene says so): with every door and window shut, the ground's edge can't be walked to;
//   - windows: each window's outside, where the horde comes from, is open ground outside every building.
// Walking is on foot: a place two blocks of air over something solid, a step to a neighbour at most one up or down.
import type { Area, BlockName, Vec3 } from "./types"
import type { GridT } from "./grid"
import type { Opening } from "./wall"

/** Where walking starts (a point mark's name), and whether shut, the scene holds whoever's in it. */
export type Walk = { from: string; sealed?: boolean }

export function Check(opts: {
    grid: GridT
    /** Where the check must walk to: a player's feet anywhere in `area`. */
    places: readonly { name: string; area: Area }[]
    /** Each building's footprint, wall to wall, at the ground's top. */
    footprints: readonly Area[]
    openings: readonly Opening[]
    /** The ground the scene lays: walking stays on it. */
    ground: Area
    from: { name: string; at: Vec3 } | null
    sealed: boolean
}) {
    const g = opts.grid
    const key = (x: number, y: number, z: number) => `${x},${y},${z}`
    const where = (p: readonly number[]) => `[${p.join(", ")}]`
    // inside a building, wall to wall exclusive
    const inside = (x: number, z: number) => opts.footprints.some(b => x > b.min[0] && x < b.max[0] && z > b.min[2] && z < b.max[2])
    const edge = (x: number, z: number) => x === opts.ground.min[0] || x === opts.ground.max[0] || z === opts.ground.min[2] || z === opts.ground.max[2]
    const within = (p: readonly number[], a: Area) => p.every((v, i) => v >= a.min[i]! && v <= a.max[i]!)
    const onGround = (x: number, z: number) => x >= opts.ground.min[0] && x <= opts.ground.max[0] && z >= opts.ground.min[2] && z <= opts.ground.max[2]

    function standing(): string[] {
        const held = new Set<string>()
        const queue: Vec3[] = []
        for (const [p] of g.each())
            if (p[1] === opts.ground.min[1]) {
                held.add(key(...p))
                queue.push(p)
            }
        while (queue.length) {
            const [x, y, z] = queue.pop()!
            for (const [dx, dy, dz] of SIX) {
                const n: Vec3 = [x + dx, y + dy, z + dz]
                if (g.solid(...n) && !held.has(key(...n))) {
                    held.add(key(...n))
                    queue.push(n)
                }
            }
        }
        const loose: [Vec3, BlockName][] = [...g.each()].filter(([p]) => !held.has(key(...p)))
        if (!loose.length) return []
        const [p, block] = loose[0]!
        return [`standing: ${loose.length} block${loose.length === 1 ? " holds" : "s hold"} to nothing, the first ${block} at ${where(p)}`]
    }

    // every place reachable on foot from `from`, with the cells in `open` taken as air
    function walk(from: Vec3, open: ReadonlySet<string>): Set<string> {
        const air = (x: number, y: number, z: number) => !g.solid(x, y, z) || open.has(key(x, y, z))
        const stand = (x: number, y: number, z: number) => onGround(x, z) && air(x, y, z) && air(x, y + 1, z) && !air(x, y - 1, z)
        const seen = new Set<string>()
        const [fx, fy, fz] = from.map(Math.floor) as [number, number, number]
        if (!stand(fx, fy, fz)) return seen
        const queue: Vec3[] = [[fx, fy, fz]]
        seen.add(key(fx, fy, fz))
        while (queue.length) {
            const [x, y, z] = queue.pop()!
            for (const [dx, dz] of FOUR)
                for (const dy of [0, 1, -1]) {
                    const n: Vec3 = [x + dx, y + dy, z + dz]
                    if (seen.has(key(...n)) || !stand(...n)) continue
                    if (dy === 1 && !air(x, y + 2, z)) continue // no room overhead to step up
                    seen.add(key(...n))
                    queue.push(n)
                }
        }
        return seen
    }
    const cellsOf = (os: readonly Opening[]) => new Set(os.flatMap(o => o.cells.map(c => key(...c))))
    const columns = (walked: Set<string>) => [...walked].map(k => k.split(",").map(Number) as [number, number, number])

    function reached(): string[] {
        if (!opts.from) return []
        const walked = columns(walk(opts.from.at, cellsOf(opts.openings.filter(o => o.kind === "door"))))
        if (!walked.length) return [`reached: ${opts.from.name} at ${where(opts.from.at)} isn't a place to stand`]
        return opts.places
            .filter(p => !walked.some(c => within(c, p.area)))
            .map(p => `reached: ${p.name} can't be walked to from ${opts.from!.name}, every door open`)
    }

    function sealed(): string[] {
        if (!opts.from || !opts.sealed) return []
        const out = columns(walk(opts.from.at, new Set())).find(([x, , z]) => edge(x, z))
        return out ? [`sealed: ${opts.from.name} walks to the edge at ${where(out)} with every door and window shut`] : []
    }

    function windows(): string[] {
        return opts.openings.filter(o => o.kind === "window").flatMap(o => {
            const [x, y, z] = o.outside
            const cells: Vec3[] = [[Math.floor(x), y, Math.floor(z)], [Math.ceil(x), y, Math.ceil(z)]]
            const open = cells.every(([cx, cy, cz]) => onGround(cx, cz) && !inside(cx, cz)
                && !g.solid(cx, cy, cz) && !g.solid(cx, cy + 1, cz) && g.solid(cx, cy - 1, cz))
            return open ? [] : [`windows: ${o.name}'s outside ${where(o.outside)} isn't open ground outside every building`]
        })
    }

    return {
        /** Every problem, each naming its place; none for a scene that's sound. */
        run: (): string[] => [...standing(), ...reached(), ...sealed(), ...windows()],
    }
}

const SIX: readonly Vec3[] = [[1, 0, 0], [-1, 0, 0], [0, 1, 0], [0, -1, 0], [0, 0, 1], [0, 0, -1]]
const FOUR: readonly (readonly [number, number])[] = [[1, 0], [-1, 0], [0, 1], [0, -1]]
