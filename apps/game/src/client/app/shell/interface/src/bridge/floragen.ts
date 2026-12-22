import type { FloraSite, SceneRect } from "./types"

/**
 * The floragen lab (src/client/app/shell/lab/floragen, planning/sprint-173-floragen-lab.md): finding plant
 * species by eye. The engine holds the bench (the plant, its holds, its neighbours) and the favourites; the page
 * lays out the views and sends moves, each answered with the whole state.
 */

/** A lineage written out whole (lab/floragen/specimen.cpp): genes by id, colours as #rrggbb. */
export type FloragenLineage = {
    preset: string
    name: string
    seed: number
    genes: Record<string, number>
    cover: { on: boolean; tufted: number; flowers: number }
    cold: number
    dry: number
    shade: number
    sodden: number
    stores: boolean
    evergreen: boolean
    wetFeet: boolean
    colours: { bark: string; leaf: string; vein: string; bloom: string; autumn: string; fruit: string }
}
/** The ground a plant stands on: a shape (one of FloragenState.grounds) and how steep, 0..1. */
export type FloragenGround = { shape: string; steep: number }
/** One plant, exactly regrowable: what candidates.json keeps. */
export type FloragenSpecimen = { lineage: FloragenLineage; site: FloraSite; life: { age: number; season: number }; individual: number; ground: FloragenGround }
/** A gene as the bench has it: its value, what the site grew of it, whether it's held, and its preset's band if it sets one. */
export type FloragenGene = {
    id: string; label: string; group: string; lo: number; hi: number; whole: boolean
    value: number; grown: number; held: boolean; kindLo?: number; kindHi?: number
}
// (block1, block2, block4: the whole plant laid in voxels a block, half a block, a quarter across)
export type FloragenLook = "game" | "fine" | "block1" | "block2" | "block4"
export type FloragenSize = { id: string; label: string; half: number; tall: number }
export type FloragenState = {
    specimen: FloragenSpecimen
    preset: string
    name: string
    /** Whether it lives at its site, and if not what it can't bear (none, cold, drought, hunger, rooting, shade, wet). */
    lives: boolean
    why: string
    genes: FloragenGene[]
    coloursHeld: boolean
    /** A neighbour's move, as a share of a gene's range. */
    stride: number
    /** Moves to take back. */
    back: number
    /** By neighbour: the gene ids it moved ("colours" for its colours). */
    neighbours: string[][]
    /** Spread site by site, three individuals each. */
    spread: { lives: boolean; why: string }[]
    look: FloragenLook
    size: string
    sizes: FloragenSize[]
    presets: { id: string; label: string; group: string }[]
    /** The ground's shapes, to stand a plant on. */
    grounds: { id: string; label: string }[]
    /** The game's species open on the bench (sprint 178), and whether the bench has moved from it since it was saved. */
    editing: { name: string; changed: boolean } | null
}
/** A favourite (lab/common/shelf.h): `about` is its size class, preset and name. */
export type FloragenFavourite = { id: string; note: string; saved: string; about: { size: string; preset: string; name: string; game: string | null }; thumb: string | null }
/** One of the game's plant species (@terraverse/flora's species.json, sprint 178): its kind, a few colours, its
 * thumbnail once drawn, and the favourite it was added from, if it was. */
export type FloragenSpecies = {
    name: string; id: string; kind: string
    /** Species of one family live in the same places in a world, so they grow together. */
    family: string | null
    colours: { leaf: string; fruit: string; bloom: string }
    thumb: string | null; from: string | null
}
/** What a change to the game's species answers: the list, the bench, the favourites (each may have changed). */
export type FloragenSpeciesAnswer = { species: FloragenSpecies[]; state: FloragenState; favourites: FloragenFavourite[] }

