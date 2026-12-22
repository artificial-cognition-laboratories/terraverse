import type { ChannelT } from "../../channel"
import type { RunningT } from "../../running"
import { Art } from "../art"
import { Bake, Baked, type ArtStore } from "../art/store"
import { Materials } from "../art/material"
import { Shapes } from "../shape"
import { checks } from "../checks"
import { Blocks, type BlockRow } from "./blocks"
import { Items, type ItemRow } from "./items"
import { Machines } from "./machines"
import { Parts } from "./parts"
import { Plants, type PlantRow } from "./plants"
import { Creatures, type CreatureRow } from "./creatures"
import { Effects, type EffectRow } from "./effects"
import type { ManifestMod } from "../../../terra"
import { Media, type MediaFile } from "./media"
import { Substances } from "./substances"
import { Scenes } from "./scenes"
import { Things } from "./things"
import { err } from "../../../errors"
import { Call } from "../../wire"

/** What the engine is sent once every mod has loaded. */
export type ContentTable = {
    readonly blocks: readonly BlockRow[]
    readonly items: readonly ItemRow[]
    readonly media: readonly MediaFile[]
    readonly plants: readonly PlantRow[]
    readonly creatures: readonly CreatureRow[]
    readonly effects: readonly EffectRow[]
}

/**
 * Where art comes from: drawn (terra prepare's bake, `cache` its .terra/art, or null to keep
 * nothing), or looked up in what a bake left (a boot: the sidecar).
 */
export type ArtSource = { readonly kind: "draw"; readonly cache: string | null } | { readonly kind: "baked" }

/** Content — what things are, declared while mods load and sealed after: the `content`, `shape` and `art` globals. */
export function Content(opts: { running: RunningT; channel: ChannelT; art: ArtSource; mods: readonly ManifestMod[] }) {
    const media = Media({})
    const substances = Substances({ channel: opts.channel })
    const materials = Materials({})
    const shapes = Shapes({ materials: materials })
    const store: ArtStore = opts.art.kind === "draw" ? Bake({ media: media, cache: opts.art.cache }) : Baked({ media: media })
    const art = Art({ running: opts.running, store: store, materials: materials, shapes: shapes })
    const blocks = Blocks({ running: opts.running, media: media })
    const items = Items({ running: opts.running, media: media, art: art, shapes: shapes })
    const parts = Parts({ items: items })
    const machines = Machines({ items: items, shapes: shapes })
    const plants = Plants({ running: opts.running })
    const creatures = Creatures({ running: opts.running })
    const effects = Effects({ running: opts.running })
    const things = Things({ running: opts.running })
    const scenes = Scenes({ running: opts.running })

    /** Every name the engine has of a kind, the engine's own and the mods': only once the universe runs. */
    function named(call: typeof Call["content.blocks"] | typeof Call["content.items"], what: string) {
        const all = () => {
            const names = opts.channel.ask(call)
            if (!Array.isArray(names)) throw err("PROTOCOL", { detail: `${what} didn't answer a list` })
            return names.map(n => Object.freeze({ name: String(n) }))
        }
        return {
            get(name: unknown) {
                const found = all().find(t => t.name === name)
                if (!found) throw err(what === "blocks" ? "BLOCK_UNDECLARED" : "ITEM_UNDECLARED", { detail: `there's no ${what.slice(0, -1)} ${String(name)}` })
                return found
            },
            list: () => Object.freeze(all()),
        }
    }
    const blockNames = named(Call["content.blocks"], "blocks")
    const itemNames = named(Call["content.items"], "items")

    const api = Object.freeze({
        blocks: Object.freeze({
            create: blocks.create,
            get: blockNames.get,
            list: blockNames.list,
        }),
        items: Object.freeze({
            create: items.create,
            get: itemNames.get,
            list: itemNames.list,
        }),
        parts: Object.freeze({ create: parts.create }),
        machines: Object.freeze({ create: machines.create }),
        plants: Object.freeze({ create: plants.create }),
        creatures: Object.freeze({ create: creatures.create }),
        effects: Object.freeze({ create: effects.create }),
        things: Object.freeze({ create: things.create }),
        scenes: Object.freeze({ create: scenes.create }),
        substances: Object.freeze({ get: substances.get, list: substances.list }),
        get mixtures() { return checks.unwired("content.mixtures") },
        get reactions() { return checks.unwired("content.reactions") },
        get structures() { return checks.unwired("content.structures") },
    })

    function seal(): ContentTable {
        for (const mod of opts.mods) {
            media.sounds(mod)
            media.music(mod)
            media.view(mod)
        }
        things.seal()
        scenes.seal()
        const table = { blocks: blocks.seal(), items: items.seal(media.sound), media: media.list(), plants: plants.seal(), creatures: creatures.seal(), effects: effects.seal() }
        store.seal()
        return table
    }

    return {
        api: api, art: art.api, shape: shapes.api, seal: seal, sound: media.sound, track: media.track, substance: substances.get,
        /** A declared thing, by name: what a scene places. */
        thing: things.get,
        /** A declared scene, by name: what a world places. */
        scene: scenes.get,
        /** Every declared scene: what terra view draws. */
        scenes: scenes.list,
    }
}

export type ContentT = ReturnType<typeof Content>
