/**
 * The debugger's colours where CSS variables can't reach: a canvas's fillStyle, a series'
 * colour handed to a chart. Muted to sit on the night (theme.css), never a high-contrast
 * theme: one lightness and a quiet saturation, so no series shouts over another.
 */
export const PALETTE = {
    ink: "#c9d2dc",    // the strongest line, the total
    accent: "#6c9fd8", // the engine's own, the game's
    good: "#6fae86",   // within budget, up, done
    bad: "#d06a62",    // over budget, lost
    warn: "#c9a25e",   // hot, outgoing, a mod's
    quiet: "#4a5566",  // what's accounted for but not work: other, idle
    deep: "#2a3444",   // what's there but empty: free
} as const

/** Series in the order names are first met: hues spread round the wheel, all at one weight. */
export const SERIES = [
    "#6c9fd8", "#c9a25e", "#6fae86", "#a888c9", "#c87a80", "#5fa8a8",
    "#b8ad6a", "#8189c9", "#c48a68", "#7fb0a0", "#b98aa8", "#97b06a",
] as const
