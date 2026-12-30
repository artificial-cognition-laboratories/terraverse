// What the cursor carries across the inventory screens, and what every click,
// drag and key does with it, as Minecraft does it:
//
// - click a stack to pick it up (right: half), click a slot to put it down
//   (right: one), click outside the panel to throw it;
// - drag a stack and let go over a slot;
// - holding a stack, press and drag across slots: the left button shares it
//   evenly among them, the right lays one in each (hand.ts: Spread);
// - shift-click moves a stack between the hotbar and the rest at once, or with
//   the creative catalogue showing, bins it (quick.ts); shift held, every slot
//   dragged across is shift-clicked too;
// - hover a slot or a catalogue item and press 1–9: it goes to that hotbar slot;
// - in creative, the catalogue gives (left: a full stack, right: one,
//   shift: straight to the first empty slot), and clicking the catalogue or
//   the bin with a stack destroys it.
//
// The engine owns every stack: this only points at them and sends intents. What a move will do is shown at
// once (`lists`, predicted) and replaced by the server's answer, so nothing flickers while it's in flight.

import { computed, ref, shallowRef, watch } from "vue"
import { BridgeError, type BridgeHandle, type CreativeItem, type NodePos, type SlotRef, type Stack } from "../../bridge"
import type { GameStoreHandle } from "../store"
import { click, joins, laid, outside, share, type Held, type Outgoing, type Spread, type Step } from "./hand"
import { quick, sweeps, type Quick } from "./quick"

const DRAG = 6 // px the mouse must move, button down, for a press to be a drag

/** Lists beside the player's own, each in a node's inventory (a station's worktop). */
export type NodeLists = Record<string, { width: number; stacks: (Stack | null)[]; at: NodePos }>

