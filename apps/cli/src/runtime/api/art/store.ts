import { copyFileSync, existsSync, mkdirSync, readFileSync, readdirSync, rmSync, writeFileSync } from "node:fs"
import { join } from "node:path"
import { err } from "../../../errors"
import { png, type Raster } from "../../../image"
import type { ManifestMod } from "../../../terra"
import type { MediaT } from "../content/media"
import type { Voxels } from "./light"
import { vox } from "./vox"

/**
 * What art draws, as its pictures and held shapes come out: bump it whenever any of them
 * would come out different (light/, paint, a material's pattern), or the bake's files change
 * form (2: held shapes as .vox; 3: a cylinder voxelled within its own box, not its sphere), so every bake draws again.
 * tests/runtime/baked.test.ts pins what this version draws, and fails while it isn't bumped.
 */
export const ART_VERSION = 3

/**
 * A mod's baked art (its built folder's art/baked.json): each drawing by its key (key.ts). A held
 * shape is a .vox beside it (vox.ts), its origin and grain here, since .vox has no place for them.
 */
type Index = {
    readonly version: number
    readonly pictures: Record<string, { readonly file: string; readonly size: number }>
    readonly held: Record<string, Held>
}
type Held = { readonly file: string; readonly origin: Voxels["origin"]; readonly grain?: Voxels["grain"] }   // (grain left out: 16, as before there were grains)
const INDEX = "art/baked.json"

/**
 * baked — a bake's output, wherever it is: a built mod's art/, or the baked/ a published mod
 * carries (the same files, its index beside its pictures).
 */
export const baked = {
    /** The built mod at `root` baked, drawing nothing: its index, empty, says so (a boot looks there). */
    none(root: string): void {
        if (existsSync(join(root, INDEX))) return
        mkdirSync(join(root, "art"), { recursive: true })
        const index: Index = { version: ART_VERSION, pictures: {}, held: {} }
        writeFileSync(join(root, INDEX), JSON.stringify(index))
    },

    /** Whether the built mod at `root` has art baked by this terra's art version. */
    current(root: string): boolean {
        const path = join(root, INDEX)
        if (!existsSync(path)) return false
        return (JSON.parse(readFileSync(path, "utf8")) as Index).version === ART_VERSION
    },

    /**
     * What a bake left in `dir` (its index and pictures), taken into a bake's `cache` by key, so
     * nothing it drew is drawn again: an earlier build's, or a published mod's own. Drawn by
     * another art version, it's left: it would be drawn differently now.
     */
    harvest(dir: string, cache: string): void {
        const path = join(dir, "baked.json")
        if (!existsSync(path)) return
        const index = JSON.parse(readFileSync(path, "utf8")) as Index
        if (index.version !== ART_VERSION) return
        mkdirSync(cache, { recursive: true })
        for (const [key, p] of Object.entries(index.pictures)) {
            const to = join(cache, `${key}.png`)
            if (!existsSync(to) && existsSync(join(dir, p.file))) copyFileSync(join(dir, p.file), to)
        }
        for (const [key, h] of Object.entries(index.held)) {
            const to = join(cache, `${key}.held.json`)
            if (!existsSync(to) && existsSync(join(dir, h.file))) writeFileSync(to, JSON.stringify(readHeld(dir, h)))
        }
    },
}

/** Where art comes from: drawn, or looked up. Either way a drawing is found by its key. */
export type ArtStore = {
    /** The handle a block's texture or an item's icon takes (media.ts), for the loading mod. */
    picture(mod: ManifestMod, key: string, draw: () => Raster): object
    /** A shape as the hand holds it. */
    held(mod: ManifestMod, key: string, draw: () => Voxels): Voxels
    /** Every mod has loaded: what a bake made is written. */
    seal(): void
}

/**
 * Bake — art drawn, as terra prepare draws it (a dry run of the server's mods): each drawing
 * taken from `cache` (.terra/art, by key) if it's there, else drawn and kept there; and each
 * mod's index written into its built folder as it seals, which is what a boot reads. What the
 * cache held that this bake didn't use is let go. `cache` null: drawn every time, kept nowhere
 * (a test, a mod's art seen alone).
 */
