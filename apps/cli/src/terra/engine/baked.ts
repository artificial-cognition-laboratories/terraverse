import { existsSync, readFileSync, writeFileSync } from "node:fs"
import { join } from "node:path"
import { Key, type DigestsT } from "../inputs"

/**
 * Whether a server folder's .terra/assets is still what a bake would make, by a key over everything
 * the bake's pictures come from: the engine's drawing, the share's tables and textures, and what the
 * folder's mods declare. Kept beside the assets, so a mod whose logic changed, or an engine whose
 * drawing didn't, draws nothing again.
 */
export function BakeKey(opts: { engine: string; share: string; digests: DigestsT }) {
    /** The engine's side of every bake: how it draws, and what it draws its own blocks from. */
    function engine(): string {
        const key = Key({ digests: opts.digests })
        key.value("version", String(VERSION))
        // what the engine's drawing was built from, written beside it as it's linked (cmake/Modules/
        // BakeSources.cmake); an engine built before that is known only by its whole self
        const sources = `${opts.engine}.bake`
        if (existsSync(sources)) key.file("sources", sources)
        else key.file("engine", opts.engine)
        for (const dir of SHARED) key.tree(dir, join(opts.share, dir))
        return key.end()
    }

    /** The key a bake would have now, of mods declaring `content` (server/declared.ts). */
    function of(content: string): string {
        const key = Key({ digests: opts.digests })
        key.value("engine", engine())
        key.value("content", content)
        return key.end()
    }

    /** Whether `folder`'s assets were baked from `key`. */
    function current(folder: string, key: string): boolean {
        const assets = join(folder, ".terra", "assets")
        const kept = join(assets, KEPT)
        return existsSync(join(assets, "assets.json")) && existsSync(kept) && readFileSync(kept, "utf8") === key
    }

    /** `folder`'s assets were just baked from `key`. */
    function keep(folder: string, key: string): void {
        writeFileSync(join(folder, ".terra", "assets", KEPT), key)
    }

    return { engine: engine, of: of, current: current, keep: keep }
}

export type BakeKeyT = ReturnType<typeof BakeKey>

/** Bumped when what's keyed changes meaning. */
const VERSION = 3 // (3: what the mods declare, not their code; the engine by its drawing's sources, not its binary)

/** Where the key is kept, in .terra/assets. */
const KEPT = "bake.key"

/** The engine's share folders a bake reads: its blocks, what they're made of, and the textures they're drawn from. */
const SHARED = ["world", "matter", "textures", join("games", "terraverse", "textures")]
