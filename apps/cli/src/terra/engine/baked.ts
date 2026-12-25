import { existsSync, readdirSync, readFileSync, statSync, writeFileSync } from "node:fs"
import { join } from "node:path"

/**
 * Whether a server folder's .terra/assets is still what a bake would make, by a key over
 * everything the bake reads: the engine (its drawing), its own blocks and what they're drawn from (the
 * share's world/: blocks.json's tiles, crops.json's sprites), the textures it's staged with (the materials
 * painted among them), and the folder's prepared mods. Kept beside
 * the assets, so a prepare that changed none of them doesn't draw everything again.
 */
export function BakeKey(opts: { bin: string; share: string }) {
    /** The key a bake of `folder` would be made from now. */
    function of(folder: string): string {
        const hash = new Bun.CryptoHasher("sha256")
        hash.update(`version ${VERSION}\n`)
        file(hash, "engine", opts.bin)
        for (const dir of SHARED) tree(hash, dir, join(opts.share, dir))
        file(hash, "manifest", join(folder, ".terra", "manifest.json"))
        tree(hash, "build", join(folder, ".terra", "build"))
        return hash.digest("hex")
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

    return { of: of, current: current, keep: keep }
}

export type BakeKeyT = ReturnType<typeof BakeKey>

/** Bumped when what's keyed changes meaning. */
const VERSION = 2 // (2: the engine's own blocks keyed, world/; a tile changed in blocks.json kept the old bake, 2026-12-24)

/** Where the key is kept, in .terra/assets. */
const KEPT = "bake.key"

/** The engine's share folders a bake reads: its blocks, and the textures they're drawn from. */
const SHARED = ["world", "textures", join("games", "terraverse", "textures")]

type Hasher = InstanceType<typeof Bun.CryptoHasher>

/** A file's name and bytes into the key; a missing one as missing. */
function file(hash: Hasher, name: string, path: string): void {
    hash.update(`${name}\n`)
    hash.update(existsSync(path) ? readFileSync(path) : "(missing)")
    hash.update("\n")
}

/** Every file under `root`, in a fixed order, by path and bytes. */
function tree(hash: Hasher, name: string, root: string): void {
    if (!existsSync(root)) return file(hash, name, root)
    const walk = (dir: string, rel: string): void => {
        for (const entry of readdirSync(dir).sort()) {
            const path = join(dir, entry)
            if (statSync(path).isDirectory()) walk(path, `${rel}/${entry}`)
            else file(hash, `${rel}/${entry}`, path)
        }
    }
    walk(root, name)
}
