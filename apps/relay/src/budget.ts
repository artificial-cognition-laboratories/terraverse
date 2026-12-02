const DAY_MS = 86_400_000

/** Budget — the bytes the relay may still send today (UTC), so a month can't outgrow the free data. */
export function Budget(opts: { perDay: number; now: () => number }) {
    let day = -1
    let used = 0

    function today(): number {
        const now = Math.floor(opts.now() / DAY_MS)
        if (now !== day) {
            day = now
            used = 0
        }
        return used
    }

    function spend(bytes: number): boolean {
        if (today() + bytes > opts.perDay) return false
        used += bytes
        return true
    }

    return { spend: spend, left: () => opts.perDay - today() }
}
export type Budget = ReturnType<typeof Budget>