export function Carry(opts: { bridge: BridgeHandle; store: GameStoreHandle; nodes?: () => NodeLists | null; binning?: () => boolean }) {
    const { bridge, store } = opts
    const nodes = () => opts.nodes?.() ?? null
    const held = ref<Held | null>(null)                                   // a stack from a slot
    const given = ref<{ item: CreativeItem; count: number; form: string | null } | null>(null) // a stack from the catalogue, maybe in a form
    const cursor = ref({ x: 0, y: 0 })
    const problem = ref<string | null>(null)
    let pressed: { x: number; y: number } | null = null
    // a press on a slot while holding: a click there on release, or a spread if the drag crossed more slots
    const spread = ref<(Spread & { start: { slot: SlotRef; stack: Stack | null } }) | null>(null)
    let swept: Set<string> | null = null // a shift-press's sweep: the slots shift-clicked so far

    type Lists = NonNullable<typeof store.state.inventory>
    const predicted = shallowRef<Lists | null>(null)
    // the server's next word on the inventory replaces any prediction
    watch([() => store.state.inventory, nodes], () => { predicted.value = null })
    const settled = computed<Lists | null>(() => {
        if (predicted.value) return predicted.value
        const own = store.state.inventory, more = nodes()
        if (!own || !more) return own
        const all: Lists = { ...own }
        for (const [name, list] of Object.entries(more)) all[name] = { width: list.width, stacks: list.stacks }
        return all
    })
    // a spread under way shows where it'll lay what's held, before the button's let go
    const spreading = computed(() => {
        const s = spread.value, h = held.value
        const from = h ? settled.value?.[h.from.list]?.stacks[h.from.index] : null
        if (!s || s.slots.length < 2 || !h || !from) return null
        return { ...share(s, h.count ?? from.count), slots: s.slots, stack: from }
    })
    const lists = computed<Lists | null>(() => {
        const now = settled.value, s = spreading.value
        return now && s ? laid(now, s.slots, s.stack, s.each) : now
    })

    // A move as the server will make it: into an empty slot, onto the same
    // item, or swapped with what's there when the whole stack goes.
    function predict(intent: Outgoing) {
        const now = lists.value
        if (!now) return
        const next: Lists = {}
        for (const [name, list] of Object.entries(now)) next[name] = { width: list.width, stacks: [...list.stacks] }
        const take = (at: SlotRef, n: number) => {
            const s = next[at.list]?.stacks[at.index]
            if (!s) return
            next[at.list]!.stacks[at.index] = s.count > n ? { ...s, count: s.count - n } : null
        }
        if (intent.kind === "inventory.drop") take(intent.request.from, intent.request.count)
        if (intent.kind === "inventory.move" && intent.request.to.index !== undefined) {
            const { from, count } = intent.request
            const to = { list: intent.request.to.list, index: intent.request.to.index }
            const a = next[from.list]?.stacks[from.index], b = next[to.list]?.stacks[to.index]
            if (!a || !next[to.list]) return
            if (!b) { next[to.list]!.stacks[to.index] = { ...a, count: count }; take(from, count) }
            else if (b.item === a.item && b.form === a.form) { next[to.list]!.stacks[to.index] = { ...b, count: b.count + count }; take(from, count) }
            else if (count === a.count) { next[to.list]!.stacks[to.index] = a; next[from.list]!.stacks[from.index] = b }
            else return // a part onto something else: the server refuses; show nothing
        }
        if (intent.kind === "inventory.craft") return // the engine decides what a craft makes
        predicted.value = next
    }
    const hotbar = computed(() => store.state.hotbar?.size ?? 9)
    const live = (slot: SlotRef) => lists.value?.[slot.list]?.stacks[slot.index]?.count ?? 0

    const heldStack = computed<Stack | null>(() => {
        const h = held.value
        const stack = h ? lists.value?.[h.from.list]?.stacks[h.from.index] : null
        if (!h || !stack) return null
        return { ...stack, count: h.count ?? stack.count }
    })
    // the server emptied the slot the hand points at (moved, crafted, dropped): nothing to hold
    watch(heldStack, (stack) => { if (held.value && !stack) held.value = null })

    /** What the cursor draws. */
    const carried = computed<Stack | null>(() => {
        if (given.value) return { item: given.value.item.item, count: given.value.count, wear: 0, form: given.value.form }
        const s = spreading.value
        if (s && heldStack.value) return s.left > 0 ? { ...heldStack.value, count: s.left } : null
        return heldStack.value
    })

    function fail(err: unknown) {
        if (!(err instanceof BridgeError && err.refused)) console.error(err)
        problem.value = err instanceof Error ? err.message : String(err)
    }

    // a slot in a node's list says where the node is, for the engine
    function placed<T extends { list: string }>(slot: T): T {
        const at = nodes()?.[slot.list]?.at
        return at ? { ...slot, at: at } : slot
    }
    function send(intent: Outgoing) {
        switch (intent.kind) {
            case "inventory.move": return bridge.send(intent.kind, { ...intent.request, from: placed(intent.request.from), to: placed(intent.request.to) })
            case "inventory.craft": return bridge.send(intent.kind, intent.request)
            case "inventory.drop": return bridge.send(intent.kind, { ...intent.request, from: placed(intent.request.from) })
        }
    }

    async function apply(step: Step) {
        problem.value = null
        switch (step.kind) {
            case "hold": held.value = step.held; break
            case "release": held.value = null; break
            case "none": break
            case "send":
                held.value = step.held
                predict(step.intent)
                try { await send(step.intent) } catch (err) { fail(err); held.value = null; predicted.value = null }
        }
    }

    function give(item: string, slot: number, count: number, form: string | null) {
        const now = lists.value
        if (now?.main) { // shown at once, as the server will set it
            const stacks = [...now.main.stacks]
            stacks[slot] = { item: item, count: count, wear: 0, form: form }
            predicted.value = { ...now, main: { width: now.main.width, stacks: stacks } }
        }
        const payload = form ? { item: item, slot: slot, count: count, form: form } : { item: item, slot: slot, count: count }
        bridge.send("ui.send", { name: "creative.take", payload: payload }).catch(fail)
    }
    function destroy(slot: number) {
        const now = lists.value
        if (now?.main) {
            const stacks = [...now.main.stacks]
            stacks[slot] = null
            predicted.value = { ...now, main: { width: now.main.width, stacks: stacks } }
        }
        bridge.send("ui.send", { name: "creative.clear", payload: { slot: slot } }).catch(fail)
    }
    const firstEmpty = () => (lists.value?.main?.stacks ?? []).findIndex((s) => !s)

    /** A press on an inventory slot. */
    function slot(at: SlotRef, stack: Stack | null, button: "left" | "right", shift: boolean, event: MouseEvent) {
        if (given.value) { // a catalogue stack goes into the slot
            if (at.list === "main") give(given.value.item.item, at.index, given.value.count, given.value.form)
            given.value = null
            return
        }
        if (shift && !held.value) { // shift-clicked, and a sweep begun
            swept = new Set([`${at.list}:${at.index}`])
            return shifted(quick(at, stack, around()))
        }
        if (held.value && heldStack.value && !shift && at.list !== "craftpreview") { // a click, or a spread's first slot
            const first = joins({ button: button, slots: [] }, held.value, heldStack.value, at, stack, heldStack.value.count)
            spread.value = { button: button, slots: first ? [at] : [], start: { slot: at, stack: stack } }
            return
        }
        if (!held.value && stack && at.list !== "craftpreview") pressed = { x: event.clientX, y: event.clientY }
        apply(click(held.value, { slot: at, stack: stack, button: button, shift: shift }, live))
    }
    const around = () => ({ main: lists.value?.main?.stacks ?? null, hotbar: hotbar.value, store: !!nodes()?.store, binning: !!opts.binning?.(),
        worn: lists.value?.worn?.stacks ?? null, slotOf: (item: string) => store.items[item]?.slot ?? null })
    const shifted = (step: Quick) => step.kind === "bin" ? destroy(step.slot) : apply(step)

    /** A press on a catalogue item (creative), shown in `form` or whole. */
    function catalogue(item: CreativeItem, form: string | null, button: "left" | "right", shift: boolean, event: MouseEvent) {
        if (held.value) { // a stack dropped back on the catalogue is gone
            if (held.value.from.list === "main") destroy(held.value.from.index)
            held.value = null
            return
        }
        const count = button === "right" ? 1 : item.stackMax
        if (shift) {
            const to = firstEmpty()
            if (to >= 0) give(item.item, to, count, form)
            return
        }
        given.value = { item: item, count: count, form: form }
        pressed = { x: event.clientX, y: event.clientY }
    }

    /** The bin: whatever is carried is destroyed (creative). */
    function bin() {
        if (held.value?.from.list === "main") destroy(held.value.from.index)
        held.value = null
        given.value = null
    }

    /** A press outside the panel: throw what's carried. */
    function away() {
        given.value = null
        apply(outside(held.value, live))
    }

    /** 1–9 over a slot or catalogue item: to that hotbar slot. */
    function key(n: number, over: { slot: SlotRef; stack: Stack | null } | { item: CreativeItem; form?: string | null } | null) {
        if (!over || n < 1 || n > hotbar.value) return
        const to = n - 1
        if ("item" in over) give(over.item.item, to, over.item.stackMax, over.form ?? null)
        else if (over.stack && !(over.slot.list === "main" && over.slot.index === to))
            apply({ kind: "send", intent: { kind: "inventory.move", request: { from: over.slot, to: { list: "main", index: to }, count: over.stack.count } }, held: null })
    }

    /** The mouse over a slot, a button down: a spread under way takes it in; with shift, a sweep shift-clicks it. */
    function enter(under: Element | null, shift: boolean) {
        const target = under?.closest<HTMLElement>("[data-list][data-index]")
        if (!target) return
        const at = { list: target.dataset.list!, index: Number(target.dataset.index) }
        if (swept && shift && !held.value && !swept.has(`${at.list}:${at.index}`)) {
            swept.add(`${at.list}:${at.index}`)
            const step = quick(at, lists.value?.[at.list]?.stacks[at.index] ?? null, around())
            if (sweeps(step, at)) shifted(step)
        }
        const s = spread.value, h = held.value, stack = heldStack.value
        if (!s || !h || !stack) return
        if (joins(s, h, stack, at, settled.value?.[at.list]?.stacks[at.index] ?? null, stack.count))
            spread.value = { ...s, slots: [...s.slots, at] }
    }

    // The button let go on a spread: over one slot, the click it began; over more, what's held laid across them.
    function spreadEnd() {
        const s = spread.value, h = held.value, stack = heldStack.value
        spread.value = null
        if (!s || !h || !stack) return
        if (s.slots.length < 2) {
            apply(click(h, { slot: s.start.slot, stack: s.start.stack, button: s.button, shift: false }, live))
            return
        }
        const { each, left } = share(s, stack.count)
        problem.value = null
        held.value = left > 0 ? { from: h.from, count: left } : null
        for (const to of s.slots) { // in order, on one connection, so the server lays them as shown
            const move: Outgoing = { kind: "inventory.move", request: { from: h.from, to: to, count: each } }
            predict(move)
            send(move).catch((err) => { fail(err); predicted.value = null })
        }
    }

    /** The mouse let go: a drag ends over whatever is under it. */
    function release(e: MouseEvent, under: Element | null) {
        swept = null
        if (spread.value) return spreadEnd()
        const start = pressed
        pressed = null
        if (!start || Math.hypot(e.clientX - start.x, e.clientY - start.y) < DRAG || !under) return
        const target = under.closest<HTMLElement>("[data-list][data-index]")
        if (target) {
            const at = { list: target.dataset.list!, index: Number(target.dataset.index) }
            const there = lists.value?.[at.list]?.stacks[at.index] ?? null
            if (given.value) slot(at, there, "left", false, e)
            else apply(click(held.value, { slot: at, stack: there, button: "left", shift: false }, live))
        } else if (under.closest("[data-bin]")) {
            bin()
        } else if (!under.closest("[data-panel]")) {
            away()
        }
    }

    return {
        lists: lists,
        held: held,
        carried: carried,
        cursor: cursor,
        problem: problem,
        busy: computed(() => held.value !== null || given.value !== null),
        slot: slot,
        catalogue: catalogue,
        bin: bin,
        away: away,
        key: key,
        enter: enter,
        release: release,
        /** Put anything still carried back, as the screen closes. */
        drop() { held.value = null; given.value = null; spread.value = null },
    }
}

export type CarryHandle = ReturnType<typeof Carry>