export function Bake(opts: { media: MediaT; cache: string | null }) {
    const indexes = new Map<ManifestMod, { pictures: Index["pictures"]; held: Record<string, Voxels> }>()
    const used = new Set<string>()
    if (opts.cache) mkdirSync(opts.cache, { recursive: true })

    function indexOf(mod: ManifestMod) {
        let i = indexes.get(mod)
        if (!i) indexes.set(mod, (i = { pictures: {}, held: {} }))
        return i
    }

    function picture(mod: ManifestMod, key: string, draw: () => Raster): object {
        const file = opts.cache && join(opts.cache, `${key}.png`)
        let bytes: Uint8Array
        if (file && existsSync(file)) bytes = new Uint8Array(readFileSync(file))
        else {
            bytes = png.encode(draw())
            if (file) writeFileSync(file, bytes)
        }
        if (file) used.add(`${key}.png`)
        const drawn = opts.media.bytes(mod, bytes)
        indexOf(mod).pictures[key] = { file: drawn.name, size: drawn.size }
        return drawn.handle
    }

    function held(mod: ManifestMod, key: string, draw: () => Voxels): Voxels {
        const file = opts.cache && join(opts.cache, `${key}.held.json`)
        let v: Voxels
        // (one cached before there were grains is a sixteenth's)
        if (file && existsSync(file)) v = { grain: 16, ...(JSON.parse(readFileSync(file, "utf8")) as Omit<Voxels, "grain">) }
        else {
            v = draw()
            if (file) writeFileSync(file, JSON.stringify(v))
        }
        if (file) used.add(`${key}.held.json`)
        indexOf(mod).held[key] = v
        return v
    }

    function seal(): void {
        for (const [mod, i] of indexes) {
            mkdirSync(join(mod.root, "art"), { recursive: true })
            const held: Record<string, Held> = {}
            for (const [key, v] of Object.entries(i.held)) held[key] = writeHeld(mod, v)
            const index: Index = { version: ART_VERSION, pictures: i.pictures, held: held }
            writeFileSync(join(mod.root, INDEX), JSON.stringify(index))
        }
        if (opts.cache)
            for (const f of readdirSync(opts.cache)) if (!used.has(f)) rmSync(join(opts.cache, f), { force: true })
    }

    return { picture: picture, held: held, seal: seal } satisfies ArtStore
}

/**
 * Baked — art as a boot finds it: looked up in each mod's index, never drawn. A drawing the
 * index hasn't got is a failure, not a wait: the mods changed since they were prepared, or a
 * terra that draws differently prepared them.
 */
export function Baked(opts: { media: MediaT }) {
    const indexes = new Map<ManifestMod, Index>()

    function indexOf(mod: ManifestMod): Index {
        let i = indexes.get(mod)
        if (i) return i
        const path = join(mod.root, INDEX)
        if (!existsSync(path)) throw notBaked(mod, `it has no ${INDEX}`)
        i = JSON.parse(readFileSync(path, "utf8")) as Index
        if (i.version !== ART_VERSION) throw notBaked(mod, `its art was drawn by art version ${i.version}, and this terra's is ${ART_VERSION}`)
        indexes.set(mod, i)
        return i
    }

    function picture(mod: ManifestMod, key: string): object {
        const p = indexOf(mod).pictures[key]
        if (!p) throw notBaked(mod, "a picture it draws isn't among its baked art")
        return opts.media.baked(mod, p.file, p.size)
    }

    function held(mod: ManifestMod, key: string): Voxels {
        const h = indexOf(mod).held[key]
        if (!h) throw notBaked(mod, "a shape it holds isn't among its baked art")
        if (!existsSync(join(mod.root, "art", h.file))) throw notBaked(mod, `its baked art names ${h.file}, and it isn't there`)
        return readHeld(join(mod.root, "art"), h)
    }

    return { picture: picture, held: held, seal: () => {} } satisfies ArtStore
}

/** A held shape written into the mod's built art/ as a .vox, named by its bytes: its index entry. */
function writeHeld(mod: ManifestMod, v: Voxels): Held {
    const bytes = vox.encode(v)
    const file = `${mod.prefix}--held-${Bun.hash(bytes).toString(16).padStart(16, "0")}.vox`
    writeFileSync(join(mod.root, "art", file), bytes)
    return { file: file, origin: v.origin, ...(v.grain === 16 ? {} : { grain: v.grain }) }
}

function readHeld(dir: string, h: Held): Voxels {
    return vox.decode(new Uint8Array(readFileSync(join(dir, h.file))), h.origin, h.grain ?? 16)
}

function notBaked(mod: ManifestMod, why: string) {
    return err("ART_NOT_BAKED", { detail: `${mod.name}: ${why}. Prepare the server again (terra prepare), which draws it once`, context: { mod: mod.name } })
}

export type BakeT = ReturnType<typeof Bake>
