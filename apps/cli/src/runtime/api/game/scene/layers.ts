// Layers: every part of a scene, laid in one order whatever order they were described in. The sky cleared, the
// ground laid and painted, then walls, the roofs over them (all together: roofs.ts), floors, stairs through the floors, openings through the walls (and
// their dressing), prefabs (porches, stalls), the things placed (lamps, furniture, doors), loose blocks (rubble,
// breaches), and last the passes over all of it (wear, moss, clutter), which read what's laid before them. Each part says its phase; a new kind of part is a new phase, not a branch.
import type { WritesT } from "./writes"

export const PHASES = ["clear", "ground", "surface", "structure", "roofs", "floors", "stairs", "openings", "prefabs", "things", "detail", "passes"] as const
export type Phase = (typeof PHASES)[number]

export function Layers() {
    const parts: { phase: Phase; lay: (into: WritesT) => void }[] = []
    return {
        add(phase: Phase, lay: (into: WritesT) => void): void {
            parts.push({ phase: phase, lay: lay })
        },
        /** Every part laid into `into` (the world, or a grid), phase by phase, each in the order described; to `until`, before it. */
        lay(into: WritesT, until?: Phase): void {
            for (const phase of PHASES) {
                if (phase === until) return
                for (const part of parts) if (part.phase === phase) part.lay(into)
            }
        },
    }
}

export type LayersT = ReturnType<typeof Layers>
