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

    /** A mod's view (sprint 187), sent to players as any media is: its bundle, and its styles. */
    function view(mod: ManifestMod): void {
        if (!mod.view) return
        for (const file of ["view.js", "view.css"]) {
            const path = `${mod.root}/${file}`
            if (!existsSync(path)) throw err("ASSET_MISSING", { detail: `${mod.name}: its manifest has a view, and ${file} isn't there. Prepare the server again (terra prepare)` })
            files.set(`${mod.prefix}--${file}`, { name: `${mod.prefix}--${file}`, path: path })
        }
    }

    /** A sound's media name, by what mods call it ("hello:door"). Throws ASSET_MISSING for one that isn't there. */
    function sound(name: unknown): string {
        const [prefix, rest] = typeof name === "string" ? name.split(":") : []
        const media = prefix && rest ? `${prefix}--sounds--${rest}.ogg` : ""
        if (!files.has(media)) throw err("ASSET_MISSING", { detail: `no mod has the sound ${JSON.stringify(name)}: a sound is prefix:name, a file in that mod's assets/sounds/ (name.ogg)` })
        return media
    }

    function list(): MediaFile[] {
        return [...files.values()]
    }

    return { texture: texture, bytes: bytes, baked: baked, sounds: sounds, view: view, sound: sound, list: list }
}

export type MediaT = ReturnType<typeof Media>
