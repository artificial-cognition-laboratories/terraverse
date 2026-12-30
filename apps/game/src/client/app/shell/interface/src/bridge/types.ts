import type { CompanionWire } from "../system/stars"
import type { LabIntents } from "./lab"
import type { FaunagenIntents, FaunagenMessage } from "./faunagen"
import type { EffectsIntents, EffectsMessage } from "./effects"
import type { SoundIntents, SoundMessage } from "./sound"
import type { MaterialsIntents } from "./materials"
import type { HerbgenIntents } from "./herbgen"
import type { FloragenIntents, FloragenMessage } from "./floragen"
import type { OverlayId, PreviewWire } from "../worldgen/fields"
import type { WeatherWire } from "../worldgen/weather"
import type { StarId } from "../worldgen/config"

// The contract between the engine (src/shell/) and the UI.
// Change both sides together: intents are answered by verbs registered with
// Shell::on() (shell.cpp, menu.cpp), messages are sent by Shell::send().

/** entering: a world chosen and on its way (src/shell/entering.h); the menu stays up till its first frame, and going back from it stops it (entering.cancel). */
/** leaving: the game is over, its world being saved and closed (nothing in it answers) */
export type Mode = "menu" | "entering" | "game" | "leaving"

/** In-game screens the engine can open (src/shell/screens.cpp: SCREENS). */
export type ScreenName = "pause" | "inventory" | "wiki" | "map" | "library" | "online" | "palette" | "dig" | "death" | "panel"

/** A slot in the local player's inventory, or with `at` a node's (a station's worktop). */
export type NodePos = { x: number; y: number; z: number }
export type SlotRef = { list: string; index: number; at?: NodePos }

/**
 * This build, and the latest signed release: null if it couldn't be asked, or on a development build.
 * `launcher`: started by the launcher, which is where a newer version is chosen.
 */
export type UpdateCheck = { current: string; latest: string | null; available: boolean; launcher: boolean }

export type World = {
    name: string; path: string; code: string | null
    mode: "survival" | "creative" | null; damage: boolean | null
    pinned: boolean; lastOpened: number | null; rules: Record<string, string>
    /** How many mods it runs beyond the game's own. */
    mods: number
}
/**
 * One mod a world runs (shell/bridge/world_server.cpp). `blocks`: the blocks it has put in
 * this world (mod_blocks.json), which make it impossible to take out.
 */
export type WorldMod = { name: string; version: string; official: boolean; blocks: string[] }
/** `own`: the world has its own server folder; false, it runs the game's until its mods change. */
export type WorldMods = { own: boolean; mods: WorldMod[] }

/** Local content: reported by src/shell/community.cpp, not a remote catalog. */
export type CommunityTexture = {
    id: string; name: string; description: string; author: string; active: boolean
}
export type CommunityWorld = { name: string; path: string; code: string | null }
/**
 * A game this install ships (Holdout): played as a world of the home's own, made the first time.
 * `package`: its server's package name; `mods`: what it runs, `own` when it's a folder of the game's (never published
 * for it: a game that publishes one refers to it as any other package); `readme`: its README.md, if it has one.
 */
export type Game = { name: string; title: string; description: string; package: string; mods: GameMod[]; readme: string | null }
export type GameMod = { name: string; own: boolean }
export type PublicServer = {
    /** Its terra:// address: what servers.join takes. */
    id: string; ref: string; name: string; description: string; host: string
    region: string; players: number; capacity: number; pingMs: number | null
    version: string; tags: string[]; mods: string[]; featured: boolean
    favorite: boolean; compatible: boolean
}
/**
 * A server terra runs on this machine (terra serve, terra dev: the home's running/). What admits
 * you to it never reaches the page: the engine joins with it.
 */
export type LocalServer = {
    /** Its terra:// address: what servers.join takes. */
    ref: string
    title: string; port: number; mods: string[]
    /** Its admin: the account terra ran it as, or null signed out. */
    owner: string | null
    /** The server folder it runs. */
    folder: string
    /** Unix seconds. */
    started: number
}
/**
 * One of the player's agents, as this world sees it (client/app/shell/bridge/agents.h): `agent` is
 * what bringing it takes (its folder, or a ref). `session` is set while it's here; `reason` when it
 * failed to come.
 */
export type AgentRow = {
    agent: string
    name: string
    state: "idle" | "starting" | "here" | "elsewhere" | "failed"
    session: string | null
    reason: string | null
}
/** The palette's agents: Axon's daemon's answer, or that it isn't running. `world`: this world is open to agents (signed in). */
export type AgentsView =
    | { daemon: "up"; world: boolean; agents: AgentRow[] }
    | { daemon: "down"; world: boolean; reason: string; agents: [] }
/** An account this machine remembers: its profile (`@handle`) has a saved key for this backend. */
export type RememberedProfile = { name: string; handle: string; current: boolean }
/** `status` is the public directory's; `local` is always read. */
export type ServerDirectory = { status: "ready" | "unavailable"; servers: PublicServer[]; local: LocalServer[] }
/**
 * The ArcLabs registry (backend: api/terrafirma/registry). A listing is one search row;
 * `type`, `categories`, `icon`, `banner` and `installs` aren't served by the backend yet,
 * and are null / empty until it does: render nothing for them rather than invent.
 */
/** What a package is. Never a field named `kind`: that's the bridge's own, on every message and intent. */
export type RegistryType = "mod" | "textures"
/** `relevance`: the backend's own order, best match for a query and by stars without one. */
export type RegistrySort = "relevance" | "trending" | "new" | "stars" | "updated"
export type RegistryListing = {
    name: string; title: string | null; description: string; owner: string
    latestVersion: string; stars: number; updatedAt: string
    type: RegistryType | null; categories: string[]; icon: string | null; banner: string | null
    installs: number | null; installed: boolean; official: boolean
}
export type RegistrySearch = { query: string; sort: RegistrySort; categories: string[]; type: RegistryType | null; installed: boolean; page: number }
export type RegistryResults = { listings: RegistryListing[]; total: number; page: number; pageSize: number }
export type RegistryCategory = { id: string; label: string; count: number }
/** Discover: the front page, a set of shelves each answered by one search. */
export type RegistryShelf = { id: string; title: string; search: Partial<RegistrySearch>; listings: RegistryListing[] }
export type RegistryFront = { featured: RegistryListing[]; categories: RegistryCategory[]; shelves: RegistryShelf[] }
export type RegistryVersion = {
    version: string; publishedAt: string; api: string; title: string | null
    dependencies: Record<string, string>; withheld: string | null
}
export type RegistryFile = { path: string; size: number }
/** A player as the registry knows them: what they've published, and its stars and installs. */
export type RegistryOwner = { scope: string; official: boolean; stars: number; installs: number; listings: RegistryListing[] }
export type RegistryMod = RegistryListing & {
    readme: string; deprecated: string | null; versions: RegistryVersion[]
    /** Where the README's relative media is served from (the latest version's); null without a version. */
    media: string | null
    /** The latest version's files, for the source tree; null until the backend lists them. */
    files: RegistryFile[] | null
}
export type CommunityCatalog = {
    textures: CommunityTexture[]; worlds: CommunityWorld[]
}

/** How to show an item; icon is null when it has nothing to draw. */
/** `mass`: kg each, as the game weighs it; null for what it doesn't weigh. */
/** `faces`: a block drawn as a cube, its faces flat (the library turns them); null for anything else. */
export type ItemFaces = { top: string; bottom: string; side: string }
/** A tool: how many blows it lasts, and the hardest grade of rock it bites as it should (1 soft – 4 past rock), if it breaks rock. */
export type ItemTool = { uses: number; bites: number | null }
/** Armour: what a piece weighs (kg), the share of each kind of harm it stops where it covers, and how many blows it stands. */
export type ItemArmour = { mass: number; stops: { cut: number; pierce: number; blunt: number }; uses: number }
export type ItemInfo = { description: string; icon: string | null; mass: number | null; faces: ItemFaces | null; tool: ItemTool | null; armour: ItemArmour | null
    /** Worn: its place in the "worn" list; null for what isn't. */
    slot: number | null }
