import type { Hit, Node } from "./node"
import { bounds, type Bounds, type V3 } from "./vec"

const LEAF = 4 // parts looked at one after another; more are split in two

/** A few parts near each other, or two such groups, and the box they're all in. */
type Group = { readonly box: Bounds; readonly least: number } & ({ readonly parts: readonly number[] } | { readonly halves: readonly [Group, Group] })

/**
 * nearest — of many parts, what the nearest says about a point, asking only those near enough to be it: a suit of
 * scales is hundreds, and a point's by a few. The parts are kept in halves of halves, by where they are. Where two
 * are as near, the first given has it, as it would asking each in turn.
 */
export function nearest(parts: readonly Node[]): (p: V3) => Hit {
    const root = grouped(parts.map((_, i) => i))
    const groups: Group[] = [], off: number[] = [] // (kept between askings; a union in a union has its own)

    function grouped(of: readonly number[]): Group {
        const box = of.map(i => parts[i]!.bounds).reduce(bounds.merge), least = Math.min(...of.map(i => parts[i]!.least))
        if (of.length <= LEAF) return { box: box, least: least, parts: of }
        const long = [0, 1, 2].reduce((a, b) => (box.hi[b]! - box.lo[b]! > box.hi[a]! - box.lo[a]! ? b : a))
        const middle = (i: number) => parts[i]!.bounds.lo[long]! + parts[i]!.bounds.hi[long]!
        const along = [...of].sort((a, b) => middle(a) - middle(b))
        const half = along.length >> 1
        return { box: box, least: least, halves: [grouped(along.slice(0, half)), grouped(along.slice(half))] }
    }

    return (p) => {
        let best: Hit | null = null, first = 0
        // what could still be nearer (or as near, and given first) is within `reach`; what's left to look at, and how far off it is
        let reach = Infinity, left = 0
        groups[left] = root; off[left++] = 0
        while (left > 0) {
            const g = groups[--left]!
            if (off[left]! > reach) continue
            if ("halves" in g) {
                const [a, b] = g.halves
                const da = bounds.away(a.box, p) * a.least, db = bounds.away(b.box, p) * b.least
                const near = da <= db
                groups[left] = near ? b : a; off[left++] = near ? db : da
                groups[left] = near ? a : b; off[left++] = near ? da : db
                continue
            }
            for (const i of g.parts) {
                const part = parts[i]!
                if (bounds.away(part.bounds, p) * part.least > reach) continue
                const h = part.sdf(p)
                if (best !== null && (h.d > best.d || (h.d === best.d && i > first))) continue
                best = h; first = i
                reach = Math.max(h.d, 0)
            }
        }
        return best!
    }
}
