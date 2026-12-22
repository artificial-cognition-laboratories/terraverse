import { err } from "../../../errors"
import type { Raster } from "../../../image"
import type { RunningT } from "../../running"
import { key } from "../key"
import { reader } from "../read"
import type { ShapesT } from "../shape"
import { face, icon, voxels, type Grain, type Voxels } from "./light"
import type { MaterialsT } from "./material"
import { paint } from "./paint"
import { spec } from "./spec"
import { ART_VERSION, type ArtStore } from "./store"

const read = reader("ART_INVALID")
const SIZES = [16, 32] as const

/**
 * Art — pictures drawn from code: the `art` global. Materials say how a substance looks;
 * a shape's icon and a material's face are drawn by the style stage (light/), and a
 * texture by hand-placed layers. Each is painted into a PNG among the mod's media, so no
 * picture is ever made outside the mod's own source. Each is keyed by what makes it
 * (key.ts), and comes from `store`: drawn when the server's prepared, looked up at a boot.
 */
export function Art(opts: { running: RunningT; store: ArtStore; materials: MaterialsT; shapes: ShapesT }) {
    /** The loading mod's picture of `what`, made of `inputs`: the handle a block's texture or an item's icon takes. */
    function drawn(what: string, inputs: unknown, picture: () => Raster): object {
        return opts.store.picture(loading(), key(what, { inputs: inputs, version: ART_VERSION }), picture)
    }

    function loading() {
        const mod = opts.running.loadingMod()
        if (!mod) throw err("CONTENT_SEALED", { detail: "art is drawn while mods load" })
        return mod
    }

    function texture(def: unknown): object {
        const s = spec.read(def)
        return drawn("texture", s, () => paint.draw(s))
    }

    /** A shape as the inventory shows it: 32 pixels, straight on, unless told otherwise. */
    function shapeIcon(shape: unknown, o?: unknown): object {
        const n = opts.shapes.of(shape, "art.icon's shape")
        const d = o === undefined ? {} : read.object(o, "art.icon's options are { view?, size? }")
        const view = read.oneOf(d.view ?? "front", "art.icon's view", ["front", "iso"] as const)
        const size = read.oneOf(d.size ?? 32, "art.icon's size", SIZES)
        return drawn("icon", { shape: n.key, size: size, view: view }, () => icon(n, { size: size, view: view }))
    }

    /** A material on a block's face, tiling. */
    function surface(material: unknown, o?: unknown): object {
        const m = opts.materials.of(material, read.invalid, "art.surface's material")
        const d = o === undefined ? {} : read.object(o, "art.surface's options are { size? }")
        const size = read.oneOf(d.size ?? 16, "art.surface's size", SIZES)
        return drawn("surface", { material: m.key, size: size }, () => face.of(m, size))
    }

    /** A log's end: rings of one material, bark of another round the edge. */
    function rings(def: unknown): object {
        const d = read.object(def, "art.rings takes { wood, bark, count?, size? }")
        const wood = opts.materials.of(d.wood, read.invalid, "art.rings' wood")
        const bark = opts.materials.of(d.bark, read.invalid, "art.rings' bark")
        const count = read.number(d.count ?? 3, "art.rings' count", 1, 8)
        const size = read.oneOf(d.size ?? 16, "art.rings' size", SIZES)
        return drawn("rings", { wood: wood.key, bark: bark.key, count: count, size: size }, () => face.rings(wood, bark, count, size))
    }

    /** A shape as cells, coloured, at `grain` cells a metre: what the hand holds. */
    function held(shape: unknown, name: string, grain: Grain = 16): Voxels {
        const n = opts.shapes.of(shape, `${name}'s shape`)
        // (a sixteenth's key is as it was before there were grains: what's baked already is found)
        return opts.store.held(loading(), key("held", { shape: n.key, version: ART_VERSION, ...(grain === 16 ? {} : { grain: grain }) }), () => voxels(n, name, grain))
    }

    const api = Object.freeze({ texture: texture, material: opts.materials.create, icon: shapeIcon, surface: surface, rings: rings })

    return { api: api, held: held }
}

export type ArtT = ReturnType<typeof Art>