export type CreativeItem = ItemInfo & { item: string; stackMax: number; /** Taken in a form too, a stair of it (sprint 197): a block placed at sixteenths. */ formable: boolean; category: "building" | "furniture" | "nature" | "materials" | "matter" | "functional" | "vehicles" | "tools" | "armour" | "items" }

/**
 * A mod the player is developing: a folder in the active profile's mods/ (bridge/local_mods.h),
 * shaped as a registry mod so the same cards and page show it. Its dependencies are its
 * package.json's; it has no versions until it's published.
 */
export type LocalMod = RegistryMod & { path: string; dependencies: Record<string, string> }

/** `form`: held in a form, a stair of it, a slab (sprint 197); null for whole. */
export type Stack = { item: string; count: number; wear: number; form: string | null }

/** A tool in hand, as sculpt::KINDS names it, in its order. */
export const TOOL_IDS = ["box", "cylinder", "cone", "sphere", "cut", "bore", "frame", "truss", "beam"] as const
export type ToolId = (typeof TOOL_IDS)[number]
/**
 * What the right-hand rail asks of the game (src/client/hand.h: Hand::ACTIONS); `save`, `place`, `take` and `forget`
 * take a part's name in the library. `copy`, `paste` and `name` (Ctrl+C, V, S while building) are the keys' (sprint 74).
 */
export const ACTION_IDS = ["focus", "mirror", "undo", "start", "save", "place", "hollow", "level", "reset", "detach", "delete",
    "copy", "paste", "name", "take", "forget", "round"] as const
export type ActionId = (typeof ACTION_IDS)[number]
/** The actions that take a name. */
export const NAMED_ACTIONS = ["save", "place", "take", "forget"] as const satisfies readonly ActionId[]
export type NamedActionId = (typeof NAMED_ACTIONS)[number]
/** What the brush does with a shape (src/client/hand.h: Hand::BRUSHES). Joints are set from a part's menu, in the world. */
export const BRUSH_IDS = ["add", "cut", "paint", "pull", "part"] as const
export type BrushId = (typeof BRUSH_IDS)[number]
/** The brushes the rail picks, in its order (R steps through them). */
export const RAIL_BRUSHES = ["add", "cut", "paint"] as const satisfies readonly BrushId[]
/** piece::JOINTS (src/piece/machine.cpp): wheels steer and are driven by their joint (sprint 73). */
export type JointId = "fixed" | "rotary" | "hinge" | "steers" | "driven" | "steers_driven" | "sprung" | "control"
export type Ask = { action: Exclude<ActionId, NamedActionId> } | { action: NamedActionId; name: string }
    | { action: "relink"; other: string; joint: JointId | "none" }
    | { action: "socket"; joint: JointId } | { action: "unsocket"; socket: string }

/** The game as the HUD sees it (src/shell/state.cpp). Each section arrives whole when it changes. */
export type StateSections = {
    // reticle: a held gun's bloom, its cone's edge as a share of half the view's height; null: no gun held;
    // scope: looking down a gun's scope, how many times nearer it brings things; null when they aren't
    hud: { visible: boolean; crosshair: boolean; hotbar: boolean; health: boolean; breath: boolean; reticle: number | null; scope: number | null }
    player: { hp: number; hpMax: number; breath: number; breathMax: number }
    mapPose: { u: number; v: number; heading: number; height: number }
    hotbar: { size: number; selected: number }
    /** Flying (src/client/world/player/thrust.h): the speed set (m/s), and how it's going; null fields before the world's bodies are known. Apoapsis is null when it's escaping. */
    flight: { flying: false } | {
        flying: true; cruise: number; speed: number | null; altitude: number | null
        bound: boolean; apoapsis: number | null; periapsis: number | null
    }
    /** The tools in hand (src/sculpt): which and how big (sixteenths), while they're out. */
    tools: { out: false } | {
        /** `focused`: an object's on the workbench. `cursor`: the cursor's free (Tab, or a menu open): the page is clicked. */
        out: true; tool: ToolId; size: number; mirrored: boolean; focused: boolean; cursor: boolean
        /** A part's to be saved (Ctrl+S): the page asks its name (sprint 74). */
        naming: boolean
        /** The brush as it acts: creating, adding makes parts. */
        brush: BrushId
        /** Build mode (sprint 70): what's added is an object (true), or the world's (Alt held). */
        creating: boolean
        /** A new part's joint to what it's drawn on. */
        partJoint: JointId
    }
    /** The player's parts library by name (src/workshop/library.h: every world's), sorted. */
    library: string[]
    inventory: Record<string, { width: number; stacks: (Stack | null)[] }>
    /** The store open (sprint 201: a chest's), its own slots as the engine has them (bridge/state.cpp), or null. */
    storage: { at: NodePos; lists: Record<string, { width: number; stacks: (Stack | null)[] }> } | null
}

export type StateMessage = {
    [S in keyof StateSections]: { kind: "state"; section: S; value: StateSections[S] }
}[keyof StateSections]

/** A system's body as the engine holds it, in the page's units (src/shell/system.h: systemJson). */
export type SystemBodyWire = {
    id: string
    name: string
    parent: string | null // null orbits the star; else a planet
    color: string         // its swatch in lists
    phase: number         // 0..1: where it starts on its orbit, for the system view
    /** The playable world: its land, tilt and year are the world code (its Surface, in the World step). */
    playable: boolean
    orbit: number         // AU around the star; parent radii around a planet
    eccentricity: number
    inclination: number   // degrees
    mass: number          // log₁₀ Earth masses (the slider is logarithmic)
    formed: number        // 0..1: hot and close (0) to beyond the frost line (1)
    volatiles: number     // 0..1: the water and gases it formed with
    day: number           // rotation period, hours
    tilt: number          // degrees (the playable world's is in the world code)
    life: boolean         // whether life arises where it can
    spin: SpinWire        // a lock sets the day; `day` is only a free body's
    /** Its own land settings; null: the usual. The start body's are the world code's own. */
    land: BodyLandWire | null
}
/** How a body turns. Must match src/terragen/body.h Spin, in order. */
export const SPIN_WIRES = ["free", "partner", "star", "3:2", "2:1", "5:2"] as const
export type SpinWire = (typeof SPIN_WIRES)[number]
export type BodyLandWire = { continents: number; land: number; coast: number; mountains: number; roughness: number; temperature: number; humidity: number; rivers: number; caves: number; ores: number }
/** A system: its star (StarId), the star's mass (Suns) and metallicity ([Fe/H]), age (billions of years), wind (0..1), bodies (a planet before its moons). */
export type SystemWire = { star: string; starMass: number; metallicity: number; age: number; activity: number; companion: CompanionWire; bodies: SystemBodyWire[] }

/** One body's causes, as `system.preview` takes them (src/shell/system.cpp → terragen/body.h). */
export type BodyCausesWire = {
    id: string
    parent: string | null // null orbits the star; else a planet listed before it
    orbit: number         // AU around the star; parent radii around a planet
    eccentricity: number
    mass: number          // Earth masses
    formed: number        // 0..1: hot and close to beyond the frost line
    volatiles: number     // 0..1: the water and gases it formed with
    day: number           // hours
    life: boolean
    spin: SpinWire
}

export type BodyKind = "temperate" | "cold desert" | "hothouse" | "volcanic" | "ice shell" | "hydrocarbon" | "airless" | "giant"

/** What a body is today, and how it got there — everything the page shows about it comes from here. */
export type BodyCard = {
    id: string
    kind: BodyKind
    giant: boolean
    metal: number; rock: number; ice: number
    radius: number; gravity: number   // Earth = 1
    escape: number                    // km/s
    sunlight: number                  // Earth = 1
    temperature: number               // kelvin (cloud tops for a giant)
    equilibrium: number               // kelvin, without its air
    pressure: number | null           // bar; null: a giant, no surface
    gases: Partial<Record<"CO2" | "N2" | "O2" | "CH4" | "H2" | "He", number>>
    field: number; heat: number; tidal: number
    ocean: boolean; plates: boolean; volcanism: boolean; locked: boolean; spin: SpinWire; day: number /* hours a turn takes, as it spins */
    /** Its shells, centre outward: outer edge as a share of the radius. */
    layers: { name: "core" | "mantle" | "crust" | "ocean" | "ice" | "metallic hydrogen" | "envelope"; outer: number; molten: boolean }[]
    history: { age: number; text: string }[]  // billions of years after formation
}

