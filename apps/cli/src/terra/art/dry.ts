import { err } from "../../errors"
import { Api } from "../../runtime/api"
import type { ArtSource, ContentTable } from "../../runtime/api/content"
import { Channel } from "../../runtime/channel"
import { Globals } from "../../runtime/globals"
import { Loader } from "../../runtime/loader"
import { Running } from "../../runtime/running"
import { MemoryWire, Op } from "../../runtime/wire"
import type { ManifestData } from "../project/types"

// Each load imports its bundles afresh, as `server.js?load=N`: a process that loads twice must run its mods' code
// again, not reuse the module it cached the first time. Counted for the process, not for each DryRun: prepare's
// bake loads once, and terra view or terra art then loads again with a DryRun of its own, which counting from 1
// would hand the bake's modules, their declarations already made in the bake's runtime.
let loads = 0

/** A mod's line of log while it loaded. */
export type DryLog = { readonly mod: string; readonly text: string }

/**
 * DryRun — a prepared server's mods loaded as the sidecar loads them, with no engine: the
 * real API over a wire that goes nowhere. What they declare is what the engine would be
 * sent. Art is drawn (`art`: terra prepare's bake, its cache), or found baked (`terra art`,
 * after preparing), into their built folders, as the sidecar then finds it.
 */
export function DryRun(opts: { art: ArtSource }) {
    async function load(manifest: ManifestData) {
        loads++
        const mods = manifest.mods.map(m => (m.server ? { ...m, server: `${m.server}?load=${loads}` } : m))
        const memory = MemoryWire({ answer: () => { throw err("NOT_RUNNING", { detail: "a mod asked the universe something while it loaded, and a dry run has none" }) } })
        const channel = Channel({ wire: memory.wire })
        const running = Running({ channel: channel })
        const api = Api({ channel: channel, running: running, mods: mods, art: opts.art })
        const loader = Loader({ running: running })
        const globals = Globals({ api: api, channel: channel, running: running })
        const restore = globals.install()
        // what Channel.log wrote: [level, mod, text]
        const logs = (): DryLog[] => memory.written().flatMap(f => {
            if (f.op !== Op.log || !Array.isArray(f.payload)) return []
            const [, mod, text]: unknown[] = f.payload
            return typeof mod === "string" && typeof text === "string" ? [{ mod: mod, text: text }] : []
        })
        try {
            await loader.load(mods)
        } catch (error) {
            // what the mod threw went to its log: that's what the person needs to read
            const said = logs().map(l => `${l.mod}: ${ownLines(l.text)}`).join("\n")
            throw said ? err("MOD_LOAD_FAILED", { detail: said }) : error
        } finally {
            restore()
        }
        const table = api.seal()
        // what they declared that only the runtime knows: the scenes (terra view draws them) and what they place: things, styles, prefabs
        return { table: table, logs: logs(), scenes: api.content.scenes(), films: api.content.films(), lib: api.content.lib }
    }

    return { load: load }
}

export type DryRunT = ReturnType<typeof DryRun>

/** terra's own source, as stack frames name it (from source, or inside the compiled binary). */
const TERRA = new URL("../../", import.meta.url).pathname

/** A failure as the mod's author needs it: the message and the mod's own frames, not terra's. */
function ownLines(text: string): string {
    return text.split("\n").filter(l => !/^\s+at /.test(l) || !(l.includes(TERRA) || l.includes("$bunfs"))).join("\n")
}
