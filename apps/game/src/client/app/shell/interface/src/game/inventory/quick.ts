// A shift-click on an inventory slot, as Minecraft's: where the stack goes at once, with nothing picked up. Pure
// rules, no Vue: carry.ts applies them, to the slot pressed and, the button held with shift, to each slot dragged
// across (a sweep).

import type { SlotRef, Stack } from "../../bridge"
import { click, type Step } from "./hand"

/** What's around the slot: the main list as shown, the hotbar's width, a store open, the creative catalogue showing,
 * what's worn, and which of its slots an item goes in (null: it isn't worn). */
export type Around = { main: (Stack | null)[] | null; hotbar: number; store: boolean; binning: boolean; worn: (Stack | null)[] | null; slotOf: (item: string) => number | null }

export type Quick = Step | { kind: "bin"; slot: number }

export function quick(at: SlotRef, stack: Stack | null, around: Around): Quick {
    if (!stack) return { kind: "none" }
    if (at.list !== "main") return click(null, { slot: at, stack: stack, button: "left", shift: true }, () => 0) // a craft's, a store's: into main
    if (around.binning) return { kind: "bin", slot: at.index } // the catalogue showing
    if (around.store) // into the store open (sprint 201)
        return { kind: "send", intent: { kind: "inventory.move", request: { from: at, to: { list: "store" }, count: stack.count } }, held: null }
    // put on, if nothing's there already
    const slot = around.slotOf(stack.item)
    if (slot !== null && around.worn && slot < around.worn.length && !around.worn[slot])
        return { kind: "send", intent: { kind: "inventory.move", request: { from: at, to: { list: "worn", index: slot }, count: 1 } }, held: null }
    // between the hotbar and the rest
    const inHotbar = at.index < around.hotbar
    const to = (around.main ?? []).findIndex((s, i) => !s && (inHotbar ? i >= around.hotbar : i < around.hotbar))
    if (to < 0) return { kind: "none" }
    return { kind: "send", intent: { kind: "inventory.move", request: { from: at, to: { list: "main", index: to }, count: stack.count } }, held: null }
}

/** Whether a sweep takes a slot it crosses: only moves, never a craft (the result) or a pick-up (a list with nowhere to go). */
export function sweeps(step: Quick, at: SlotRef): boolean {
    return at.list !== "craftpreview" && (step.kind === "bin" || step.kind === "send")
}
