/**
 * How a piece over a film comes and goes (sprint 207): worked out from the moment it's drawn at, never animated by the
 * clock, so a frame asked for twice is the same twice, however long it took to draw.
 */
const IN = 0.7
const OUT = 0.6

const eased = (x: number) => { const c = Math.min(1, Math.max(0, x)); return 1 - (1 - c) ** 3 }

export const time = {
    /** 0 to 1 over its first `over` s, `after` s in, easing to a rest. */
    rise: (t: number, over = IN, after = 0) => eased((t - after) / over),
    /** 1 till its last `over` s, then down to 0. */
    fall: (t: number, seconds: number, over = OUT) => Math.min(1, Math.max(0, (seconds - t) / Math.min(over, seconds / 2))),
}
