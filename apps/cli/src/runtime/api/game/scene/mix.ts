// Mixes: anywhere a scene takes a block, it may take several, each with a weight (sprint 197), so a wall isn't one
// texture end to end: bricks with some cracked and a few mossy. Picked per block, from the scene's seed and the
// block's place, so a scene laid twice is laid the same. "random" scatters them; "noise" clumps them in patches
// `scale` blocks across, as weathering lies. Pure.
import { err } from "../../../../errors"
import type { BlockName, Vec3 } from "./types"

export type Mix = {
    readonly mix: readonly (readonly [block: BlockName, weight: number])[]
    readonly by?: "random" | "noise"
    /** Blocks across a patch, for "noise". Default 4. */
    readonly scale?: number
}
/** A block, or a mix of them. */
export type BlockMix = BlockName | Mix

export const picks = {
    /** The block `pick` is at `at`, in a scene seeded `seed`. */
    at(pick: BlockMix | "air", at: Vec3, seed: number): BlockName | "air" {
        if (typeof pick === "string") return pick
        const total = pick.mix.reduce((t, [, w]) => t + w, 0)
        const u = pick.by === "noise" ? noise(at, pick.scale ?? 4, seed) : hash(at[0], at[1], at[2], seed)
        let left = u * total
        for (const [block, w] of pick.mix) {
            left -= w
            if (left < 0) return block
        }
        return pick.mix.at(-1)![0]
    },
    /** A pick checked: a block's name, or a mix of at least one block with weights above 0. */
    read(pick: unknown, at: string): BlockMix {
        if (typeof pick === "string") return pick
        const m = pick as Partial<Mix> | null
        if (!m || !Array.isArray(m.mix) || m.mix.length === 0 || !m.mix.every(e => Array.isArray(e) && typeof e[0] === "string" && typeof e[1] === "number" && e[1] > 0))
            throw err("SCENE_INVALID", { detail: `${at} is a block, or { mix: [[block, weight], …], by?: "random" | "noise", scale? }` })
        return m as Mix
    },
    /** The one block a pick always is, or null for a mix. */
    plain: (pick: BlockMix | "air"): BlockName | "air" | null => typeof pick === "string" ? pick : null,
    /** Every block a pick can be. */
    blocks: (pick: BlockMix): readonly BlockName[] => typeof pick === "string" ? [pick] : pick.mix.map(([b]) => b),
    hash: hash,
}

/** 0 to 1, from a place and a seed: the same every time. */
function hash(x: number, y: number, z: number, seed: number): number {
    let h = (seed ^ 0x9E3779B9) >>> 0
    for (const v of [x, y, z]) {
        h = Math.imul(h ^ (v | 0), 0x85EBCA6B) >>> 0
        h = (h ^ (h >>> 13)) >>> 0
        h = Math.imul(h, 0xC2B2AE35) >>> 0
        h = (h ^ (h >>> 16)) >>> 0
    }
    return h / 0x100000000
}

/** Smooth value noise, 0 to 1, in patches `scale` across. */
function noise(at: Vec3, scale: number, seed: number): number {
    const p = at.map(c => c / scale)
    const i = p.map(Math.floor), f = p.map((c, k) => c - i[k]!)
    const s = f.map(t => t * t * (3 - 2 * t))
    let sum = 0
    for (let corner = 0; corner < 8; corner++) {
        const d = [corner & 1, (corner >> 1) & 1, (corner >> 2) & 1]
        const w = d.reduce((acc, b, k) => acc * (b ? s[k]! : 1 - s[k]!), 1)
        sum += w * hash(i[0]! + d[0]!, i[1]! + d[1]!, i[2]! + d[2]!, seed)
    }
    // spread toward 0 and 1: a sum of smooth corners crowds the middle
    return Math.min(0.999999, Math.max(0, (sum - 0.5) * 1.6 + 0.5))
}
