import { existsSync, readFileSync, rmSync, writeFileSync } from "node:fs"
import { isAbsolute, join, resolve } from "node:path"
import { Key, type DigestsT, type KeyT } from "../../inputs"
import type { FrameT } from "../frame"
import type { PackagesT } from "../packages"
import type { SettingValue } from "../settings"
import type { Mod } from "../types"

type FreshOpts = {
    root: string
    frame: FrameT
    packages: PackagesT
    digests: DigestsT
    /** The program terra is: what prepares, so what's prepared follows from it. */
    exec: string
    /** The engine's side of a bake, as one key (engine/baked.ts). */
    engine: () => string
}

type Chosen = ReadonlyMap<string, Readonly<Record<string, SettingValue>>>

/**
 * Fresh — whether a server is already prepared from exactly what's here now: its files, its mods',
 * terra's own and the engine's drawing, by content, in one key kept in .terra/. A prepare that would
 * make the same again is then nothing at all. The key goes before anything is made and is written
 * last, so a prepare that fails, or is killed, is never taken for a whole one.
 */
export function Fresh(opts: FreshOpts) {
    const kept = opts.frame.path("key")

    /** The key a prepare would have now. */
    async function key(mods: readonly Mod[], chosen: Chosen): Promise<string> {
        const key = Key({ digests: opts.digests })
        self(key, opts.exec)
        key.value("engine", opts.engine())
        key.tree("server", opts.root, NOT_INPUTS)
        await libraries(key, opts.root)
        for (const mod of mods) {
            key.value("mod", JSON.stringify([mod.name, mod.prefix, mod.version, mod.needs, chosen.get(mod.name) ?? {}]))
            key.tree("files", mod.root, NOT_INPUTS)
            // (the art a published mod carries, taken by the bake)
            key.file("baked", join(mod.root, "baked", "baked.json"))
            await libraries(key, mod.root)
        }
        return key.end()
    }

    /** What a package bundles that isn't a mod: local ones by their files, the rest pinned by the lock among its own. */
    async function libraries(key: KeyT, root: string): Promise<void> {
        const pkg = await opts.packages.read(join(root, "package.json"))
        for (const [name, spec] of Object.entries(pkg.dependencies)) {
            if (!spec.startsWith("file:")) continue
            const at = spec.slice(5)
            const folder = isAbsolute(at) ? at : resolve(root, at)
            if (!existsSync(join(folder, "mod.config.ts"))) key.tree(`library ${name}`, folder, NOT_INPUTS)
        }
    }

    /** Whether what's in .terra/ was made from `key`, and is all there. */
    function is(key: string): boolean {
        return existsSync(kept) && readFileSync(kept, "utf8") === key
            && MADE.every(area => existsSync(opts.frame.path(area))) && existsSync(join(opts.frame.path("assets"), "assets.json"))
    }

    /** Something's about to be made again: what's there is no longer whole. */
    function begin(): void {
        rmSync(kept, { force: true })
    }

    function keep(key: string): void {
        writeFileSync(kept, key)
    }

    return { key: key, is: is, begin: begin, keep: keep }
}

export type FreshT = ReturnType<typeof Fresh>

/** What a prepare leaves that a world boots from. */
const MADE = ["manifest", "build", "assets"] as const

/** What's made or played, never read by a prepare: a server's worlds (`save`), and a mod's `baked`, told by its index. */
const NOT_INPUTS: ReadonlySet<string> = new Set(["node_modules", ".terra", ".git", "/save", "/baked"])

/** terra's own source, when it runs from it (terral); a compiled one has none on disk. */
const SOURCE = resolve(import.meta.dir, "../../..")

/**
 * terra itself. From source, its files (what it imports of the game's tables is the share's, which the
 * engine's key has); compiled, the program.
 */
function self(key: KeyT, exec: string): void {
    if (existsSync(join(SOURCE, "terra", "terra.ts"))) {
        key.tree("terra", SOURCE)
        key.file("terra's lock", resolve(SOURCE, "../bun.lock"))
        key.value("bun", Bun.version)
    } else key.file("terra", exec)
}
