import { existsSync, readdirSync } from "node:fs"
import { join } from "node:path"
import { baked } from "../../../runtime/api/art"
import { DryRun } from "../../art"
import type { FrameT } from "../frame"
import type { ManifestData, Mod } from "../types"

/**
 * Bake — a server's mods loaded once, with no engine, so every picture and held shape they
 * declare is drawn now (into each built mod's art/, with its index) and never at a boot
 * (runtime/api/art/store.ts). Whatever was baked before is taken into .terra/art first, by
 * key: the build being replaced's, and the baked/ a published mod carries. Only what
 * changed is drawn again.
 */
export function Bake(opts: { frame: FrameT }) {
    const cache = opts.frame.path("art")
    const dry = DryRun({ art: { kind: "draw", cache: cache } })

    /** What the last build baked, kept before a build replaces it (a world's server folder is copied with its build, not its cache). */
    function keep(): void {
        const build = opts.frame.path("build")
        if (!existsSync(build)) return
        for (const mod of readdirSync(build)) baked.harvest(join(build, mod, "art"), cache)
    }

    /** Every mod's art drawn (or found) into its build. `mods`: their sources, for the bake each may carry. */
    async function run(manifest: ManifestData, mods: readonly Mod[]): Promise<void> {
        for (const mod of mods) baked.harvest(join(mod.root, "baked"), cache)
        await dry.load(manifest)
        // (a mod that drew nothing is baked too: a boot doesn't take it for one never baked)
        for (const mod of manifest.mods) if (mod.server !== null) baked.none(mod.root)
    }

    /** Whether every built mod's art is baked, by this terra's art version. */
    function current(manifest: ManifestData): boolean {
        return manifest.mods.every(m => m.server === null || baked.current(m.root))
    }

    return { keep: keep, run: run, current: current }
}

export type BakeT = ReturnType<typeof Bake>
