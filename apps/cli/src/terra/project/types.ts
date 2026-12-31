import type { ProjectKind } from "./kinds"
import type { SettingDeclarations, SettingValue } from "./settings"

// What a prepared project is, and the .terra/ contract between terra and the sidecar.

/** One mod as the sidecar loads it. */
export type ManifestMod = {
    readonly name: string           // "@you/kilns"
    readonly prefix: string         // "kilns"
    readonly version: string
    /** Its built folder, .terra/build/<prefix>: its assets/ are copied here. */
    readonly root: string
    /** Its server half, bundled. null for a mod with no server/main.ts. */
    readonly server: string | null
    /** Its settings as this server chose them, every default filled in. */
    readonly settings: Readonly<Record<string, SettingValue>>
    /** Its view/ bundled (root's view.js, and view.css when it has styles), or null for none. */
    readonly view: ManifestView | null
}

/** A piece of a mod's view: `<prefix>:<name>`, a panel (view/<name>.vue) or a HUD piece (view/hud/). */
export type ViewPiece = { readonly name: string; readonly kind: "panel" | "hud" | "film" }

export type ManifestView = {
    /** Of view.js and view.css: what a client caches it by. */
    readonly hash: string
    readonly css: boolean
    readonly pieces: readonly ViewPiece[]
}

/** .terra/manifest.json. */
/** A server's rules (server.config.ts), each only when it says so. */
export type Rules = { readonly damage?: boolean; readonly creative?: boolean; readonly hour?: number }

export type ManifestData = {
    readonly version: 1
    /** What the engine applies to every world it runs this server in. */
    readonly rules: Rules
    /** In load order: every mod after the mods it builds on. */
    readonly mods: readonly ManifestMod[]
}

/** A mod as a server declares it, before it's built. */
export type Mod = {
    readonly name: string
    readonly prefix: string
    readonly version: string
    readonly root: string
    readonly title: string
    /** A file: dependency, in the server's own folder: its source is the server's to edit. */
    readonly local: boolean
    /** What it lets a server choose. */
    readonly settings: SettingDeclarations
    /** The mods it builds on, by name: each loads before it. */
    readonly needs: readonly string[]
}

/** A package.json, as much of it as terra reads. */
export type PackageData = {
    readonly name: string
    readonly version: string
    readonly dependencies: Readonly<Record<string, string>>
    /** What its own install resolves a dependency to instead: an official mod's sibling in the checkout. */
    readonly overrides: Readonly<Record<string, string>>
}

/** A config file, as much of it as terra reads. */
export type ConfigData = {
    /** How players see it. Defaults to the package's name. */
    readonly title: string
    /** What it lets a server choose: a mod's declarations; none for other kinds. */
    readonly settings: SettingDeclarations
}

/** A bounded piece of flat land instead of a planet (sprint 188): server.config.ts's `world`. */
export type PlaneWorld = {
    readonly shape: "disc" | "cube"
    /** Blocks across: 128, 256 … 16384. */
    readonly size: number
    /** The system's planet's land cut out and laid flat, or noise of its land settings. */
    readonly land: "terrain" | "noise"
    /** How its land stands: the planet's own, or one level all round (its soil and plants still the planet's). */
    readonly relief: "planet" | "flat"
    /** Where on the planet its land is cut from: latitude, longitude in degrees. */
    readonly at: readonly [number, number]
}

/** server.config.ts, checked: how a universe is set up. */
export type ServerConfigData = {
    readonly title: string
    /** The star system, as a world code. Fixed once the universe is made. */
    readonly system: string
    /** A disc or a cube in place of the system's planets; none: the system. */
    readonly world: PlaneWorld | null
    /** The code the world is made from: the system's, made a disc or a cube by `world`. */
    readonly code: string
    /** World names → bodies of the system ("@home"). Not used yet. */
    readonly worlds: Readonly<Record<string, string>>
    /** Each mod's settings, by package name. Not checked yet. */
    readonly settings: Readonly<Record<string, Readonly<Record<string, unknown>>>>
    readonly rules: Rules
    readonly access: {
        readonly join: "anyone" | "friends" | "invited"
        readonly roles: Readonly<Record<string, readonly string[]>>
    }
}

export type PrepareStep = "install" | "config" | "types" | "mods" | "build" | "bake" | "assets"

/** What bakes a prepared server folder's blocks and items: the engine (engine/engine.ts), or a test's stand-in. */
export type Baker = {
    /** Everything of the engine's a bake is made from, as one key. */
    key(): string
    /** `folder`'s assets baked, unless they were from this `content` (what its mods declare, server/declared.ts). */
    bake(folder: string, content: string): Promise<"baked" | "unchanged">
}

/** How much of a prepare is made again though nothing changed. */
export type Again = "bake" | "draw"

export type PrepareInput = {
    /** Each step as it starts: a prepare can take seconds, and a caller may show them. */
    progress?: (step: PrepareStep) => void
    /**
     * Whether a server's blocks and items are baked by the engine (.terra/assets), its last step: what a
     * world boots needs them; what only reads its mods' art (a mod's own bake, terra check) doesn't, and
     * runs where there's no engine (CI's mods job). Baked unless said.
     */
    assets?: "bake" | "skip"
    /**
     * Made again whatever was kept: "bake", all but the pictures its mods drew, found by what they're drawn
     * from (.terra/art); "draw", those too, which can take minutes. Unsaid, only when something changed.
     */
    again?: Again
}

type PreparedBase = {
    readonly root: string
    readonly name: string
    readonly title: string
    readonly installed: boolean
}

/** A server, prepared: its mods built and its manifest written. The engine takes only this. */
export type PreparedServer = PreparedBase & {
    readonly kind: "server"
    readonly config: ServerConfigData
    readonly mods: readonly Mod[]
    readonly manifest: ManifestData
    /** Whether anything was made: a server prepared from exactly this before is left as it is. */
    readonly made: boolean
}

export type PreparedMod = PreparedBase & { readonly kind: "mod" }

export type Prepared = PreparedServer | PreparedMod

export type { ProjectKind }
