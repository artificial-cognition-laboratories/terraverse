import { existsSync, mkdirSync, readdirSync, writeFileSync } from "node:fs"
import { err } from "../../../errors"
import type { ManifestMod } from "../../../terra"

export type MediaFile = { readonly name: string; readonly path: string }

/**
 * Media — the files mods' content refers to, sent to players. The engine's media are
 * one flat namespace, so each mod's are named under its prefix: kilns--kiln.png. A texture
 * is a file in the mod's assets/textures/, or one art drew (named by what's in it, so a
 * changed picture is a new file, and the engine sees new content).
 */
export function Media(_opts: Record<string, never>) {
    const files = new Map<string, MediaFile>()
    /** The textures art drew, by the handle the mod holds: their media names. */
    const drawn = new WeakMap<object, string>()

    /** A texture of the mod's, a file or a handle art.texture gave: its media name. */
    function texture(mod: ManifestMod, value: unknown): string {
        if (typeof value === "object" && value !== null) {
            const name = drawn.get(value)
            if (!name) throw err("ASSET_MISSING", { detail: "a texture is a file in assets/textures/, or what art.texture returns" })
            return name
        }
        if (typeof value !== "string" || value === "" || value.includes("..") || value.startsWith("/"))
            throw err("ASSET_MISSING", { detail: `a texture is a file in assets/textures/, not ${JSON.stringify(value)}` })
        const path = `${mod.root}/assets/textures/${value}`
        if (!existsSync(path)) throw err("ASSET_MISSING", { detail: `${mod.name} has no assets/textures/${value}` })
        const name = `${mod.prefix}--${value.replaceAll("/", "--")}`
        files.set(name, { name: name, path: path })
        return name
    }

    /** A picture art drew (a PNG), written into the mod's built folder: the handle that names it, its name and size. */
    function bytes(mod: ManifestMod, png: Uint8Array): { handle: object; name: string; size: number } {
        const name = `${mod.prefix}--art-${Bun.hash(png).toString(16).padStart(16, "0")}.png`
        const path = `${mod.root}/art/${name}`
        if (!files.has(name)) {
            mkdirSync(`${mod.root}/art`, { recursive: true })
            writeFileSync(path, png)
            files.set(name, { name: name, path: path })
        }
        const size = new DataView(png.buffer, png.byteOffset).getUint32(16) // (the PNG's IHDR width)
        return { handle: handleOf(name, size), name: name, size: size }
    }

    /** A block's mesh art made (an .obj, art/model.ts), written into the mod's built folder: its media name. */
    function mesh(mod: ManifestMod, obj: string): string {
        const name = `${mod.prefix}--model-${Bun.hash(obj).toString(16).padStart(16, "0")}.obj`
        const path = `${mod.root}/art/${name}`
        if (!files.has(name)) {
            mkdirSync(`${mod.root}/art`, { recursive: true })
            writeFileSync(path, obj)
            files.set(name, { name: name, path: path })
        }
        return name
    }

    /** A picture a bake drew, already in the mod's built folder: its handle. */
    function baked(mod: ManifestMod, name: string, size: number): object {
        const path = `${mod.root}/art/${name}`
        if (!existsSync(path)) throw err("ART_NOT_BAKED", { detail: `${mod.name}: its baked art names ${name}, and it isn't there. Prepare the server again (terra prepare)` })
        files.set(name, { name: name, path: path })
        return handleOf(name, size)
    }

    function handleOf(name: string, size: number): object {
        const handle = Object.freeze({ size: size })
        drawn.set(handle, name)
        return handle
    }

    /** Every sound in a mod's assets/sounds/ (.ogg), sent to players: `prefix:door` plays door.ogg. */
    function sounds(mod: ManifestMod): void {
        const dir = `${mod.root}/assets/sounds`
        if (!existsSync(dir)) return
        for (const file of readdirSync(dir)) {
            if (!file.endsWith(".ogg")) continue
            const name = `${mod.prefix}--sounds--${file}`
            files.set(name, { name: name, path: `${dir}/${file}` })
        }
    }

    /** Every track in a mod's assets/music/ (.mp3 or .ogg), sent to players for their page to play. */
    function music(mod: ManifestMod): void {
        const dir = `${mod.root}/assets/music`
        if (!existsSync(dir)) return
        for (const file of readdirSync(dir)) {
            if (!file.endsWith(".mp3") && !file.endsWith(".ogg")) continue
            const name = `${mod.prefix}--music--${file}`
            files.set(name, { name: name, path: `${dir}/${file}` })
        }
    }

    /** A track's media, by what mods call it ("horde:shredder": its assets/music/shredder.mp3). Throws ASSET_MISSING. */
    function track(name: unknown): string {
        const [prefix, rest] = typeof name === "string" ? name.split(":") : []
        const found = prefix && rest ? [".mp3", ".ogg"].map(ext => `${prefix}--music--${rest}${ext}`).find(f => files.has(f)) : undefined
        if (!found) throw err("ASSET_MISSING", { detail: `no mod has the track ${JSON.stringify(name)}: a track is prefix:name, a file in that mod's assets/music/ (name.mp3 or name.ogg)` })
        return found
    }

    /** A mod's view (sprint 187), sent to players as any media is: its bundle, and its styles. */
    function view(mod: ManifestMod): void {
        if (!mod.view) return
        for (const file of ["view.js", "view.css"]) {
            const path = `${mod.root}/${file}`
            if (!existsSync(path)) throw err("ASSET_MISSING", { detail: `${mod.name}: its manifest has a view, and ${file} isn't there. Prepare the server again (terra prepare)` })
            files.set(`${mod.prefix}--${file}`, { name: `${mod.prefix}--${file}`, path: path })
        }
    }

    /**
     * A sound as the client plays it, by what mods call it ("hello:door" → "hello--sounds--door"): the client groups
     * sounds by their file's name without ".ogg" (its takes "door.1.ogg", "door.2.ogg" one group), so the file's
     * whole name finds nothing. Throws ASSET_MISSING for one that isn't there.
     */
    function sound(name: unknown): string {
        const [prefix, rest] = typeof name === "string" ? name.split(":") : []
        const group = prefix && rest ? `${prefix}--sounds--${rest}` : ""
        // its one file, or its takes (the client's groups: .0 to .9)
        const takes = [`${group}.ogg`, ...Array.from({ length: 10 }, (_, n) => `${group}.${n}.ogg`)]
        if (!group || !takes.some(t => files.has(t)))
            throw err("ASSET_MISSING", { detail: `no mod has the sound ${JSON.stringify(name)}: a sound is prefix:name, a file in that mod's assets/sounds/ (name.ogg, or its takes name.1.ogg, name.2.ogg...)` })
        return group
    }

    function list(): MediaFile[] {
        return [...files.values()]
    }

    return { texture: texture, bytes: bytes, mesh: mesh, baked: baked, sounds: sounds, music: music, view: view, sound: sound, track: track, list: list }
}

export type MediaT = ReturnType<typeof Media>
