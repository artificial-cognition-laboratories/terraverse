// Bays (sprint 197): a wall's face divided into equal bays, the same either way from its middle, so what's centred in
// them comes out symmetric whatever the wall's length. A building's bay lines are its ground storey's; a storey
// standing out past it (a jetty) carries the same lines, its posts with its own ends, and centres what's in a bay
// on the ground's bay, so its windows stand over the ones below and its frame's posts over theirs. Pure.

/** A wall's bays: the lines its posts stand on (0 to its length), and the spans what's in a bay is centred in. */
export type Bays = { readonly posts: readonly number[]; readonly spans: readonly number[] }

export const bays = {
    /** How many bays about `width` wide fit along `length`. */
    count(length: number, width: number): number {
        return Math.max(1, Math.round(length / Math.max(1, width)))
    },
    /** The lines between `count` bays along `length`: 0 and `length`, and between them mirrored about the middle. */
    lines(length: number, count: number): number[] {
        // each bay at least a block wide inside its lines
        const n = Math.max(1, Math.min(count, Math.floor(length / 2)))
        const out: number[] = []
        for (let i = 0; i <= n; i++) out.push(2 * i <= n ? Math.round((length * i) / n) : length - Math.round((length * (n - i)) / n))
        return out
    },
    /** The ground's lines on a storey standing `out` past it at each end: posts on its inner lines and its own ends, spans the ground's. */
    carried(lines: readonly number[], out: number): Bays {
        return { posts: [0, ...lines.slice(1, -1).map(l => l + out), lines.at(-1)! + 2 * out], spans: lines.map(l => l + out) }
    },
    /**
     * Where a run `width` wide starts, centred in bay `index` (between its lines). A bay past the middle rounds the
     * other way, so a bay and its mirror hold their runs mirrored. Null: it doesn't fit in it.
     */
    centred(lines: readonly number[], index: number, width: number): number | null {
        const lo = lines[index], hi = lines[index + 1]
        if (lo === undefined || hi === undefined) return null
        const room = hi - lo - 1
        if (width > room) return null
        const past = lo + hi > lines[0]! + lines.at(-1)!
        return lo + 1 + (past ? Math.ceil((room - width) / 2) : Math.floor((room - width) / 2))
    },
}
