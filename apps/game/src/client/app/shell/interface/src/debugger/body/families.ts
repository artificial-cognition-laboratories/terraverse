import type { MotionRole, MotionVariant } from "../../bridge/index.ts"

/**
 * The library by category, a tab each, and in each its slots: a role's category is its name's first word and its
 * slot the rest (crouch_left → crouch, Left; walk → walk, Forward), strides before moves. TEMP (2026-11-29): read
 * off the name until the store declares a role's category and slot, as a mod's movement set will.
 */
export const families = {
    of: (roles: readonly MotionRole[]) => {
        const out = new Map<string, MotionRole[]>()
        for (const r of [...roles.filter((r) => r.kind === "cycle"), ...roles.filter((r) => r.kind === "clip")]) {
            const f = r.role.split("_")[0] ?? r.role
            out.set(f, [...(out.get(f) ?? []), r])
        }
        return [...out].map(([id, roles]) => ({ id: id, label: capital(id), roles: roles }))
    },
    slot: (r: MotionRole) => {
        const rest = r.role.split("_").slice(1).join(" ")
        return rest ? capital(rest) : r.kind === "cycle" ? "Forward" : capital(r.role)
    },
}

/** A role's clips as the list shows them: its default first, then generated ones best first. */
export const variantOrder = (r: MotionRole): MotionVariant[] => [
    ...r.variants.filter((v) => v.id === r.default),
    ...r.variants.filter((v) => v.id !== r.default).sort((a, b) => (b.score ?? 2) - (a.score ?? 2)),
]

const capital = (s: string) => s[0]!.toUpperCase() + s.slice(1)
