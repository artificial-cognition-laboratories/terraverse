import { existsSync } from "node:fs"
import type { ConfigsT } from "../configs"
import { Frame, type FrameT } from "../frame"
import { settings } from "../settings"
import { Typegen, type TypegenT } from "../typegen"
import type { PackagesT } from "../packages"
import type { ManifestData, Mod, PrepareStep, ServerConfigData } from "../types"
import { ServerConfig } from "./config"
import { Bake } from "./bake"
import { Build } from "./build"
import { Manifest } from "./manifest"
import { Mods } from "./mods"
import { Worlds } from "./worlds"

type ServerOpts = {
    root: string
    frame: FrameT
    packages: PackagesT
    configs: ConfigsT
    typegen: TypegenT
    /** Its blocks and items baked by the engine (.terra/assets), from the folder prepared. */
    bake: (folder: string) => Promise<"baked" | "unchanged">
}

/**
 * Server — what a server project has that other kinds don't: the mods it runs, built for
 * the sidecar, and its worlds. Hangs off the Project, as the server kind's extension.
 */
export function Server(opts: ServerOpts) {
    const mods = Mods({ root: opts.root, packages: opts.packages, configs: opts.configs })
    const build = Build({ frame: opts.frame })
    const manifest = Manifest({ frame: opts.frame })
    const bake = Bake({ frame: opts.frame })
    const worlds = Worlds({ root: opts.root })
    const config = ServerConfig({ root: opts.root, configs: opts.configs })

    /** Its mods found, ordered and built, their art baked, and the manifest written. */
    async function prepare(e: { name: string; progress: (step: PrepareStep) => void; assets: "bake" | "skip" }): Promise<{ config: ServerConfigData; mods: Mod[]; manifest: ManifestData }> {
        const read = await config.read(e.name)
        e.progress("mods")
        const found = await mods.read()
        // what each mod runs with, checked before any of them does
        const chosen = settings.resolve(found, read.settings)
        await opts.typegen.settings(settings.types.server(found))
        // a local mod is edited here, so its editor needs its types as much as the server's
        for (const mod of found.filter(m => m.local)) {
            const builtOn = found.filter(m => mod.needs.includes(m.name))
            await Typegen({ frame: Frame({ root: mod.root }) }).write("mod", settings.types.mod(mod.settings, builtOn, mod.root) + await build.types(mod))
        }
        e.progress("build")
        bake.keep()
        const built = await build.run(found, chosen)
        const data: ManifestData = { version: 1, rules: read.rules, mods: built }
        e.progress("bake")
        await bake.run(data, found)
        // the sidecar reloads when the manifest's written, and everything it loads is there by then
        await manifest.write(data)
        // last: the engine boots what's prepared and draws every block and item into what the game reads (sprint 198)
        if (e.assets === "bake") {
            e.progress("assets")
            await opts.bake(opts.root)
        }
        return { config: read, mods: found, manifest: data }
    }

    /**
     * Its art baked, if it isn't: a folder prepared by a terra older than its art (or than
     * baking) is baked here, once, rather than refused at the boot that finds it so.
     */
    async function baked(data: ManifestData, b: { inBake: boolean }): Promise<boolean> {
        const art = bake.current(data)
        // inside a bake, the assets are what's being made: baking them here would start another, forever
        const assets = b.inBake || existsSync(`${opts.frame.path("assets")}/assets.json`)
        if (art && assets) return false
        if (!art) await bake.run(data, [])
        if (!assets) await opts.bake(opts.root)
        return true
    }

    return {
        prepare: prepare,
        baked: baked,
        config: config,
        manifest: manifest,
        worlds: worlds,
    }
}

export type ServerT = ReturnType<typeof Server>
