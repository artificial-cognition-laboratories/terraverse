import type { SceneRect } from "./types"

/**
 * The faunagen lab (src/client/app/shell/lab/faunagen, planning/sprint-175-faunagen-lab.md): finding creature
 * species by eye. The engine holds the bench (the creature, its holds, its neighbours) and the favourites, and
 * walks every creature it draws; the page lays out the views and sends moves, each answered with the whole state.
 */

export type FaunagenCoatPart = "back" | "belly" | "legs" | "face" | "feet"
/** A creature written out whole (lab/faunagen/specimen.cpp): genes by id, its coat as #rrggbb. */
export type FaunagenSpecimen = {
    plan: string
    preset: string
    genes: Record<string, number>
    coat: Record<FaunagenCoatPart, string>
    individual: number
}
/** A gene as the bench has it: its value, its individual's, whether it's held, and its preset's band. */
export type FaunagenGene = {
    id: string; label: string; word: string; group: string; lo: number; hi: number; whole: boolean
    value: number; grown: number; held: boolean; kindLo?: number; kindHi?: number
}
export type FaunagenGroundId = "flat" | "up" | "down" | "steps" | "rough"
/** How creatures are drawn: cubes at the world's grain, finer ones, or their bones alone. */
export type FaunagenLookId = "cubes" | "fine" | "bones"
export type FaunagenWalk = { speed: number; turn: number; ground: FaunagenGroundId }
export type FaunagenState = {
    specimen: FaunagenSpecimen
    plan: string
    preset: string
    genes: FaunagenGene[]
    coatHeld: boolean
    /** A neighbour's move, as a share of a gene's range. */
    stride: number
    /** Moves to take back. */
    back: number
    /** By neighbour: the gene ids it moved ("coat" for its coat). */
    neighbours: string[][]
    presets: { id: string; plan: string }[]
    walk: FaunagenWalk
    grounds: { id: FaunagenGroundId; label: string }[]
    look: FaunagenLookId
    looks: { id: FaunagenLookId; label: string }[]
    /** What its body comes to: kg, m, m, m/s, and the speed it changes up to each gait at. */
    body: { mass: number; height: number; flies: boolean; strikes: boolean; hip: number; top: number; gaits: { id: string; from: number }[] }
    /** The game's creature open on the bench (what Save keeps it as), and whether the bench has moved from it. */
    editing: { name: string; changed: boolean } | null
    // the creature's sounds (the sound store's call/<name>, hurt, death, attack; a bird's flap by weight), and why
    // none are heard if they aren't
    sounds: FaunagenSounds
}
export type FaunagenSoundSet = { event: string; set: string; grains: { file: string; seconds: number }[] }
export type FaunagenSounds = { name: string; sets: FaunagenSoundSet[]; silent: string | null }
export type FaunagenFavourite = { id: string; note: string; saved: string; about: { preset: string; plan: string; game: string | null }; thumb: string | null }
/** One of the game's creatures (@terraverse/fauna's creatures.json, sprint 177): its plan and preset, two colours,
 * its thumbnail once drawn, and the favourite it was added from, if it was. */
export type FaunagenTemper = "calm" | "shy" | "defensive" | "hostile"
export type FaunagenSpecies = {
    name: string; id: string; plan: string; preset: string
    /** How it meets a player: "calm", "shy" (runs when hurt), "defensive" (turns on what hurts it) or "hostile" (goes after one, and strikes). */
    temper: FaunagenTemper
    colours: { back: string; belly: string }
    thumb: string | null; from: string | null
}
/** What a change to the game's creatures answers: the list, the bench, the favourites (each may have changed). */
export type FaunagenSpeciesAnswer = { species: FaunagenSpecies[]; state: FaunagenState; favourites: FaunagenFavourite[] }