/** An element's identity, for the periodic table (matter/elements.json). Grid row 9–10: the f-block. */
export type MatterElement = {
    number: number; symbol: string; name: string; mass: number
    category: "nonmetal" | "noble" | "alkali" | "alkaline" | "metalloid" | "halogen" | "post" | "transition" | "lanthanide" | "actinide"
    period: number; group: number | null; row: number; col: number
    color: string   // for drawing its atoms
    radius: number  // covalent radius, pm
}

export type MatterStructure =
    | { type: "molecule"; atoms: [string, number, number, number][]; bonds: [number, number, number][] } // ångströms; bond order
    | { type: "crystal"; lattice: "fcc" | "bcc" | "diamond" | "rocksalt" | "layered"; atoms: string[] }

/** A substance with its phase anchors (matter/substances.json), its phase boundaries sampled by the engine (src/matter). */
export type MatterSubstance = {
    id: string; name: string; formula: string
    kind: "element" | "compound"
    composition: Record<string, number>
    molar_mass: number
    triple: [number, number]; critical: [number, number] // [kelvin, pascals]
    boil: number | null; sublime?: number                // at 1 atm
    fusion: number; vaporization: number                 // kJ/mol
    density: { solid: number; liquid: number }           // kg/m³
    conductivity: { solid: number; liquid: number; gas: number } // W/(m·K)
    heat_capacity: number                                // J/(kg·K)
    hardness?: number                                    // Mohs
    approximate: boolean
    note: string
    structure: MatterStructure
    curves: { sublimation: [number, number][]; vapour: [number, number][]; melting: [number, number][] }
}

export type MatterState = "solid" | "liquid" | "gas" | "supercritical"

/** A reaction (matter/reactions.json): balanced on load by the engine. */
export type MatterReaction = {
    id: string; name: string; note: string
    reactants: Record<string, number>; products: Record<string, number>
    heat: number        // kJ released per reaction as written (negative: takes heat)
    activation: number  // kJ/mol
    factor: number      // per second
    energy?: "electricity" | "light"
    requires?: { substance: string; state: MatterState }[]
}

export type MatterBlendKind = "rock" | "sediment" | "soil" | "clay" | "organic" | "ceramic" | "binder" | "glass" | "metal"

/** A blend: a named mixture of substances by mass, what a block is made of (matter/blends.json). A rock's or
 * sediment's `origin` says how it formed. */
export type MatterBlend = {
    id: string; name: string; note?: string
    kind: MatterBlendKind
    origin?: "igneous" | "metamorphic" | "sedimentary" | "sediment" | "impact"
    parts: Record<string, number>
}

/** A mixture as the Reactor holds it between steps; the engine steps it (`matter.react`). */
export type MatterMixture = {
    amounts: Record<string, number> // moles
    temperature: number             // kelvin
}

/** One block of a sandbox, as the page sets it (src/shell/wiki.cpp): solids or liquids by share of its volume, or a gas by mole share. */
export type SandboxBlock = {
    at: [number, number, number] // y is up
    node?: string                // a block of the game's, by name
    add?: Record<string, number> // moles of substances put in it (a crucible's charge)
    temperature?: number         // K
    power?: number               // watts put into it (what's heating it, if it can run short)
    hold?: boolean               // kept at that temperature (what's heating it)
}

/** A few blocks of the world to make (src/sandbox/stage.h): blocks along each side (1..16), the room around it. */
export type SandboxSpec = {
    size: [number, number, number]
    ambient: number  // K
    pressure: number // Pa
    air: Record<string, number> // the room's gas by mole share
    blocks: SandboxBlock[]
    blows?: { at: [number, number, number]; rate: number; until: number }[] // the room's air pushed in: moles a second, till then (s)
    pours?: { at: [number, number, number]; substance: string; rate: number; temperature?: number; until: number }[] // moles a second, till then (s)
}

/** One of the wiki's Movement scenes (game/moves.json). */
export type SceneKind = "movement" | "vehicles" | "ground"
export type MoveScene = { id: string; group: string; title: string; keys: string; note: string; later?: boolean }
export type MoveState = { time: number; doing: string; pace: number; mass?: number }

export type ReliefState = { round: number; rounds: number }

/** A place a plant grows, as terragen knows a column (src/flora/flora.h: Site). */
export type FloraSite = {
    heat: number; wet: number; season: number; fertility: number; sand: number; clay: number; stones: number
    depth: number; wind: number; slope: number; upset: number; light: number; bank: boolean
}
export type FloraLineage = { name: string; preset: string; group: string; leaf: string; bark: string; lives: boolean }
/** One of a plant's genes (src/flora/flora.h: GENES): what it was born with or set to, and what its site grew of it. */
export type FloraGene = { id: string; label: string; group: string; lo: number; hi: number; whole: boolean; value: number; grown: number; set: boolean }
/** What grew there (src/shell/flora.cpp); `limit` and `why`: none, cold, drought, hunger, rooting, shade or wet. */
export type FloraState = {
    lineages: FloraLineage[]
    genes: FloraGene[]
    strategy: { warmth: number; water: number; light: number; food: number; rooting: number; vigour: number; disturbance: number; strategy: string; limit: string }
    traits: { lives: boolean; why: string; evergreen: boolean; leafing: number; flowering: number; leaf: string }
    /** Whole blocks' worth of each part. */
    blocks: Record<string, number>
    /** Its voxels to a block"s side. */
    grain: number
    /** How it"s drawn: its graph as a voxel-styled mesh, or its voxels as the map places them. */
    look: FloraLook
    /** What the mesh came to (flora/derive/mesh.h), beside what its voxels would cost. */
    mesh: { quads: number; beams: number; leaves: number; templates: number; leafGrain: number; voxelFaces: number }
}
export type FloraLook = "mesh" | "game" | "voxels"

/** In the page's pixels, with the device pixels per page pixel it was laid out at (wiki/sceneRect.ts). */
export type SceneRect = { x: number; y: number; width: number; height: number; scale: number }

export type SandboxFrame = {
    size: [number, number, number]
    time: number          // s simulated
    main: number[]        // index into matter.list's substances, −1: only gas
    state: MatterState[]  // of `main`
    fill: number[]        // share of the block that's solid or liquid
    temperature: number[] // K
    activity: number[]    // W of reaction heat (+ released)
    vapour: number[]      // the gas most unlike the room's air, −1: none
    haze: number[]        // 0..1: how much of the block's gas that is
}


/**
 * Values game Lua sets for this player's page (player:set_ui). The page keeps
 * the latest per key; null clears it. Each key's owner is noted.
 */
/** A mod's HUD piece (server/game/modapi/ui). */
export type ModPiece = {
    mod: string
    id: string
    at: "top-left" | "top" | "top-right" | "left" | "crosshair" | "right" | "bottom-left" | "bottom" | "bottom-right"
    /** The game's own piece (`ui:counter`), or the mod's (`horde:points`: its view/hud/points.vue, in a frame, sprint 187). */
    as: string
    props: Record<string, unknown>
}

/** A mod's panel open for this player (sprint 187): its piece (`horde:shop`, view/shop.vue), its title, its props. */
export type ModPanel = {
    mod: string
    id: string
    as: string
    title: string
    /** The view draws its own frame: shown alone, floating (sprint 195). */
    bare: boolean
    props: Record<string, unknown>
}

