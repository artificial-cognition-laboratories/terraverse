import { inject, reactive, type InjectionKey } from "vue"
import type { Account, FilmState, BridgeHandle, ChatLine, LogLevel, World, Social, ItemInfo, Loading, Mode, PlanetariumHover, PlanetariumMessage, ScreenName, StateSections, UiValues } from "../bridge"

type Sections = { [S in keyof StateSections]: StateSections[S] | null }
type Ui = { [K in keyof UiValues]: UiValues[K] | null }

/**
 * Everything the engine has told the page, kept reactive. A section is null
 * until the engine first sends it: components render nothing rather than
 * invent a value.
 */
export function GameStore(opts: { bridge: BridgeHandle }) {
    const empty = (): Sections => ({ hud: null, player: null, mapPose: null, hotbar: null, flight: null, tools: null, library: null, inventory: null, storage: null })
    const noUi = (): Ui => ({ arms: null, "arms.held": null, "arms.spout": null, dig: null, commands: null, wiki: null, discovered: null, weather: null, travel: null, body: null, creative: null, map: null, map_position: null, mod_hud: null, mod_panels: null, station: null, keys: null, music: null, stock: null, prompt: null, toast: null, death: null })
    const store = reactive({
        mode: null as Mode | null,
        error: null as string | null,
        /** The shot that has the camera, its moment (film/FilmLayer.vue); null while the player has. */
        film: null as FilmState | null,
        screen: null as ScreenName | null,
        /** The list the palette opened on (the key that opened it: "", ":" or ">"), while it's the screen. */
        palette: "",
        /** This game's chat, as it came; the last CHAT_KEPT lines. */
        chat: [] as (ChatLine & { at: number })[],
        /** What the engine logged for the palette's Developer log (never chat); the last LOG_KEPT. */
        log: [] as { level: LogLevel; text: string; at: number }[],
        /** Your worlds, as the menu last listed them: the palette's # in game, where the menu's not there to ask. */
        worlds: null as World[] | null,
        /** Where to go once this world's left (the palette's #, a game's Play): the menu goes there as it opens. */
        hop: null as Hop | null,
        /** The ArcLabs account; lives across menu and game. */
        account: null as Account | null,
        /** Friends, presence, invites; null while signed out (and before the engine says). */
        social: null as Social | null,
        items: {} as Record<string, ItemInfo>,
        state: empty(),
        /** What game Lua set for this page (player:set_ui), by key. */
        ui: noUi(),
        /** The last place clicked on the Planetarium, while it's shown. */
        sceneHover: null as number | null,
        picked: null as Omit<Extract<PlanetariumMessage, { event: "picked" }>, "kind" | "event"> | null,
        clock: null as { date: number; running: boolean } | null, // the planet viewer's clock, while it runs
        making: null as Loading | null, // a body the planet viewer is making: how far, by stage, till it's shown
        entering: null as Loading | null, // the world being entered: how far, by stage, till its first frame
        /** The body under the mouse on the Planetarium, while it's shown. */
        hover: null as PlanetariumHover | null,
        /** The last body a double click on the Planetarium flew to (its id; "star"), once: a page takes it. */
        chosen: null as string | null,
    })

    // Messages carry every change after this; the first answer fills the gap
    // when nothing has changed since the engine started.
    if (opts.bridge.connected) {
        void opts.bridge.send("account.get", {}).then((account) => { store.account ??= account })
        void opts.bridge.send("social.get", {}).then((social) => { store.social ??= social })
    }

    opts.bridge.on((message) => {
        switch (message.kind) {
            case "film":
                store.film = message.value
                break
            case "mode":
                store.mode = message.mode
                if (message.mode === "menu") {
                    store.state = empty() // the session is over
                    store.ui = noUi()
                    store.screen = null
                    store.chat = []
                }
                break
            case "error":
                store.error = message.message
                break
            case "entering":
                store.entering = message.loading
                break
            case "screen":
                store.screen = message.screen
                store.palette = message.with?.prefix ?? ""
                break
            case "chat":
                store.chat = [...store.chat.slice(1 - CHAT_KEPT), { ...message.line, at: Date.now() }]
                break
            case "log":
                store.log = [...store.log.slice(1 - LOG_KEPT), { level: message.level, text: message.text, at: Date.now() }]
                break
            case "scene":
                store.sceneHover = message.index
                break
            case "planetarium":
                switch (message.event) {
                    case "picked": store.picked = { latitude: message.latitude, longitude: message.longitude, cell: message.cell }; break
                    case "time": store.clock = { date: message.date, running: message.running }; break
                    case "hovered": store.hover = message.body; break
                    case "chosen": store.chosen = message.body; break
                    case "making": store.making = message.loading; break
                }
                break
            case "account":
                store.account = message.account
                break
            case "social":
                store.social = message.social
                break
            case "items":
                Object.assign(store.items, message.items)
                break
            case "state": // sections are replaced whole
                switch (message.section) {
                    case "hud": store.state.hud = message.value; break
                    case "player": store.state.player = message.value; break
                    case "mapPose": store.state.mapPose = message.value; break
                    case "hotbar": store.state.hotbar = message.value; break
                    case "tools": store.state.tools = message.value; break
                    case "library": store.state.library = message.value; break
                    case "inventory": store.state.inventory = message.value; break
                    case "storage": store.state.storage = message.value; break
                }
                break
            case "ui":
                switch (message.key) {
					case "map": store.ui.map = message.value; break
					case "map_position": store.ui.map_position = message.value; break
					case "creative": store.ui.creative = message.value; break
                    case "weather": store.ui.weather = message.value; break
                    case "travel": store.ui.travel = message.value; break
                    case "body": store.ui.body = message.value; break
                    case "wiki": store.ui.wiki = message.value; break
                    case "discovered": store.ui.discovered = message.value; break
                    case "commands": store.ui.commands = message.value; break
                    case "dig": store.ui.dig = message.value; break
                    case "arms": store.ui.arms = message.value; break
                    case "arms.held": store.ui["arms.held"] = message.value; break
                    case "arms.spout": store.ui["arms.spout"] = message.value; break
                    case "mod_hud": store.ui.mod_hud = message.value; break
                    case "mod_panels": store.ui.mod_panels = message.value; break
                    case "station": store.ui.station = message.value; break
                    case "prompt": store.ui.prompt = message.value; break
                    case "death": store.ui.death = message.value; break
                    case "toast": store.ui.toast = message.value; break
                    case "stock": store.ui.stock = message.value; break
                    case "music": store.ui.music = message.value; break
                    case "keys": store.ui.keys = message.value; break
                }
                break
        }
    })

    return store
}

const CHAT_KEPT = 200
const LOG_KEPT = 500

/** A place the menu enters as it opens: one of your worlds (its path), or a game the install ships (its name). */
export type Hop = { world: string } | { game: string }

export type GameStoreHandle = ReturnType<typeof GameStore>

export const STORE: InjectionKey<GameStoreHandle> = Symbol("store")

export function useStore() {
    const store = inject(STORE)
    if (!store) throw new Error("useStore() outside the app: the store was not provided")
    return store
}
