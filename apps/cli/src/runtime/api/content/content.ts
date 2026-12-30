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
import { gear } from "./gear"
import { Scenes } from "./scenes"
import { Films, type FilmDef } from "../film"
import type { Pieces } from "../game/ui"
import { Things } from "./things"
import { Declared } from "./declared"
import { Recipes, type FiringRow, type FuelRow, type RecipeRow, type RecipesT } from "./recipes"
import { styles as styleDefs } from "../game/scene/style"
import type { PrefabDecl, SceneLib, StyleDef } from "../game/scene"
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
    readonly recipes: readonly RecipeRow[]
    readonly firings: readonly FiringRow[]
    readonly fuels: readonly FuelRow[]
}

/**
 * Where art comes from: drawn (terra prepare's bake, `cache` its .terra/art, or null to keep
 * nothing), or looked up in what a bake left (a boot: the sidecar).
 */
export type ArtSource = { readonly kind: "draw"; readonly cache: string | null } | { readonly kind: "baked" }

/** Content — what things are, declared while mods load and sealed after: the `content`, `shape` and `art` globals. */
export function Content(opts: { running: RunningT; channel: ChannelT; art: ArtSource; mods: readonly ManifestMod[]; pieces: Pieces }) {
    const media = Media({})
    const substances = Substances({ channel: opts.channel })
    const materials = Materials({})
    const shapes = Shapes({ materials: materials })
    const store: ArtStore = opts.art.kind === "draw" ? Bake({ media: media, cache: opts.art.cache }) : Baked({ media: media })
    const art = Art({ running: opts.running, store: store, materials: materials, shapes: shapes })
    const blocks = Blocks({ running: opts.running, media: media, art: art, shapes: shapes })
    const items = Items({ running: opts.running, media: media, art: art, shapes: shapes })
    const parts = Parts({ items: items })
    const machines = Machines({ items: items, shapes: shapes })
    const plants = Plants({ running: opts.running })
    const creatures = Creatures({ running: opts.running })
    const effects = Effects({ running: opts.running })
    const recipes = Recipes({ running: opts.running })
    const things = Things({ running: opts.running })
    const scenes = Scenes({ running: opts.running })
    const films = Films({ running: opts.running, pieces: opts.pieces })
    const styles = Declared<StyleDef>({ running: opts.running, what: "styles", unknown: "STYLE_UNKNOWN", read: (d, name) => styleDefs.read(d, name) })
    const prefabs = Declared<PrefabDecl>({ running: opts.running, what: "prefabs", unknown: "PREFAB_UNKNOWN", read: readPrefab })
    const lib: SceneLib = { things: things.get, styles: styles.get, prefabs: prefabs.get, shape: shapes.of }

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
        films: Object.freeze({ create: films.create }),
        styles: Object.freeze({ create: styles.create }),
        prefabs: Object.freeze({ create: prefabs.create }),
        recipes: Object.freeze({ create: recipes.create, fire: recipes.fire, fuel: recipes.fuel }),
        substances: Object.freeze({ get: substances.get, list: substances.list }),
        materials: Object.freeze({ get: gear.get, list: gear.list, for: gear.taking }),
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
        films.seal()
        styles.seal()
        prefabs.seal()
        const table = { blocks: blocks.seal(media.sound), items: items.seal(media.sound), media: media.list(), plants: plants.seal(), creatures: creatures.seal(), effects: effects.seal(), ...sealedRecipes(recipes.seal()) }
        store.seal()
        return table
    }

    return {
        api: api, art: art.api, shape: shapes.api, shapeOf: shapes.of, seal: seal, sound: media.sound, track: media.track, substance: substances.get,
        /** A declared thing, by name: what a scene places. */
        thing: things.get,
        /** What scenes are built from, by name. */
        lib: lib,
        /** A declared scene, by name: what a world places. */
        scene: scenes.get,
        /** Every declared scene: what terra view draws. */
        scenes: scenes.list,
        /** A declared film, by name; every one: what a camera plays and terra film shoots. */
        film: (name: string): FilmDef => films.get(name),
        films: films.list,
    }
}

export type ContentT = ReturnType<typeof Content>

function readPrefab(def: unknown, name: string): PrefabDecl {
    const build = (def as { build?: unknown } | null)?.build
    if (typeof build !== "function") throw err("ARGUMENT_INVALID", { detail: `${name}: a prefab is { build(p, params) { … } }` })
    return Object.freeze({ name: name, build: build as PrefabDecl["build"] })
}

/** The recipes as the table carries them: the grid's, the firings and the fuels side by side. */
function sealedRecipes(r: ReturnType<RecipesT["seal"]>): { recipes: RecipeRow[]; firings: FiringRow[]; fuels: FuelRow[] } {
    return { recipes: r.grid, firings: r.firings, fuels: r.fuels }
}