export type UiValues = {
    /**
     * The engine (server/game/dig): what digging tools move (each tool's groups of blocks), the forms
     * F offers with one (bore: the tool's cells along where they look, nearest first, across wide, out to along; cell: the tool's cell of its grid aimed into, along³; box: a hole or trench; round: a pit; level: all over a level, cleared deep
     * above it), each in sizes (sixteenths along × across × deep), and this player's chosen one
     * (null: the first). Sprint 124.
     */
    dig: {
        /** Each digging tool: the groups of blocks it moves, its cell (sixteenths) that it bores in, and how many a second. */
        tools: Record<string, { moves: string[]; cell: number; rate: number }>
        operations: { id: string; name: string; shape: "bore" | "cell" | "box" | "round" | "level"; sizes: { id: string; name: string; along: number; across: number; deep: number }[] }[]
        chosen: { operation: string; size: string } | null
    }
    /**
     * The engine (server/game/arms): what each item is as arms, told as a player joins (sprint 154). A gun:
     * how it works (arms::Action), its rounds a second, rounds it holds, seconds to load (all, or `each`), the round it
     * takes, what it weighs (kg), how hard it kicks (m/s) and the harm of a shot. The page shows; the client's firing reads it.
     */
    arms: {
        guns: Record<string, { action: string; rate: number; magazine: number; reload: number; each: boolean; round: string; weight: number; recoil: number; harm: number; pellets: number }>
        /** Spouts (sprint 189): drops a second, poured while the dig button's held. */
        spouts: Record<string, { rate: number }>
        grenades: string[]
        detonators: string[]
    }
    /**
     * The engine (server/game/modapi/ui): what the mods show this player on their HUD, in mod load order:
     * each piece at its anchor, a stock `ui:` piece (`as`) with its props (sprint 185).
     */
    mod_hud: ModPiece[]
    /** The engine (server/game/modapi/panels): mods' panels open for this player, the last opened last (sprint 187). */
    mod_panels: ModPanel[]
    /** The engine (server/runtime/players/stations): the station this player has open, a block they used (sprint
     *  200). A crafting bench: the inventory screen shows the whole 3 × 3 crafting grid while it's set. */
    station: { kind: "crafting"; at: NodePos } | { kind: "storage"; at: NodePos; slots: number }
        | { kind: "kiln" | "furnace"; at: NodePos; burn: number; fired: number } | null
    /** The engine (server/game/modapi/keys): the game's keys mods have taken, and what each does now ({ wiki: "Shop" }). */
    keys: Record<string, string>
    /** The engine (server/game/modapi/ui): the track this player's game plays in place of the playlist (a mod's
     *  player.ui.music), its file as the client keeps it beside the views; null, the playlist. */
    music: { file: string; title: string }
    /** The engine (server/game/modapi/ui): the game's own HUD pieces a mod hides for this player, its own drawn instead
     *  (player.ui.stock); a piece left out is shown. null, all shown. */
    stock: { health?: boolean; breath?: boolean; hotbar?: boolean; crosshair?: boolean }
    /** The engine (server/game/modapi/prompts): the mod's prompt this player looks at, and how far into holding it (0–1); null none. */
    prompt: { text: string; cost: string; hold: number; progress: number }
    /** The engine (server/game/modapi/deaths): this player is dead; who killed them (a name or species), and why they wait if a mod holds them. null alive. */
    death: { by: string | null; held: string | null }
    /** The engine (server/game/modapi/ui): a line over the game for some seconds; `n` tells one from the next. */
    toast: { n: number; text: string; seconds: number }
    /** The engine (server/game/arms): the gun this player holds, what's loaded and what they carry for it (`endless`, in creative); null holding none. */
    "arms.held": { gun: string; loaded: number; magazine: number; carried: number; endless: boolean; reloading: boolean }
    /** The engine (server/game/arms/spouts): the spout this player holds and the litres in its tank (sprint 189); null holding none. */
    "arms.spout": { spout: string; litres: number; tank: number }
	/** The engine (server/player.cpp): the server permits this player to use the creative catalogue. */
	creative: boolean
    /**
     * The engine (server/player.cpp): the body the player's on and what they've explored of it.
     * `code` is the world's; `body` (an atlas world's) names which of its
     * bodies, whose world is its own (size, radius); `bodies` every body
     * that can be stood on, the home first.
     */
    map: { code: string; body?: string; name?: string; bodies?: { id: string; name: string }[]; size: number; radius: number; sea: number; star: StarId; tilt: number; mode: "creative" | "survival"; explored: string; grid: number }
    /** The engine (server/player.cpp): the player's place on the world model and the current date. */
    map_position: { x: number; z: number; body?: string; date: number }
    /** The engine (server/player.cpp): the world's rules give this player the wiki (key G) */
    wiki: boolean
    /** The engine (server/matter.cpp): the reactions this player has seen happen in the world (ids) */
    discovered: string[]
    /** The engine (server/player.cpp): the body the player is on (an atlas world's; `home` the world's own) */
    body: { id: string; name: string; home: boolean }
    /** The engine (server/planet.cpp): travelling to another body (/travel): the screen while its land is made */
    travel: { body: string; name: string }
    /** The engine (server/game/command_book.cpp): every command this player may run, sent on joining and when the mods' change */
    commands: CommandInfo[]
    /** The engine (server/weather.cpp): the weather where the player stands */
    weather: {
        temperature: number // °C
        humidity: number    // 0..1
        precipitation: number // mm/h
        snow: boolean
        wind: { x: number; z: number } // m/s, east and north
        pressure: number    // hPa
        events?: string[]   // thunderstorm, blizzard, fog, hurricane, drought, ashfall
    }
}


/**
 * A line of chat: `from` who said it (null: the server's own, a reply or an announcement);
 * `tone` which (server/app/server.cpp: handleChat).
 */
export type ChatLine = { from: string | null; text: string; tone: "said" | "server" | "announce" }

/** An argument a mod's command takes, as it declared it (apps/cli runtime/api/game/commands.ts). */
export type CommandArg = {
    name: string
    type: "string" | "number" | "integer" | "boolean" | "player" | "position"
    optional: boolean
    /** What may be typed: nothing else is accepted. */
    options?: string[]
    /** What it is, shown while it's typed. */
    description?: string
    /** Values offered while it's typed; others are accepted too. */
    suggest?: CommandChoice[]
}

/** A value the palette offers for an argument, and what it means. */
export type CommandChoice = { value: string; description?: string }

/**
 * A command this player may run (server/game/command_book.cpp): its whole path ("kiln light"),
 * how chat writes what it takes, and, for a mod's, each argument typed.
 */
export type CommandInfo = { name: string; usage: string; description: string; args?: CommandArg[] }

/** A piece over a film's picture, as it is at its moment: `t` s up of its `seconds`. */
export type FilmOver = {
    key: string
    /** "ui:title", or a mod's own ("tour:label", its view/film/label.vue). */
    piece: string
    props: Record<string, unknown>
    t: number
    seconds: number
    /** Where what it's kept on is, in shares of the picture, and whether it's in sight. */
    pin?: { x: number; y: number; seen: boolean }
}
/** A shot's moment (sprint 207): the page's frame `n`, `marking` it once it's drawn (filmed), or not (played live). */
export type FilmState = { n: number; marking: boolean; over: FilmOver[] }

export type UiMessage = {
    [K in keyof UiValues]: { kind: "ui"; key: K; value: UiValues[K] | null }
}[keyof UiValues]

/** Events the page sends game Lua (core.register_on_ui_event), by name. */
export type UiEvents = {
	/** A mod's panel asked for something (its defineEmits): its mod hears it (server/game/modapi/panels). Sprint 187. */
	"panel.event": { mod: string; id: string; name: string; args: unknown[] }
	/** The player closed a mod's panel (Esc, its ×). */
	"panel.close": { mod: string; id: string }
	/** Creative: go to the ground at a place (radians); the engine (server/player.cpp) checks and moves the player. */
	"map.teleport": { latitude: number; longitude: number }
	/** Replace one hotbar slot from the catalogue; the engine (server/player.cpp) validates it. */
	"creative.take": { item: string; slot: number; count: number; form?: string }
	"creative.clear": { slot: number }
	/** The operation a shovel does (server/game/dig); null: the first. */
	"dig.choose": { operation: string; size: string } | null
	/** The player shut the station they had open (sprint 200): the server puts its grid back (server/runtime/players/stations). */
	"station.close": Record<string, never>
}

export type UiEvent = { [E in keyof UiEvents]: { name: E; payload: UiEvents[E] } }[keyof UiEvents]

/**
 * The player's ArcLabs account (src/shell/account.cpp). Signing in is the
 * device flow: `pending` holds the code the browser's approval page shows.
 * Sent whole as an `account` message whenever it changes.
 */
