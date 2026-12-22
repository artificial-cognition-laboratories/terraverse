/**
 * The sound lab (src/client/app/shell/lab/sound, planning/sprint-189-sound-lab.md): any sound heard as the game
 * plays it. The engine plays everything (the page never does); the page says what, from where, and somewhere.
 */
export type SoundPace = "still" | "sneak" | "walk" | "run"

export type SoundGrain = { file: string; seconds: number; peak: number; prompt: string | null }
export type SoundMatter = { hold: string; grain?: number; density?: number; hardness?: number }
/** A set in the store: an event's takes on one surface, its tuning (gain dB, pitch as a rate). */
export type SoundSet = { event: string; name: string; matter: SoundMatter | null; force: number; gain: number; pitch: number; grains: SoundGrain[] }
/** A candidate: a sweep's cut grain not kept, by the set it was swept for (event/name). */
export type SoundCandidate = { path: string; set: string; name: string }
/** A recorded sound gathered to listen to (bun sound:library): where it came from, and its licence. */
export type SoundLibraryEntry = { file: string; name: string; source: string; pack: string; licence: string; author: string | null; url: string | null; seconds: number; tags: string[] }
export type SoundBedScene = { wind: number; from: number; leaves: number; open: number }

/** What the lab has. `angle`, `from`: radians about the listener, 0 ahead, a quarter turn their left. `walking`:
 * the set fired at the pace (event/name). `bedText`: beds.json as the engine wrote it. `changed`: since saved. */
export type SoundState = {
    store: string
    sets: SoundSet[]
    candidates: SoundCandidate[]
    library: SoundLibraryEntry[]
    places: { name: string; about: string }[]
    place: string
    distance: number
    angle: number
    pace: SoundPace
    walking: string | null
    bed: SoundBedScene
    bedText: string
    changed: boolean
}

/** What's heard, a few times a second: the bed's loudness (dBFS) and the last thing played. */
export type SoundHeard = { wind: number; leaves: number; total: number; played: string }

/** lab.html#sound's intents. A refusal says what was wrong. */
export type SoundIntents = {
    "sound.state": { request: {}; response: SoundState }
    "sound.play": { request: { file: string; stored: boolean }; response: SoundState }
    "sound.walk": { request: { set: string; pace: SoundPace }; response: SoundState }
    "sound.where": { request: { place: string; distance: number; angle: number }; response: SoundState }
    "sound.tune": { request: { set: string; gain: number; pitch: number }; response: SoundState }
    "sound.bed": { request: SoundBedScene; response: SoundState }
    "sound.bedEdit": { request: { text: string }; response: SoundState }
    "sound.save": { request: {}; response: SoundState }
}

export type SoundMessage = { kind: "sound" } & SoundHeard
