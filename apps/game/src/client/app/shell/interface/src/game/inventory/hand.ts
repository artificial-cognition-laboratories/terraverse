// What the cursor is holding in the inventory screen, and what each click
// means. The hand only ever *points at* a stack the engine still owns in its
// slot; every change is an intent, and the slots update when the server
// confirms. Pure rules: no Vue, no DOM.

import type { Intents, SlotRef, Stack } from "../../bridge"

/** count null: "all of it", resolved against the live stack when placed. */
export type Held = { from: SlotRef; count: number | null }

export type Click = { slot: SlotRef; stack: Stack | null; button: "left" | "right"; shift: boolean }

export type Step =
    | { kind: "hold"; held: Held }
    | { kind: "release" }
    | { kind: "send"; intent: Outgoing; held: Held | null }
    | { kind: "none" }

export type Outgoing =
    | { kind: "inventory.move"; request: Intents["inventory.move"]["request"] }
    | { kind: "inventory.craft"; request: Intents["inventory.craft"]["request"] }
    | { kind: "inventory.drop"; request: Intents["inventory.drop"]["request"] }

const same = (a: SlotRef, b: SlotRef) => a.list === b.list && a.index === b.index

/** Lists whose shift-click sends the stack into the main inventory. */
const SHIFT_TO_MAIN = new Set(["craft", "craftresult", "worktop", "store", "fire_in", "fuel", "fire_out"])

export function click(held: Held | null, c: Click, liveCount: (slot: SlotRef) => number): Step {
    // The craft result is a button, not a slot: clicking it crafts.
    if (c.slot.list === "craftpreview") {
        if (held && held.from.list !== "craftresult") return { kind: "none" }
        const craft: Outgoing = { kind: "inventory.craft", request: { count: c.shift ? 64 : 1, collect: c.shift } }
        return { kind: "send", intent: craft, held: c.shift ? held : { from: { list: "craftresult", index: 0 }, count: null } }
    }

    if (!held) {
        if (!c.stack) return { kind: "none" }
        if (c.shift && SHIFT_TO_MAIN.has(c.slot.list)) {
            const move: Outgoing = { kind: "inventory.move", request: { from: c.slot, to: { list: "main" }, count: c.stack.count } }
            return { kind: "send", intent: move, held: null }
        }
        const count = c.button === "right" ? Math.ceil(c.stack.count / 2) : null
        return { kind: "hold", held: { from: c.slot, count: count } }
    }

    if (same(held.from, c.slot)) return { kind: "release" } // put it back
    const all = held.count ?? liveCount(held.from)
    if (all <= 0) return { kind: "release" }
    const count = c.button === "right" ? 1 : all
    const left = all - count
    const move: Outgoing = { kind: "inventory.move", request: { from: held.from, to: c.slot, count: count } }
    return { kind: "send", intent: move, held: left > 0 ? { from: held.from, count: left } : null }
}

/** A click outside the panel while holding: throw it on the ground. */
export function outside(held: Held | null, liveCount: (slot: SlotRef) => number): Step {
    if (!held) return { kind: "none" }
    const count = held.count ?? liveCount(held.from)
    if (count <= 0) return { kind: "release" }
    return { kind: "send", intent: { kind: "inventory.drop", request: { from: held.from, count: count } }, held: null }
}

/**
 * A drag across slots with a stack held, as Minecraft's: the left button shares it evenly among the slots crossed
 * (what doesn't divide stays held), the right lays one in each. A slot takes part if it's empty or holds the same
 * thing, and isn't where the stack came from; a drag over one slot is an ordinary click there.
 */
export type Spread = { button: "left" | "right"; slots: SlotRef[] }

/** Lists a spread never lays into: the craft's result is a button, its landing slot unseen. */
const UNSPREAD = new Set(["craftpreview", "craftresult"])

export function joins(spread: Spread, held: Held, heldStack: Stack, at: SlotRef, there: Stack | null, all: number): boolean {
    if (UNSPREAD.has(at.list) || same(at, held.from) || spread.slots.some((s) => same(s, at))) return false
    if (there && (there.item !== heldStack.item || there.form !== heldStack.form)) return false
    return spread.slots.length < all // each slot gets one at least
}

/** How many each slot gets, and how many stay held. */
export function share(spread: Spread, all: number): { each: number; left: number } {
    const n = spread.slots.length
    const each = n === 0 ? 0 : spread.button === "right" ? 1 : Math.floor(all / n)
    return { each: each, left: all - each * n }
}

/** Lists as a spread under way shows them: `each` more of `stack` in each slot crossed. */
export type Lists = Record<string, { width: number; stacks: (Stack | null)[] }>

export function laid(now: Lists, slots: SlotRef[], stack: Stack, each: number): Lists {
    const next: Lists = { ...now }
    for (const at of slots) {
        const list = next[at.list]
        if (!list) continue
        const stacks = list === now[at.list] ? [...list.stacks] : list.stacks
        stacks[at.index] = { ...stack, count: (stacks[at.index]?.count ?? 0) + each }
        next[at.list] = { width: list.width, stacks: stacks }
    }
    return next
}