export type Account =
    | { status: "signedOut"; problem?: string }
    | { status: "starting" }
    | { status: "pending"; code: string; url: string }
    | { status: "checking" }
    | { status: "signedIn"; id: string; username: string; name: string | null }
    | { status: "unreachable"; problem: string }

/** A link on a player's profile, as the site shows it. */
export type ProfileLink = { label: string; url: string }
/**
 * The signed-in player's own profile, as they edit it (arclabs: api/terrafirma/profile). What
 * others see on their page beside the handle; never the email.
 */
export type AccountProfile = {
    id: string
    username: string
    name: string | null
    bio: string | null
    location: string | null
    website: string | null
    links: ProfileLink[]
    createdAt: string
}
/** What the profile page sends: only the fields changed; an empty text clears its field. */
export type ProfileEdit = Partial<{ bio: string; location: string; website: string; links: ProfileLink[] }>

/** An ArcLabs player, as Terraverse's friends list shows them. */
export type Player = { id: string; username: string; name: string | null }
/** Where a player is: the menu, someone's world, or their own (hosting; `open`: friends can join). */
export type Presence = { state: "menu" | "playing" | "hosting"; world: string | null; open: boolean }
/** A friend, with where they are now (null: offline). */
export type Friend = Player & { presence: Presence | null }
export type Invite = { id: string; from: Player; world: string; expiresAt: string }

/**
 * Friends, presence and invites (src/shell/social.cpp ← arclabs
 * platform/terrafirma/social.ts). Null while signed out. `view` is null until
 * the backend first answers; `problem` says why it may be stale.
 */
export type Social = {
    me: Presence
    /** In the player's own world: they can open it to friends and invite. */
    joinable: boolean
    view: { friends: Friend[]; incoming: Player[]; outgoing: Player[]; invites: Invite[] } | null
    problem?: string
}

/**
 * The Planetarium (src/shell/planetarium.h): the native planet drawn under the
 * page while shown. Places are radians; a cell is the atlas's
 * (terragen::Atlas::Cell) at the sea there.
 */
export type PlanetariumPlace = { latitude: number; longitude: number }
export type PlanetariumCell = { region: "segment" | "cap" | "core"; index: number; i: number; j: number; k: number }
/**
 * What's over a body's land (planetarium.layer): an overlay painted natively from the world
 * model as each tile is built (as sharp as the land; on every body shown, unless `explored`
 * masks it to what the player's seen of theirs: server/player.cpp's grid, a bit a cell, base64), on a
 * date (0..1 through the year; none: the year's mean); an image the page painted (the weather:
 * RGBA, base64, the preview's layout); the body cut open; or nothing.
 */
export type PlanetariumLayer =
    | { overlay: Exclude<OverlayId, "terrain" | "weather">; date?: number; explored?: { grid: number; mask: string } }
    | { width: number; height: number; rgba: string }
    | { inside: true }
    | { none: true }

/** The composed views (src/shell/planetarium.h): the main menu's, and Play's (the selected world in full view, mostly lit). */
export type PlanetariumShot = "home" | "play"

/** Where `planetarium.fly` takes the camera: what's left out stays as it is. */
export type PlanetariumFlight = {
    body?: string // a body's id, or "star"
    latitude?: number
    longitude?: number
    altitude?: number // blocks over the sea; or
    radii?: number    // the body's radii over its sea
    lit?: boolean     // over the side the star lights (no latitude or longitude with it)
    seconds: number
}

export type PlanetariumMarker = PlanetariumPlace & { colour: string /* "#rrggbb" */; altitude?: number /* blocks over the sea */ }
/** In game the body is always the world being played (null); on the create screen, the world being made. */
/** A world (its code); in game, `body` one of its bodies (by id), drawn from its tiles. */
/** `tuned`: a lab's knobs' revision (bridge/lab.ts), so a changed tuning is another body to show. */
/** `parts` (the terragen lab's): the land's parts each on or off (its tuning's parts.*), only in what's shown */
export type PlanetariumBody = null | { code: string; body?: string; tuned?: number; parts?: Record<string, boolean> }
/** Where the planet is drawn: a part of the page (page pixels), or the whole window. (A request is spread into the message, so it's never null.) */
export type PlanetariumViewport = { whole: true } | { x: number; y: number; width: number; height: number }
/** A body under the mouse: who it is, and its disc on screen (page pixels). */
export type PlanetariumHover = { id: string; name: string; kind: string; x: number; y: number; radius: number }
/** One stage of making a world: kept (read from what was kept), so far in seconds; `share` 0..1 while running, if it counts. */
export type LoadingStage = { id: string; label: string; state: "waiting" | "running" | "done" | "kept"; seconds: number; share: number | null }
/** A world being made: how far as a whole (0..1, weighed by each stage's usual time), and its stages in order. */
export type Loading = { share: number; stages: LoadingStage[] }
export type PlanetariumMessage =
    | { kind: "planetarium"; event: "picked"; latitude: number; longitude: number; cell: PlanetariumCell }
    /** The block under the mouse in a scene (index into its frame), −1 for none. */
    | { kind: "scene"; event: "hover"; index: number }
    /** The host's clock while it runs (the menu's): the date, 0..1 through the year. */
    | { kind: "planetarium"; event: "time"; date: number; running: boolean }
    /** What's under the mouse, as it changes or moves: where it's drawn (page pixels); the star's id "star". */
    | { kind: "planetarium"; event: "hovered"; body: PlanetariumHover | null }
    /** A double click flew the camera to a body (the star: out to the whole system). */
    | { kind: "planetarium"; event: "chosen"; body: string }
    /** A body asked for is being made: how far, by stage (shell/loading.h); null once it's shown. */
    | { kind: "planetarium"; event: "making"; loading: Loading | null }

/** Engine → UI */
/** Where the debugger sits beside the game. */
export type DockSide = "right" | "bottom"
export type LogLevel = "error" | "warning" | "action" | "info" | "verbose"
/** One line of the engine's log. `seq` counts from the engine's start; `time` is ms since the epoch. */
export type LogLine = { seq: number; time: number; level: LogLevel; thread: string; text: string }
/**
 * One frame, from the recorder (trace/trace.h). Times are ms since the engine
 * started. `threads` is each thread's time in each zone it closed during the
 * frame, by name, nested ones included (a zone's time is in its parent's too).
 * `counters` is each value reported during the frame (blocks drawn, draw
 * calls, packets: the old profiler's pages), folded as its kind says.
 */
export type PerfFrame = {
    id: number; start: number; end: number
    threads: Record<string, Record<string, number>>
    counters: Record<string, number>
    /** What the client sent and received, flat, five numbers a type: type, 0 in / 1 out, count, bytes, largest. */
    net: number[]
}
/** The client's messages over a range: `messages` flat, six numbers each (time ms, 0 in / 1 out, type, channel, reliable, bytes); `heads` each incoming one's first payload bytes, as hex. */
export type NetCapture = { messages: number[]; heads: string[] }
/** A player on the local server, as the Server tab lists them. `rtt` ms, null unknown; `connected` seconds. */
export type ServerPlayer = { name: string; position: [number, number, number]; hp: number; rtt: number | null; connected: number; protocol: number }
/** A mod the local server runs: `source` the game's own or one the player added. */
/** A TypeScript mod the local server runs (its server folder's .terra/manifest.json). */
export type ServerMod = { name: string; version: string; source: "game" | "user" }
/** The server the game's connected to. Local: all of it; remote: `local` false and its address alone. */
/**
 * A game system as the debugger's World tab shows it (shell/host/inspectors.h): its
 * numbers now, and its controls with their values. Using one sends `inspect.act`.
 */
