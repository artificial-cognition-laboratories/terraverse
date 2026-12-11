import type { ManifestMod } from "../terra"
import type { ApiT } from "./api"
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
}

/**
 * Lifecycle — the sidecar's life: load every mod, send what they declared, then run each
 * window the engine opens until it says stop.
 */
export function Lifecycle(opts: LifecycleOpts) {
    async function run(): Promise<void> {
        // Ctrl-C in the terminal reaches the whole process group: the engine stops this
        // sidecar itself, in order (Op.stop), never a signal ahead of it
        const ignore = () => {}
        process.on("SIGINT", ignore)
        const restore = opts.globals.install()
        try {
            // the runtime's own start (since its process began), each mod's load, then sealing what
            // they declared: what a world's start waits on here (perf:boot reads them from the engine's log)
            opts.channel.log(Level.info, "", `runtime up in ${performance.now().toFixed(0)} ms`)
            await opts.loader.load(opts.mods)
            const sealing = performance.now()
            const content = opts.api.seal()
            opts.channel.log(Level.info, "", `content sealed in ${(performance.now() - sealing).toFixed(0)} ms`)
            opts.channel.content(content)
            for (;;) {
                const step = opts.channel.next()
                if (step === "stop") return
                await opts.channel.window(() => opts.api.step(step))
            }
        } finally {
            restore()
            process.off("SIGINT", ignore)
        }
    }

    return { run: run }
}

export type LifecycleT = ReturnType<typeof Lifecycle>