/** lab.html#faunagen's intents. A refusal says what was wrong with the move. */
export type FaunagenIntents = {
    "faunagen.state": { request: {}; response: FaunagenState }
    "faunagen.start": { request: { preset: string }; response: FaunagenState }
    "faunagen.sound": { request: { event: string; set: string; file: string }; response: FaunagenState }
    "faunagen.gene": { request: { id: string; value: number }; response: FaunagenState }
    "faunagen.coat": { request: { part: FaunagenCoatPart; colour: string }; response: FaunagenState }
    "faunagen.individual": { request: { individual: number }; response: FaunagenState }
    /** Keep a gene (or "coat") through rolls and neighbours. */
    "faunagen.hold": { request: { id: string; held: boolean }; response: FaunagenState }
    "faunagen.stride": { request: { share: number }; response: FaunagenState }
    /** Every unheld gene again: near its preset, or anywhere a gene goes. */
    "faunagen.roll": { request: { how: "kind" | "anywhere" }; response: FaunagenState }
    "faunagen.take": { request: { index: number }; response: FaunagenState }
    "faunagen.shuffle": { request: {}; response: FaunagenState }
    "faunagen.back": { request: {}; response: FaunagenState }
    /** How every creature is walked: its speed (m/s, each no faster than its own top), turning (rad/s), over which ground. */
    "faunagen.walk": { request: FaunagenWalk; response: FaunagenState }
    "faunagen.look": { request: { look: FaunagenLookId }; response: FaunagenState }
    /** A bird standing takes off; one flying comes down under its circle. Refused for a creature without wings. */
    "faunagen.fly": { request: Record<string, never>; response: FaunagenState }
    /** A favourite back on the bench. */
    "faunagen.open": { request: { id: string }; response: FaunagenState }
    /** Where each view goes (null: hidden). */
    "faunagen.place": { request: { main: SceneRect | null; near: (SceneRect | null)[] }; response: null }
    /** A blow, every view's creature: its arms raised and brought down, as the game's strike. */
    "faunagen.strike": { request: {}; response: null }
    "faunagen.favourites": { request: {}; response: FaunagenFavourite[] }
    /** The creature on the bench, kept; its thumbnail follows (the "favourites" message). */
    "faunagen.favourite": { request: { note: string }; response: { id: string; favourites: FaunagenFavourite[] } }
    "faunagen.note": { request: { id: string; note: string }; response: FaunagenFavourite[] }
    "faunagen.remove": { request: { id: string }; response: FaunagenFavourite[] }
    /** A favourite as candidates.json has it, for the clipboard. */
    "faunagen.entry": { request: { id: string }; response: { text: string } }
    /** A favourite made a creature of the game's (again: that creature changed). The next world started has it. */
    "faunagen.toGame": { request: { id: string }; response: FaunagenSpeciesAnswer }
    /** The game's creatures (sprint 177): the whole list the mod declares, edited here. */
    "faunagen.species": { request: {}; response: FaunagenSpeciesAnswer }
    /** A creature on the bench: what Save keeps it as. */
    "faunagen.species.open": { request: { name: string }; response: FaunagenSpeciesAnswer }
    /** The bench kept as the creature open on it; its thumbnail follows (the "species" message). */
    "faunagen.species.save": { request: {}; response: FaunagenSpeciesAnswer }
    /** The bench kept as a new creature (no name: its preset's, or that with a number after it), then open. */
    "faunagen.species.create": { request: { name?: string }; response: FaunagenSpeciesAnswer }
    "faunagen.species.temper": { request: { name: string; temper: FaunagenTemper }; response: FaunagenSpeciesAnswer }
    "faunagen.species.rename": { request: { from: string; to: string }; response: FaunagenSpeciesAnswer }
    /** Out of the game: no world started from now has it. */
    "faunagen.species.remove": { request: { name: string }; response: FaunagenSpeciesAnswer }
}
/** How the main creature is moving: its gait, m/s, Froude, stride (m), cadence (cycles/s), which feet are down. */
export type FaunagenWalking = { gait: string; speed: number; froude: number; stride: number; cadence: number; down: boolean[] }
/** A favourite's thumbnail was written (list them again), or how the main creature moves now. */
/** How the main bird is flying: beating, gliding or flaring to land; m/s; how hard it beats (0..1), beats a second, its bank (radians, right wing down). */
export type FaunagenFlying = { flying: "flap" | "glide" | "flare"; speed: number; power: number; beat: number; bank: number }
export type FaunagenMessage =
    | { kind: "faunagen"; event: "favourites" }
    | { kind: "faunagen"; event: "species" }
    | ({ kind: "faunagen"; event: "walking" } & FaunagenWalking)
    | ({ kind: "faunagen"; event: "flying" } & FaunagenFlying)