/** What one inspected system says of itself, for the debugger tab it names (shell/host/inspectors.h). */
export type InspectorState = WorldInspector | MotionInspector | FigureInspector | PreviewInspector
/** The World tab's: numbers now, and controls. */
export type WorldInspector = {
    tab: "world"
    title: string
    about: string
    stats: { label: string; value: string }[]
    controls: InspectorControl[]
}
/** The Body tab's viewer (bridge/motion_preview.h): what it plays, and how. `pace` legs/s, below 0 the stride's own. */
export type PreviewInspector = {
    tab: "body"; title: string; role: string; variant: string; ghost: string | null; pace: number; speed: number; held: boolean
    orbit: PreviewOrbit; body: boolean; skeleton: boolean
}
/** Where the viewer looks from: `yaw` radians round it (0 from in front), `pitch` up over it, `zoom` × what frames it. */
export type PreviewOrbit = { yaw: number; pitch: number; zoom: number }
/** What of the figure the viewer draws: one or both. */
export type PreviewShows = { body: boolean; skeleton: boolean }
/** What an inspected system's control is given: a choice, a toggle, a number, the viewer's box or what it plays. */
export type InspectValue = string | number | boolean | null | SceneRect | { role: string; variant: string; ghost: string | null } | PreviewOrbit | PreviewShows
/**
 * The motion library (bridge/motion.h): every role in the store, its clips, which is active in game now (`chosen`)
 * and its `default` (set by hand in the store). `discards`: there's a store to discard from (a source checkout).
 */
export type MotionInspector = { tab: "body"; title: string; discards: boolean; roles: MotionRole[] }
export type MotionRole = { role: string; kind: "cycle" | "clip"; chosen: string; default: string; variants: MotionVariant[] }
/**
 * `pace` legs/s; a cycle's `period` (s a stride), a clip's `seconds`. One Kimodo made (bun sweep:motion) has its
 * `score` (0..1) and what scoring noticed.
 */
export type MotionVariant = { id: string; about: string; pace: number; period?: number; seconds?: number; score?: number; notes?: string }
/**
 * The Body tab's figure (client/world/player/figure_inspect.h): yours, as it was last posed. `pace` nodes/s;
 * `strideShare`/`moveShare` how much of what's drawn is recorded strides / a move, 0..1; `headShake` its head's
 * shake over a person's at that pace; `blend` the strides it's going between; `playing` the move's role.
 */
export type FigureInspector =
    | { tab: "body"; title: string; shown: false }
    | {
          tab: "body"; title: string; shown: true; stance: string; pace: number; airborne: boolean; strideShare: number; phase: number
          headShake: number; planted: [boolean, boolean]; blend: { role: string; weight: number }[]; playing: string | null; moveShare: number
      }
export type InspectorControl =
    | { id: string; label: string; type: "choice"; value: string; options: { id: string; label: string; about: string }[] }
    | { id: string; label: string; type: "toggle"; value: boolean; about: string }
    | { id: string; label: string; type: "button"; about: string }

export type ServerSummary =
    | { local: true; address: string; version: string; game: string; world: string; uptime: number; lag: number; players: ServerPlayer[]; mods: ServerMod[] }
    | { local: false; address: string }
/** The game process: CPU as a share of one core (%), resident memory (bytes), and each thread where the OS says. */
export type ProcessSample = { pid: number; cpu: number; rss: number; threads: { name: string; cpu: number }[] }
/** A process of the game's tree (the engine, Chromium's, terra's sidecar): its memory, bytes. `private` is what it alone holds. */
export type MemoryProcess = { pid: number; role: string; rss: number; pss: number; private: number; swap: number; gpu: number }
/** Who holds what, as an owner says (library/platform/trace/owned.h): bytes, and how many of whatever it holds. */
export type MemoryOwner = { name: string; bytes: number; count: number; gpu: boolean }
/**
 * Where the memory was, sampled ten times a second (shell/host/memory.h); the processes,
 * the machine and the card once a second, carried between. `t` ms since the engine started;
 * bytes throughout. `heap` is malloc's in use. The card's figures are 0 where its driver
 * isn't read (NVIDIA's only, for now); `gpuOthers` is what processes outside the game hold on it.
 * Off Linux only the owners are read, the rest 0.
 */
export type MemorySample = {
    seq: number; t: number
    processes: MemoryProcess[]
    available: number; total: number; swapUsed: number; swapTotal: number
    heap: number
    gpuTotal: number; gpuFree: number; gpuOthers: number
    owners: MemoryOwner[]
}
/** A span kept for a waterfall: `lane` "startup" for the server's start (its init, each mod's load). ms since the engine started. */
export type TraceMark = { lane: string; what: string; start: number; end: number }
/** A moment on the connection; `command` set when it's the first arrival of that message type since connecting. */
export type NetEvent = { time: number; what: string; command: number }
/**
 * Every thread's zones over a range, whole. `spans` is flat, four numbers a
 * zone: name (an index into names), depth, start ms, end ms. `since` is the
 * oldest zone the thread still had; before it, its ring had moved on. Every
 * thread is listed, idle ones too.
 */
export type PerfCapture = { names: string[]; tracks: { thread: string; since: number; spans: number[] }[] }

export type EngineMessage =
    | { kind: "mode"; mode: Mode }
    /** The debugger's page only: the side it's docked on, sent when ready and on every change. */
    | { kind: "debugger.dock"; side: DockSide }
    /** The debugger's page only: what the engine has logged since it last sent (all it kept, to a fresh page). */
    | { kind: "debugger.log"; lines: LogLine[] }
    /** The debugger's page only: frames ended since the last, ~10 times a second (all kept, to a fresh page). */
    | { kind: "perf.frames"; frames: PerfFrame[]; units: Record<string, string>; /** the frame cap, fps (fps_max) */ target: number }
    /** The debugger's page only: message types' names by number, each way, once per page. */
    | { kind: "net.names"; names: { in: string[]; out: string[] } }
    /** The debugger's page only: connection events as they happen (all kept, to a fresh page). */
    | { kind: "net.events"; events: NetEvent[] }
    /** The debugger's page only, once a second: the server (null outside a world) and the process. */
    | { kind: "server.summary"; server: ServerSummary | null; process: ProcessSample }
    /** The debugger's page only, a few times a second: the game's systems, by name (empty outside a world). */
    | { kind: "inspect.state"; tab: "world" | "body"; inspectors: Record<string, InspectorState> }
    /** The debugger's page only, once a second: memory samples since the last (all kept, an hour, to a fresh page). */
    | { kind: "memory.samples"; samples: MemorySample[] }
    /** The debugger's page only: marks made since the last (all kept, to a fresh page). */
    | { kind: "server.marks"; marks: TraceMark[] }
    /** How far the world being entered has got, by stage; null once it's there (or it never got there). */
    | { kind: "entering"; loading: Loading | null }
    | { kind: "error"; message: string }
    /** What's over a shot's picture (client/app/film/overlay.cpp); null once the camera's the player's again. */
    | { kind: "film"; value: FilmState | null }
    | { kind: "items"; items: Record<string, ItemInfo> }
    /** `with`: what it opens on, as the key that opened it gives it (the palette's list: "", ":" or ">"). */
    | { kind: "screen"; screen: ScreenName | null; with?: { prefix: string } }
    /** A line the server sent (client/app/shell/bridge/chat.h): one at a time, as they come. */
    | { kind: "chat"; line: ChatLine }
    /** What the engine logged at the chat_log_level setting or worse: the palette's Developer log, never chat. */
    | { kind: "log"; level: LogLevel; text: string }
    | { kind: "account"; account: Account }
    | { kind: "social"; social: Social | null }
    | PlanetariumMessage
    | FloragenMessage
    | FaunagenMessage
    | EffectsMessage
    | SoundMessage
    | StateMessage
    | UiMessage