/** lab.html#floragen's intents. A refusal says what was wrong with the move. */
export type FloragenIntents = {
    "floragen.state": { request: {}; response: FloragenState }
    /** A plant of a preset (an index of `presets`), drawn inside its ranges. */
    "floragen.start": { request: { preset: number; seed: number }; response: FloragenState }
    "floragen.gene": { request: { id: string; value: number }; response: FloragenState }
    "floragen.site": { request: { site: FloraSite }; response: FloragenState }
    "floragen.ground": { request: FloragenGround; response: FloragenState }
    "floragen.life": { request: { age: number; season: number }; response: FloragenState }
    "floragen.individual": { request: { individual: number }; response: FloragenState }
    /** Keep a gene (or "colours") through rolls and neighbours. */
    "floragen.hold": { request: { id: string; held: boolean }; response: FloragenState }
    "floragen.stride": { request: { share: number }; response: FloragenState }
    /** Every unheld gene again: inside its preset's ranges, or anywhere a gene goes. */
    "floragen.roll": { request: { how: "kind" | "anywhere" }; response: FloragenState }
    "floragen.take": { request: { index: number }; response: FloragenState }
    "floragen.shuffle": { request: {}; response: FloragenState }
    "floragen.back": { request: {}; response: FloragenState }
    "floragen.spread": { request: { sites: FloraSite[] }; response: FloragenState }
    "floragen.look": { request: { look: FloragenLook }; response: FloragenState }
    "floragen.size": { request: { size: string }; response: FloragenState }
    /** A favourite back on the bench. */
    "floragen.open": { request: { id: string }; response: FloragenState }
    /** Where each view goes (null: hidden). */
    "floragen.place": { request: { main: SceneRect | null; near: (SceneRect | null)[]; spread: (SceneRect | null)[] }; response: null }
    "floragen.favourites": { request: {}; response: FloragenFavourite[] }
    /** The plant on the bench, kept; its thumbnail follows (the "favourites" message). */
    "floragen.favourite": { request: { note: string }; response: { id: string; favourites: FloragenFavourite[] } }
    "floragen.note": { request: { id: string; note: string }; response: FloragenFavourite[] }
    "floragen.remove": { request: { id: string }; response: FloragenFavourite[] }
    /** A favourite made a species of the game's (@terraverse/flora's species.json; again: that species changed). The next world made grows it. */
    "floragen.toGame": { request: { id: string }; response: FloragenSpeciesAnswer }
    /** The game's species (sprint 178): the whole list the mod declares, edited here. */
    "floragen.species": { request: {}; response: FloragenSpeciesAnswer }
    /** A species on the bench, at the site the bench is at: what Save keeps it as. */
    "floragen.species.open": { request: { name: string; sites?: FloraSite[] }; response: FloragenSpeciesAnswer }
    /** The bench kept as the species open on it; its thumbnail follows (the "species" message). */
    "floragen.species.save": { request: {}; response: FloragenSpeciesAnswer }
    /** The bench kept as a new species (no name: its own, or that with a number after it), then open; a sibling: in the open species' family. */
    "floragen.species.create": { request: { name?: string; sibling?: boolean }; response: FloragenSpeciesAnswer }
    "floragen.species.rename": { request: { from: string; to: string }; response: FloragenSpeciesAnswer }
    /** Out of the game: no world made from now grows it. */
    "floragen.species.remove": { request: { name: string }; response: FloragenSpeciesAnswer }
    /** A favourite as candidates.json has it, for the clipboard. */
    "floragen.entry": { request: { id: string }; response: { text: string } }
}
/** What the main view's plant came to, once grown: its quads, its leaves, the grain its leaves are drawn at, and
 * whether it's too big to draw at all (its leaves past the lab's budget even in whole blocks). */
export type FloragenDrawn = { quads: number; leaves: number; grain: number; huge: boolean }
/** A favourite's or a species' thumbnail was written (list them again), or the main plant was grown. */
export type FloragenMessage = { kind: "floragen"; event: "favourites" } | { kind: "floragen"; event: "species" } | ({ kind: "floragen"; event: "drawn" } & FloragenDrawn)
