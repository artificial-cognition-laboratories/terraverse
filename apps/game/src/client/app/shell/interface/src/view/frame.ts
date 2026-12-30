/**
 * A mod's piece, in its sandboxed frame (sprint 187): Vue and the kit, its mod's bundle loaded from what
 * the server sent (shell://view/), and the one piece the page asked for mounted with the props the page
 * sends. What it asks for, its size and its failures go back to the page; nothing else here reaches out.
 */
import * as Vue from "vue"
import { createApp, h, nextTick, reactive, readonly, type Component } from "vue"
import { Button, Heading, Meter, Notice, Panel, Progress, Readout, Section } from "../kit"
import { protocol, type FromFrame, type Moment } from "./protocol.ts"
import "../theme.css"

// what a mod's bundle reads for `vue` and `@terraverse/view` (terra: build/view.ts)
Reflect.set(globalThis, "__terraVue", Vue)
// (a film's moment, sprint 207: what `useFilm()` gives a piece over one)
const moment = reactive({ t: 0, seconds: 0 })
Reflect.set(globalThis, "__terraView", Object.freeze({ useFilm: () => readonly(moment) }))

/** The kit's components, in every piece without an import: as library/types/view.d.ts says. */
const KIT: Record<string, Component> = { Button: Button, Heading: Heading, Meter: Meter, Notice: Notice, Panel: Panel, Progress: Progress, Readout: Readout, Section: Section }

const send = (message: FromFrame) => window.parent.postMessage(message, "*")

window.addEventListener("error", e => send({ type: "error", message: String(e.message) }))
window.addEventListener("unhandledrejection", e => send({ type: "error", message: String(e.reason) }))

async function main(): Promise<void> {
    const [prefix, piece] = location.hash.slice(1).split("/").map(decodeURIComponent)
    if (!prefix || !piece) throw new Error(`a frame is for a piece: ${location.hash}`)
    const style = document.createElement("link")
    style.rel = "stylesheet"
    style.href = `shell://view/${prefix}--view.css`
    document.head.append(style)
    const bundle: unknown = await import(/* @vite-ignore */ `shell://view/${prefix}--view.js`)
    const pieces: unknown = typeof bundle === "object" && bundle !== null ? Reflect.get(bundle, "pieces") : undefined
    const found: unknown = typeof pieces === "object" && pieces !== null ? Reflect.get(pieces, piece) : undefined
    const component: unknown = typeof found === "object" && found !== null ? Reflect.get(found, "component") : undefined
    if (!isComponent(component)) throw new Error(`${prefix}'s view has no piece ${piece}`)
    const shown = component

    // its events, each its `defineEmits`, posted to the page as they happen
    const emits: unknown = Reflect.get(component, "emits")
    const names: string[] = Array.isArray(emits) ? emits.filter((e): e is string => typeof e === "string") : []
    const listeners = Object.fromEntries(names.map(name => [
        `on${name.charAt(0).toUpperCase()}${name.slice(1)}`,
        (...args: unknown[]) => send({ type: "event", name: name, args: JSON.parse(JSON.stringify(args)) }),
    ]))

    const props = reactive<Record<string, unknown>>({})
    let mounted = false
    const app = createApp({ render: () => h(shown, { ...props, ...listeners }) })
    for (const [name, kit] of Object.entries(KIT)) app.component(name, kit)
    app.config.errorHandler = e => send({ type: "error", message: String(e) })

    window.addEventListener("message", e => {
        if (e.source !== window.parent) return
        const message = protocol.toFrame(e.data)
        if (!message) return
        for (const key of Object.keys(props)) if (!(key in message.props)) Reflect.deleteProperty(props, key)
        Object.assign(props, message.props)
        if (message.moment) Object.assign(moment, { t: message.moment.t, seconds: message.moment.seconds })
        // first props, then drawn: a piece never sees itself without them
        if (!mounted) {
            mounted = true
            app.mount("#piece")
        }
        if (message.moment) void drawnAt(message.moment)
    })

    const root = document.getElementById("piece")
    if (!root) throw new Error("frame.html has no #piece")
    new ResizeObserver(() => send({ type: "size", width: Math.ceil(root.offsetWidth), height: Math.ceil(root.offsetHeight) })).observe(root)
    send({ type: "ready" })
}

/** Drawn as it is at a film's moment: its CSS animations held there too, whatever the clock's doing. */
async function drawnAt(at: Moment): Promise<void> {
    await nextTick()
    for (const a of document.getAnimations()) {
        a.pause()
        a.currentTime = at.t * 1000
    }
    await document.fonts.ready
    send({ type: "painted", n: at.n })
}

/** A compiled .vue file is an object: what its bundle says is one is mounted as one. */
function isComponent(v: unknown): v is Component {
    return typeof v === "object" && v !== null
}

main().catch((e: unknown) => send({ type: "error", message: e instanceof Error ? e.message : String(e) }))
