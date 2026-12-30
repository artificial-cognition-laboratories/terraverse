import { err } from "../../../errors"
import type { ChannelT } from "../../channel"
import type { RunningT } from "../../running"
import { Call } from "../../wire"
import { checks } from "../checks"
import type { PanelsT } from "./panels"

/** The game's own HUD pieces a mod may hide (ui.stock). */
const HIDEABLE = ["health", "breath", "hotbar", "crosshair"]

/** A mod's own pieces, by name ("horde:points"): a panel, a HUD piece or a film's (its view/, as prepared). */
export type Pieces = ReadonlyMap<string, "panel" | "hud" | "film">

export type Anchor = "top-left" | "top" | "top-right" | "left" | "crosshair" | "right" | "bottom-left" | "bottom" | "bottom-right"
const ANCHORS: readonly string[] = ["top-left", "top", "top-right", "left", "crosshair", "right", "bottom-left", "bottom", "bottom-right"]

/** The game's own pieces, and their props: what a mod shows without a .vue file of its own. */
const STOCK: Record<string, (p: object) => string | null> = {
    "ui:counter": p => (is(p, "label", "string") && is(p, "value", "number") ? null : "{ label: string, value: number, unit? }"),
    "ui:bar": p => (is(p, "label", "string") && is(p, "value", "number") ? null : "{ label: string, value: 0–1 }"),
    "ui:text": p => (is(p, "text", "string") ? null : "{ text: string }"),
    "ui:list": p => (Array.isArray(Reflect.get(p, "rows")) ? null : "{ title?, rows: [string, string][] }"),
    "ui:summary": p => (is(p, "title", "string") && Array.isArray(Reflect.get(p, "rows")) ? null : "{ title, rows: [string, string][], button? }"),
}

function is(props: object, key: string, type: "string" | "number"): boolean {
    return typeof Reflect.get(props, key) === type
}

/**
 * PlayerUi — what a mod shows one player (`player.ui`): pieces on their HUD, at anchors the game lays out,
 * and toasts. Each mod's pieces are its own: two mods may both show a "ui:counter".
 */
export function PlayerUi(opts: { name: string; channel: ChannelT; running: RunningT; pieces: Pieces; panels: PanelsT; track: (name: unknown) => string; here: () => void }) {
    function hud(piece: unknown, props: unknown, e?: { at?: unknown; as?: unknown }): void {
        opts.here()
        if (typeof piece !== "string") throw err("ARGUMENT_INVALID", { detail: "a HUD piece is named: \"ui:counter\", or one of your mod's" })
        const id = e?.as === undefined ? piece : String(e.as)
        const mod = opts.running.current()
        if (props === null) {
            opts.channel.tell(Call["ui.hud.remove"], opts.name, mod, id)
            return
        }
        const at = e?.at ?? "top-right"
        if (typeof at !== "string" || !ANCHORS.includes(at)) throw err("ARGUMENT_INVALID", { detail: `there's no anchor ${JSON.stringify(at)}: ${ANCHORS.join(", ")}` })
        const json = checks.data(props, `${piece}'s props`)
        const stock = STOCK[piece]
        if (piece.startsWith("ui:")) {
            if (!stock) throw err("ARGUMENT_INVALID", { detail: `the game has no piece ${piece}: ${Object.keys(STOCK).join(", ")}` })
            if (typeof props !== "object" || props === null) throw err("ARGUMENT_INVALID", { detail: `${piece}'s props are an object` })
            const wrong = stock(props)
            if (wrong) throw err("ARGUMENT_INVALID", { detail: `${piece} takes ${wrong}` })
        } else {
            const kind = opts.pieces.get(piece)
            if (kind === undefined) throw err("ARGUMENT_INVALID", { detail: `no mod has the piece ${piece}: a HUD piece is view/hud/<name>.vue, shown as "<prefix>:<name>"` })
            if (kind !== "hud") throw err("ARGUMENT_INVALID", { detail: `${piece} is a ${kind === "film" ? "film's (view/film/)" : "panel (view/): player.ui.open shows it"}, not a HUD piece (view/hud/)` })
        }
        opts.channel.ask(Call["ui.hud"], opts.name, mod, id, at, piece, json)
    }

    function toast(text: unknown, e?: { seconds?: unknown }): void {
        opts.here()
        const seconds = e?.seconds ?? 3
        if (typeof seconds !== "number" || !(seconds > 0)) throw err("ARGUMENT_INVALID", { detail: "a toast lasts some seconds" })
        opts.channel.tell(Call["ui.toast"], opts.name, String(text), seconds)
    }

    /** The game's own track, round and round in place of the playlist ("horde:shredder": assets/music/shredder.mp3); null, the playlist again. */
    function music(name: unknown): void {
        opts.here()
        if (name === null) return opts.channel.tell(Call["ui.music"], opts.name, "", "")
        const file = opts.track(name)
        opts.channel.tell(Call["ui.music"], opts.name, file, String(name))
    }

    /** The game's own HUD pieces your game draws its own of, hidden ({ health: false }); left out, shown. */
    function stock(e: unknown): void {
        opts.here()
        if (typeof e !== "object" || e === null) throw err("ARGUMENT_INVALID", { detail: "stock takes { health?, breath?, hotbar?, crosshair? }" })
        const shown: Record<string, boolean> = {}
        for (const [k, v] of Object.entries(e)) {
            if (!HIDEABLE.includes(k)) throw err("ARGUMENT_INVALID", { detail: `the game has no HUD piece ${k}: ${HIDEABLE.join(", ")}` })
            if (typeof v !== "boolean") throw err("ARGUMENT_INVALID", { detail: `${k} is shown (true) or not (false)` })
            shown[k] = v
        }
        opts.channel.tell(Call["ui.stock"], opts.name, JSON.stringify(shown))
    }

    return Object.freeze({
        hud: hud,
        toast: toast,
        music: music,
        stock: stock,
        open: (panel: unknown, props: unknown, e?: { title?: unknown; frame?: unknown }) => opts.panels.open(opts.name, opts.here, panel, props, e),
    })
}
