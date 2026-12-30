import type { ManifestMod } from "../terra"
import type { ApiT } from "./api"
import { packedItem } from "./api/content/packed"
import type { ChannelT } from "./channel"
import type { GlobalsT } from "./globals"
import type { LoaderT } from "./loader"
import { Level } from "./wire"

type LifecycleOpts = {
    mods: readonly ManifestMod[]
    channel: ChannelT
    api: ApiT
    loader: LoaderT
    globals: GlobalsT
    /** Run once what the mods declared is sealed, before the first window. */
    sealed?: () => void
}

/**
 * Lifecycle — the sidecar's life: load every mod, send what they declared, then run each
 * window the engine opens until it says stop.
 */
export function Lifecycle(opts: LifecycleOpts) {
    async function run(): Promise<void> {
        // Ctrl-C in the terminal, or a SIGTERM to the whole process group (`timeout`, a service
        // manager), reaches this sidecar too: the engine stops it itself, in order (Op.stop), never a
        // signal ahead of it. If the engine dies instead, its pipe closing ends this.
        const ignore = () => {}
        process.on("SIGINT", ignore)
        process.on("SIGTERM", ignore)
        const restore = opts.globals.install()
        try {
            // the runtime's own start (since its process began), each mod's load, then sealing what
            // they declared: what a world's start waits on here (perf:boot reads them from the engine's log)
            opts.channel.log(Level.info, "", `runtime up in ${performance.now().toFixed(0)} ms`)
            await opts.loader.load(opts.mods)
            const sealing = performance.now()
            const content = opts.api.seal()
            opts.channel.log(Level.info, "", `content sealed in ${(performance.now() - sealing).toFixed(0)} ms`)
            opts.channel.content({ ...content, items: content.items.map(packedItem) })
            opts.sealed?.()
            for (;;) {
                const step = opts.channel.next()
                if (step === "stop") return
                await opts.channel.window(() => opts.api.step(step))
            }
        } finally {
            restore()
            process.off("SIGINT", ignore)
            process.off("SIGTERM", ignore)
        }
    }

    return { run: run }
}

export type LifecycleT = ReturnType<typeof Lifecycle>
