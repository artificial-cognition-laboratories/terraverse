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
import { Media, type MediaFile } from "./media"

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
export function Content(opts: { running: RunningT; channel: ChannelT; art: ArtSource }) {
    const media = Media({})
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

    const api = Object.freeze({
        blocks: Object.freeze({
            create: blocks.create,
            get: () => checks.unwired("content.blocks.get"),
            list: () => checks.unwired("content.blocks.list"),
        }),
        items: Object.freeze({
            create: items.create,
            get: () => checks.unwired("content.items.get"),
            list: () => checks.unwired("content.items.list"),
        }),
        parts: Object.freeze({ create: parts.create }),
        machines: Object.freeze({ create: machines.create }),
        plants: Object.freeze({ create: plants.create }),
        creatures: Object.freeze({ create: creatures.create }),
        effects: Object.freeze({ create: effects.create }),
        get substances() { return checks.unwired("content.substances") },
        get mixtures() { return checks.unwired("content.mixtures") },
        get reactions() { return checks.unwired("content.reactions") },
        get structures() { return checks.unwired("content.structures") },
    })

    function seal(): ContentTable {
        const table = { blocks: blocks.seal(), items: items.seal(), media: media.list(), plants: plants.seal(), creatures: creatures.seal(), effects: effects.seal() }
        store.seal()
        return table
    }

    return { api: api, art: art.api, shape: shapes.api, seal: seal }
}

export type ContentT = ReturnType<typeof Content>
