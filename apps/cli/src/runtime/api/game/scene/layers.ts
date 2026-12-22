// Layers: every part of a scene, laid in one order whatever order they were described in. The sky cleared, the
// ground laid and painted, then walls, floors over them, stairs through the floors, openings through the walls, the
// things placed (lamps, machines), and loose blocks last (rubble, breaches). Each part says its phase; a new kind of part is a new phase, not a branch.
import type { WritesT } from "./writes"

export const PHASES = ["clear", "ground", "surface", "structure", "floors", "stairs", "openings", "things", "detail"] as const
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