/** UI → Engine: each intent's request and the engine's response. */
export type Intents = {
    ready: { request: {}; response: null }
    capture: { request: { keyboard: boolean }; response: null }
    /** The page's own cost over the last second (ms): debugger counters (bridge/pagePerf.ts). */
    "page.perf": { request: { longestTask: number; busy: number; longestGap: number }; response: null }
    /** The debugger's page only (debugger.html), from here to debugger.close. */
    "debugger.dock": { request: { side: DockSide }; response: null }
    /** Its edge is held: the engine sizes it by the mouse until the button comes up. */
    "debugger.drag": { request: {}; response: null }
    "debugger.close": { request: {}; response: null }
    /** The debugger's tab showing: the engine describes only the World or Body tab's inspectors, while it shows. */
    "debugger.tab": { request: { tab: string }; response: null }
    /** Every thread's zones over [from, to] ms, whole: what the recorder still has of them. Answered off the game's thread. */
    "perf.capture": { request: { from: number; to: number }; response: PerfCapture }
    /** Everything the recorder has, as a report folder: summary.md, frames.jsonl, spans.jsonl, trace.json (Perfetto). */
    "perf.export": { request: {}; response: { path: string } }
    /** Every memory sample kept, as a report folder: summary.md, samples.jsonl. */
    "memory.report": { request: {}; response: { path: string } }
    /** The debugger's page only: text onto the system clipboard (the page's own clipboard is refused there). */
    "clipboard.copy": { request: { text: string }; response: null }
    /** The debugger's page only: a control of an inspected system used (a button's value is null). */
    "inspect.act": { request: { name: string; control: string; value: InspectValue }; response: null }
    /** The client's messages over [from, to] ms, whole. Answered off the game's thread. */
    "net.capture": { request: { from: number; to: number }; response: NetCapture }
    "update.check": { request: {}; response: UpdateCheck }
    "worlds.list": { request: {}; response: World[] }
    "worlds.pin": { request: { path: string; pinned: boolean }; response: null }
    "worlds.rename": { request: { path: string; name: string }; response: null }
    "servers.list": { request: {}; response: ServerDirectory }
    /** Dead: up again where the world puts them. The server ignores it while a mod holds the dead. */
    "player.respawn": { request: {}; response: null }
    "games.list": { request: {}; response: Game[] }
    /** Its world made if it's the first time, then entered as one's own is. Refused with why. */
    "games.play": { request: { name: string }; response: null }
    /** A terra:// ref: the menu leaves for it on its next frame. Refused with why, when it can't. */
    "servers.join": { request: { ref: string }; response: null }
    "servers.favorite.set": { request: { id: string; favorite: boolean }; response: null }
    "registry.front": { request: {}; response: RegistryFront }
    "registry.search": { request: RegistrySearch; response: RegistryResults }
    "registry.mod": { request: { name: string }; response: RegistryMod }
    /** What a player has published (backend: registry/owners/@handle); null when nothing. */
    "registry.owner": { request: { scope: string }; response: RegistryOwner | null }
    /** One file of a mod's latest version, as text, for the source view. */
    "registry.file": { request: { name: string; path: string }; response: string }
    "community.list": { request: {}; response: CommunityCatalog }
    /** The active profile's own mods (src/shell/bridge/local_mods.cpp). */
    "mods.local": { request: {}; response: LocalMod[] }
    /** One of them, loaded by terra: its blocks and items as the Library shows them. Refused with terra's reason when it doesn't load. */
    "mods.contents": { request: { path: string }; response: CreativeItem[] }
    /** User-installed mods are selected per world; built-ins are required by this build. */
    /** A local texture pack is used after restarting Terraverse; empty id restores defaults. */
    "community.texture.set": { request: { id: string }; response: null }
    /** settings: written to the world's world.mt — creative_mode, enable_damage, tf_* (src/shell/worlds.cpp) */
    /** `mods`: registry mods (@scope/name) on top of the game's own, fetched into the world's server folder before it answers. */
    "world.mods": { request: { path: string }; response: WorldMods }
    /** `mods`: @scope/name, or @scope/name@1.2.3 to move to that version. */
    "world.mods.add": { request: { path: string; mods: string[] }; response: WorldMods }
    "world.mods.remove": { request: { path: string; name: string }; response: WorldMods }
    "worlds.create": { request: { name: string; code: string; settings: Record<string, string | number | boolean>; mods: string[] }; response: World }
    /** terragen's preview of a world code; date 0..1 through the year (src/shell/menu.cpp) */
    /** `body`: in game, a body of the world (its world is its own, not a code) */
    "worldgen.preview": { request: { code: string; body?: string; date: number | null; resolution: number }; response: PreviewWire }
    /** a settled year of the world's weather, `snapshots` maps through it (src/shell/menu.cpp) */
    "weather.preview": { request: { code: string; snapshots: number }; response: WeatherWire }
    "worlds.delete": { request: { path: string }; response: null }
    /** The building blocks: every element, and every substance with its phase curves (src/shell/matter.cpp) */
    "matter.list": { request: {}; response: { elements: MatterElement[]; substances: MatterSubstance[]; reactions: MatterReaction[]; blends: MatterBlend[] } }
    /** The wiki's sandboxes: tiny pieces of the universe run with the game's physics (src/sandbox) */
    "sandbox.create": { request: SandboxSpec; response: { id: number } }
    "sandbox.step": { request: { id: number; seconds: number }; response: SandboxFrame }
    "sandbox.drop": { request: { id: number }; response: null }
    /** A sandbox drawn natively where the page leaves room (src/shell/scene.h); */
    "moves.list": { request: { scenes: SceneKind }; response: MoveScene[] }
    "moves.show": { request: { scenes: SceneKind; id: string; rect: SceneRect; right: number }; response: null }
    "moves.set": { request: { speed: number; running: boolean }; response: null }
    "moves.restart": { request: {}; response: null }
    "moves.state": { request: {}; response: MoveState }
    "relief.show": { request: { rect: SceneRect; right: number }; response: null }
    "relief.set": { request: { lens: string; speed: number; running: boolean }; response: null }
    "relief.restart": { request: {}; response: null }
    "relief.state": { request: {}; response: ReliefState }
    "flora.show": { request: { rect: SceneRect; right: number }; response: null }
    "flora.set": { request: { world: string; lineage: number; plant: number; look: FloraLook; leafGrain: number; push: boolean; life: { age: number; season: number }; genes: Record<string, number>; site: FloraSite }; response: FloraState }
    "scene.show": { request: { id: number; rect: SceneRect; right: number; heat: boolean }; response: null }
    "scene.place": { request: { rect: SceneRect; right: number }; response: null }
    "scene.hide": { request: {}; response: null }
    /** The player's figure, standing natively in the box (FigureView, src/shell/bridge/figure.h); dragging across it turns it */
    "figure.show": { request: { rect: SceneRect }; response: null }
    "figure.place": { request: { rect: SceneRect }; response: null }
    "figure.hide": { request: {}; response: null }
    /** Newton's cannonball on the world's planet (src/shell/wiki.cpp: orbit::Flight); points in planet radii, x east, y up */
    "orbit.coast": {
        request: { altitude: number; speed: number; angle: number; mass: number; drag_area: number; seconds: number }
        response: { radius: number; scale_height: number; seconds: number; end: "ground" | "around" | "time"; bound: boolean
            periapsis: number; apoapsis?: number; orbital_speed: number; points: [number, number][] }
    }
    /** Step a mixture for `seconds` in its surroundings: what it's become, the states of what's in it, and each running reaction's rate (per second) */
    "matter.react": {
        request: MatterMixture & { surroundings: number; pressure: number; power: number; light: number; seconds: number; spark: boolean }
        response: MatterMixture & { states: Record<string, MatterState>; rates: Record<string, number> }
    }
    /** What a substance is at a temperature (K) and pressure (Pa), and where it would boil and melt at that pressure */
    "matter.state": { request: { id: string; t: number; p: number }; response: { state: MatterState; boils_at: number | null; melts_at: number | null } }
    /** terragen's body model: every body's card and history from the system's causes (src/shell/system.cpp) */
    "system.preview": { request: { star: string; starMass: number; metallicity: number; age: number; activity: number; companion: CompanionWire; bodies: BodyCausesWire[] }; response: BodyCard[] }
    /** The system a new world's draft starts from (the menu's). */
    "system.home": { request: {}; response: SystemWire }
    /** A world's own system and every body's card (the game's: its map). */
    "system.world": { request: { code: string }; response: SystemWire & { cards: BodyCard[] } }
    play: { request: { path: string }; response: null }
    /** Back while a world is on its way (mode "entering"): it stops where it is, and the menu comes back (mode "menu"). Refused once it's there. */
    "entering.cancel": { request: {}; response: null }
    /** Every Lab scenario, from the game's lab.json files (src/shell/lab.cpp). */
    /** Builds that scenario's own world and enters it (src/shell/worlds.cpp: Worlds::lab). */
    /** An event for game Lua (src/shell/ui.cpp). */
    "ui.send": { request: UiEvent; response: null }
    quit: { request: {}; response: null }
    "settings.get": { request: {}; response: Record<string, number | boolean | string> }
    "settings.set": { request: { key: string; value: number | boolean | string }; response: null }
    "settings.apply": { request: { values: Record<string, number | boolean | string> }; response: null }
    "settings.bindings.get": { request: {}; response: Record<string, string> }
    "settings.bindings.set": { request: { key: string; scancode: number; replace: boolean }; response: null }
    "settings.bindings.reset": { request: {}; response: null }
    open: { request: { url: string }; response: null }
    /** The ArcLabs account (src/shell/account.cpp); changes arrive as `account` messages. */
    "account.get": { request: {}; response: Account }
    /** Starts the device flow and opens the browser on the approval page. */
    "account.signIn": { request: {}; response: null }
    "account.cancel": { request: {}; response: null }
    /** Forgets the key on this machine. */
    "account.signOut": { request: {}; response: null }
    /** Signed out here, the key kept with its profile: it's in profiles.list for next time. */
    "account.leave": { request: {}; response: null }
    /** The accounts this machine remembers for this backend (shell/bridge/profiles.cpp). */
    "profiles.list": { request: {}; response: RememberedProfile[] }
    /** Run as that profile and sign in with its saved key: no browser. */
    "profiles.use": { request: { name: string }; response: null }
    /** Forgets that profile's key; its worlds stay. */
    "profiles.forget": { request: { name: string }; response: null }
    /**
     * A friend's world to go to once the menu is up (shell/bridge/joins.cpp): set aside from inside
     * a world before leaving it, so it's saved first; or given by the launcher (--join).
     */
    "join.later": { request: { id: string; name: string }; response: null }
    /** Taken once by the menu: the friend to join now, or null. */
    "join.pending": { request: {}; response: { id: string; name: string } | null }
    /** Another game beside this one, as that remembered profile (Play as): a window of its own. */
    "profiles.playAs": { request: { name: string }; response: null }
    /** Checks the saved key again after ArcLabs couldn't be reached. */
    "account.retry": { request: {}; response: null }
    /** The signed-in player's own profile (shell/bridge/identity.cpp). */
    "account.profile": { request: {}; response: AccountProfile }
    /** Changes it; answered with the profile as saved. Refused with the backend's reason. */
    "account.edit": { request: ProfileEdit; response: AccountProfile }
    /** Friends, presence and invites (src/shell/social.cpp); changes arrive as `social` messages. */
    "social.get": { request: {}; response: Social | null }
    /** Friends can join the world you're in (your own). */
    "social.open": { request: { open: boolean }; response: null }
    /** Ask a player to be friends, by exact ArcLabs username; accepts if they'd asked you. */
    "social.request": { request: { username: string }; response: null }
    "social.accept": { request: { id: string }; response: null }
    /** Unfriend, decline, or take back a request. */
    "social.remove": { request: { id: string }; response: null }
    /** Invite a friend into the world you're in. */
    "social.invite": { request: { id: string }; response: null }
    "social.dismiss": { request: { id: string }; response: null }
    /**
     * Join a friend's world (menu only): asks STUN and ArcLabs, then the menu
     * leaves for it (src/shell/menu.cpp → src/online/join.h). `name` is theirs, for messages.
     */
    "social.join": { request: { id: string; name: string }; response: null }
    /** Opens a screen the page decides on (src/shell/screens.cpp: SCREENS); one that needs a UI value stays shut without it. */
    "screen.open": { request: { name: ScreenName; with?: { prefix: string } }; response: null }
    /** A line said, or a command (`/…`): the server answers either in chat (client/app/shell/bridge/chat.h). */
    "chat.send": { request: { text: string }; response: null }
    /** The player's agents, from Axon's daemon (sprint 127): the palette's *. */
    "agents.list": { request: {}; response: AgentsView }
    /** An agent brought into this world: answered at once, it's `starting` in the list until it's here. `agent` is a folder or a ref. */
    "agents.embark": { request: { agent: string }; response: Record<string, never> }
    /** One sent away. */
    "agents.stop": { request: { session: string }; response: Record<string, never> }
    /** Who's in this world now, by name: the palette's @. */
    "chat.players": { request: {}; response: string[] }
    /** Terraverse: a tool picked on the rail (src/client/hand.h). */
    "tools.pick": { request: { tool: ToolId }; response: null }
    "tools.ask": { request: Ask; response: null }
    "tools.brush": { request: { brush: BrushId; joint?: JointId }; response: null }
    "hotbar.select": { request: { slot: number }; response: null }
    "screen.close": { request: {}; response: null }
    /** Shows a body under the page (the last one stays on screen until it's ready); markers and focus at once if given. */
    "planetarium.show": { request: { body: PlanetariumBody; focus?: PlanetariumPlace & { altitude?: number }; markers?: PlanetariumMarker[]; viewport?: PlanetariumViewport }; response: null }
    /** Where the page leaves room for the planet (page pixels); null: the whole window. */
    "planetarium.viewport": { request: PlanetariumViewport; response: null }
    "planetarium.hide": { request: {}; response: null }
    /** Puts the camera over a place, at an altitude (blocks over the sea) if given. */
    /** Over a place on the body, or to another body of its system (by id). */
    /** Eases the camera to a body (by id), over a place on it, at an altitude (blocks) or so many of its radii up, over `seconds`. */
    "planetarium.fly": { request: PlanetariumFlight; response: null }
    /** What the page covers round the window (page pixels): the planet is framed in the rest. */
    /** What's over the land: an image (RGBA, base64; the preview's layout: row 0 north, column 0 at −180°), the body the camera's round cut open, or nothing. */
    "planetarium.layer": { request: PlanetariumLayer; response: null }
    /** The host's clock (the menu's): stopped or running, and the date (0..1 through the year). */
    "planetarium.time": { request: { running?: boolean; date?: number }; response: null }
    /** Whether the atlas's seams are drawn. */
    "planetarium.seams": { request: { shown: boolean }; response: null }
    /** Whether the bodies' orbits are drawn, for a page that wants the view clear. */
    "planetarium.orbits": { request: { shown: boolean }; response: null }
    /** A menu's composed view (src/planetarium/shot.h), eased to over `seconds` from wherever it's framed; the mouse doesn't move it. null: the page's own view. */
    "planetarium.scene": { request: { shot: PlanetariumShot | null; seconds: number }; response: null }
    "planetarium.frame": { request: { left?: number; right?: number; top?: number; bottom?: number }; response: null }
    "planetarium.focus": { request: (PlanetariumPlace & { altitude?: number }) | { body: string }; response: null }
    "planetarium.markers": { request: { markers: PlanetariumMarker[] }; response: null }
    "game.leave": { request: {}; response: null }
    "game.quit": { request: {}; response: null }
	"creative.list": { request: {}; response: CreativeItem[] }
    /** No `to.index`: the first slot in the list that fits. */
    "inventory.move": { request: { from: SlotRef; to: { list: string; index?: number; at?: NodePos }; count: number }; response: null }
    /** Craft from the grid into craftresult; `collect` moves the result straight into main. */
    "inventory.craft": { request: { count: number; collect: boolean }; response: null }
    "inventory.drop": { request: { from: SlotRef; count: number }; response: null }
} & LabIntents & FloragenIntents & FaunagenIntents & EffectsIntents & SoundIntents & MaterialsIntents & HerbgenIntents

export type IntentKind = keyof Intents

/** Failure codes from bridge.cpp. */
export const FailureCode = {
    Malformed: 1,
    UnknownIntent: 2,
    Refused: 3, // a "no" with a reason (an err::Error's JSON, its code in the catalogues: src/errors): show it to the player
    EngineError: 4, // an uncoded failure, a bug: its JSON is UNKNOWN (TERRA-ERROR-001)
} as const

/** Injected by the engine's renderer process (CefMessageRouter). */
export type TerraQuery = (query: {
    request: string
    onSuccess: (response: string) => void
    onFailure: (code: number, message: string) => void
}) => number

declare global {
    interface Window {
        terraQuery?: TerraQuery
        __terra?: { receive: (message: EngineMessage) => void }
    }
}
