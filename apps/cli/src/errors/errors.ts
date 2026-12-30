import { parseStack, type AxonErrorLike } from "@arcforge/err"

/**
 * Every failure terra can name. One flat map, one entry per failure: a code is a stable
 * identity a player, a modder or a support thread can refer to, so codes are never reused
 * or renamed once shipped. A new failure gets an entry here before its call site exists.
 *
 * `title` is the headline; `description` is a sentence or two for someone who has never
 * read this code. `expected` marks a failure the user caused and can fix: it renders
 * without our stack, because the title already says what to do.
 *
 * Mods see the runtime's codes (NAME_TAKEN, PLAYER_GONE…) as `error.code`, and the docs
 * name them, so those keys are part of the mod API.
 */
const MAP = {
    // ── using terra ────────────────────────────────────────────────────────
    USAGE: {
        title: "That's not how this command is used",
        description: "An argument is missing or isn't one the command takes. `terra help` lists every command.",
        source: "cli", severity: "fatal", expected: true,
    },
    COMMAND_UNKNOWN: {
        title: "No such command",
        description: "terra doesn't have that command. `terra help` lists every command.",
        source: "cli", severity: "fatal", expected: true,
    },
    NOTHING_RUNNING_THERE: {
        title: "Nothing is running there",
        description: "No world on this machine takes players at that address: open one in the game while signed in, or start one with `terra serve`.",
        source: "cli", severity: "fatal", expected: true,
    },
    NOT_WIRED: {
        title: "Not built yet",
        description: "This is designed but not implemented yet.",
        source: "cli", severity: "fatal", expected: true,
    },
    UNEXPECTED: {
        title: "Something went wrong inside terra",
        description: "A failure terra has no name for: this is a bug in terra, not in your server or mods.",
        source: "cli", severity: "fatal",
    },

    // ── server folders ─────────────────────────────────────────────────────
    PROJECT_NOT_FOUND: {
        title: "Not in a project",
        description: "A project is a folder with a package.json and its kind's config: server.config.ts for a server, mod.config.ts for a mod. Run this inside one, or name one.",
        source: "manifest", severity: "fatal", expected: true,
    },
    PROJECT_EXISTS: {
        title: "That folder isn't empty",
        description: "A new project is made in a new or empty folder: init never writes over files.",
        source: "manifest", severity: "fatal", expected: true,
    },
    PROJECT_WRONG_KIND: {
        title: "Not that kind of project",
        description: "This command works on one kind of project, and the nearest one is another.",
        source: "manifest", severity: "fatal", expected: true,
    },
    PACKAGE_MISSING: {
        title: "package.json is missing",
        description: "Every server and every mod has a package.json: its name, its version and what it builds on.",
        source: "manifest", severity: "fatal", expected: true,
    },
    PACKAGE_INVALID: {
        title: "package.json can't be read",
        description: "It needs to be JSON with a name, a version and its dependencies.",
        source: "manifest", severity: "fatal", expected: true,
    },
    CONFIG_INVALID: {
        title: "A config file can't be read",
        description: "mod.config.ts must `export default defineMod({ … })`, and server.config.ts `defineServer({ … })`.",
        source: "manifest", severity: "fatal", expected: true,
    },
    SETTING_INVALID: {
        title: "A setting's value isn't one it takes",
        description: "Each setting a mod declares says what it takes: a number in its range, true or false, one of its options, or text that fits its pattern.",
        source: "manifest", severity: "fatal", expected: true,
    },
    SETTING_UNKNOWN: {
        title: "No such setting",
        description: "A server can only choose the settings its mods declare in their mod.config.ts.",
        source: "manifest", severity: "fatal", expected: true,
    },
    NOT_INSTALLED: {
        title: "A dependency isn't installed",
        description: "It's in package.json but not in node_modules.",
        source: "manifest", severity: "fatal", expected: true,
    },
    INSTALL_FAILED: {
        title: "Installing failed",
        description: "bun install didn't finish. What it said is below.",
        source: "manifest", severity: "fatal", expected: true,
    },
    MOD_NAME_INVALID: {
        title: "A mod's name can't be a prefix",
        description: "A mod is @scope/lower-case: the part after the slash names everything it creates.",
        source: "manifest", severity: "fatal", expected: true,
    },
    PREFIX_TAKEN: {
        title: "Two mods share a prefix",
        description: "Each would name the other's blocks. Only one of them can run on a server.",
        source: "manifest", severity: "fatal", expected: true,
    },
    MOD_MISSING: {
        title: "A mod builds on one this server doesn't run",
        description: "Every mod that runs is in the server's package.json, including the ones other mods build on.",
        source: "manifest", severity: "fatal", expected: true,
    },
    MOD_CYCLE: {
        title: "Mods build on each other in a circle",
        description: "A mod loads after the mods it builds on, so a circle can't load at all.",
        source: "manifest", severity: "fatal", expected: true,
    },
    MOD_UNDECLARED: {
        title: "A mod imports one it doesn't depend on",
        description: "Add it to the importing mod's package.json dependencies, so it loads first.",
        source: "manifest", severity: "fatal", expected: true,
    },
    MOD_SUBPATH: {
        title: "A mod is imported by its name",
        description: "Import what a mod exports from its name alone, not a file inside it.",
        source: "manifest", severity: "fatal", expected: true,
    },
    BUILD_FAILED: {
        title: "A mod didn't build",
        description: "Its server half couldn't be bundled. What the bundler said is below.",
        source: "manifest", severity: "fatal", expected: true,
    },
    MANIFEST_MISSING: {
        title: "This server isn't prepared",
        description: ".terra/manifest.json is missing. `terra prepare` makes it.",
        source: "manifest", severity: "fatal", expected: true,
    },
    MANIFEST_INVALID: {
        title: ".terra/manifest.json can't be read",
        description: "It was made by a different terra, or edited. `terra prepare` makes it again.",
        source: "manifest", severity: "fatal", expected: true,
    },
    ENGINE_MISSING: {
        title: "No engine beside terra",
        description: "terra runs the engine installed beside it. Run it from the built or installed game.",
        source: "cli", severity: "fatal", expected: true,
    },
    ASSETS_NOT_BAKED: {
        title: "The server's blocks and items couldn't be baked",
        description: "terra prepare has the engine draw every block's and item's pictures once, so the game only reads them. A texture it couldn't make, or a mod that failed to load, is named in the engine's log.",
        source: "cli", severity: "fatal", expected: true,
    },

    // ── the sidecar ────────────────────────────────────────────────────────
    PROTOCOL: {
        title: "The engine and the sidecar disagree",
        description: "A frame on the wire wasn't what the protocol says. The engine and terra may be from different builds.",
        source: "runtime", severity: "fatal",
    },
    ENGINE_GONE: {
        title: "The engine went away",
        description: "Its end of the socket closed without telling the mods to stop: it crashed or was killed.",
        source: "runtime", severity: "fatal", expected: true,
    },
    MOD_LOAD_FAILED: {
        title: "A mod failed to load",
        description: "Its server half threw while loading, so the universe can't start. Its error is in the server's log.",
        source: "runtime", severity: "fatal", expected: true,
    },

    // ── the mod API: what a mod's code can catch ───────────────────────────
    NOT_RUNNING: {
        title: "The universe isn't running yet",
        description: "Mods are loading: there's no world to read and nobody to talk to until they all have.",
        source: "runtime", severity: "fatal", expected: true,
    },
    CONTENT_SEALED: {
        title: "Content is sealed",
        description: "Blocks are declared while mods load. Once every mod has loaded, nothing new can be declared.",
        source: "runtime", severity: "fatal", expected: true,
    },
    NAME_INVALID: {
        title: "Not a name",
        description: "A name is prefix:lower_case.",
        source: "runtime", severity: "fatal", expected: true,
    },
    NAME_NOT_YOURS: {
        title: "Not your name",
        description: "A mod only creates things under its own prefix.",
        source: "runtime", severity: "fatal", expected: true,
    },
    COMMAND_TAKEN: {
        title: "That command is taken",
        description: "Another mod, or this one, already has a command at that path.",
        source: "runtime", severity: "fatal", expected: true,
    },
    NAME_TAKEN: {
        title: "Already declared",
        description: "Something with that name already exists.",
        source: "runtime", severity: "fatal", expected: true,
    },
    MATTER_UNKNOWN: {
        title: "Made of what?",
        description: "Every block says what it's made of: a substance or a mixture.",
        source: "runtime", severity: "fatal", expected: true,
    },
    ART_NOT_BAKED: {
        title: "A mod's art isn't baked",
        description: "Art is drawn once, when the server is prepared, and a boot only looks it up. Prepare the server again.",
        source: "runtime", severity: "fatal", expected: true,
    },
    ASSET_MISSING: {
        title: "An asset is missing",
        description: "A texture is a file in the mod's assets/textures/.",
        source: "runtime", severity: "fatal", expected: true,
    },
    THING_UNKNOWN: {
        title: "There's no such thing",
        description: "A scene places things by the name a mod declared them under (content.things.create), and that mod must be one the server runs.",
        source: "runtime", severity: "fatal", expected: true,
    },
    SCENE_UNKNOWN: {
        title: "There's no such scene",
        description: "A world places a scene by the name a mod declared it under (content.scenes.create), and that mod must be one the server runs.",
        source: "runtime", severity: "fatal", expected: true,
    },
    STYLE_UNKNOWN: {
        title: "There's no such style",
        description: "A building takes a style by the name a mod declared it under (content.styles.create), and that mod must be one the server runs.",
        source: "runtime", severity: "fatal", expected: true,
    },
    PREFAB_UNKNOWN: {
        title: "There's no such prefab",
        description: "A scene places a prefab by the name a mod declared it under (content.prefabs.create), and that mod must be one the server runs.",
        source: "runtime", severity: "fatal", expected: true,
    },
    DISPLAY_FAILED: {
        title: "Couldn't start a display to draw on",
        description: "terra view --render draws on a display of its own, never your desktop's: a headless sway (drawn by your GPU) where sway is installed, else Xvfb (xvfb-run). Install one of them.",
        source: "cli", severity: "fatal", expected: true,
    },
    RENDER_FAILED: {
        title: "The game didn't draw the scene's views",
        description: "terra view --render runs the game on a display of its own to take each view. Its log is kept beside the pictures.",
        source: "cli", severity: "fatal",
    },
    FILM_UNKNOWN: {
        title: "There's no such film",
        description: "A film is played and shot by the name a mod declared it under (content.films.create), and that mod must be one the server runs.",
        source: "runtime", severity: "fatal", expected: true,
    },
    FILM_INVALID: {
        title: "That film can't be shot",
        description: "A film is a set, its shots, and how they're cut. The detail names what's wrong, and in which shot.",
        source: "runtime", severity: "fatal", expected: true,
    },
    FILM_FAILED: {
        title: "The game didn't finish the film",
        description: "terra film runs the game on a display of its own and takes each frame. Its log is kept beside what it made.",
        source: "cli", severity: "fatal",
    },
    SCENE_INVALID: {
        title: "That scene can't be laid",
        description: "A scene is checked before it's built: nothing floats, everything can be walked to, nothing is put into a wall. The detail names each problem and its place.",
        source: "runtime", severity: "fatal", expected: true,
    },
    ART_INVALID: {
        title: "That art can't be drawn",
        description: "A texture is a square grid (16 or 32), each row as long as it's tall, every letter in its palette, and colours written #rgb, #rrggbb or #rrggbbaa. A material is a substance and a ramp of colours, darkest first. The detail says where.",
        source: "runtime", severity: "fatal", expected: true,
    },
    SHAPE_INVALID: {
        title: "That shape can't be made",
        description: "A shape is built from shape's primitives, each with a size above zero and a material from art.material, in sixteenths of a metre. The detail says which and where.",
        source: "runtime", severity: "fatal", expected: true,
    },
    PART_INVALID: {
        title: "That part can't be made",
        description: "A part is built from part's primitives, each with a size above zero and a material from art.material, in sixteenths of a metre. The detail says which and where.",
        source: "runtime", severity: "fatal", expected: true,
    },
    MACHINE_INVALID: {
        title: "That machine can't be made",
        description: "A machine is built from machine's primitives, each with a size above zero and a material from art.material, in sixteenths of a metre. The detail says which and where.",
        source: "runtime", severity: "fatal", expected: true,
    },
    TYPES_FAILED: {
        title: "The mod doesn't typecheck",
        description: "TypeScript found mistakes in the mod's code: each is listed with its file and line. The types are the mod API's: .terra/types/server.d.ts says what each verb takes.",
        source: "runtime", severity: "fatal", expected: true,
    },
    BLOCK_UNKNOWN: {
        title: "No such block in the game",
        description: "--with names the game's own blocks (stone, dirt, oak_log…), as assets/world/blocks.json declares them. The detail lists them.",
        source: "runtime", severity: "fatal", expected: true,
    },
    ARGUMENT_INVALID: {
        title: "An argument isn't what this takes",
        description: "A value passed to the API has the wrong shape or is out of range.",
        source: "runtime", severity: "fatal", expected: true,
    },
    PLAYER_GONE: {
        title: "That player has left",
        description: "A Player outlives their connection. Check `player.connected` after an await.",
        source: "runtime", severity: "fatal", expected: true,
    },
    NOT_PLACED: {
        title: "Not anywhere yet",
        description: "A player who has just joined has no body in the world until they're placed, and a position on a seam between the planet's tiles is on no world. Try again in a moment.",
        source: "runtime", severity: "fatal", expected: true,
    },
    WORLD_UNKNOWN: {
        title: "No such world",
        description: "The server has no world by that name. `game.worlds.list()` says which it has: each a body of its star system.",
        source: "runtime", severity: "fatal", expected: true,
    },
    NOT_MADE: {
        title: "The land there isn't made yet",
        description: "Nobody has been there, so it hasn't been generated. `await world.load(area)` has it made first.",
        source: "runtime", severity: "fatal", expected: true,
    },
    AREA_TOO_LARGE: {
        title: "That area is too large",
        description: "A call reads or writes at most 64³ blocks at once. Split it into smaller areas.",
        source: "runtime", severity: "fatal", expected: true,
    },
    BLOCK_UNDECLARED: {
        title: "No such block",
        description: "Nothing declares a block by that name. Blocks are named prefix:name, like \"kilns:brick\", or \"air\".",
        source: "runtime", severity: "fatal", expected: true,
    },
    ITEM_UNDECLARED: {
        title: "No such item",
        description: "Nothing declares an item by that name. Items are named prefix:name, like \"kilns:tongs\".",
        source: "runtime", severity: "fatal", expected: true,
    },
    BODY_GONE: {
        title: "That body is gone",
        description: "It died or was removed. A Body outlives its creature: check `body.alive`, or handle its `died` event.",
        source: "runtime", severity: "fatal", expected: true,
    },
    SUBSTANCE_UNKNOWN: {
        title: "No such substance",
        description: "The matter's table has no substance by that id (content.substances lists them).",
        source: "runtime", severity: "fatal", expected: true,
    },
    SPECIES_UNKNOWN: {
        title: "No such creature",
        description: "No mod declares a creature by that name (content.creatures.create).",
        source: "runtime", severity: "fatal", expected: true,
    },
    NOT_PAUSED: {
        title: "The game isn't paused",
        description: "`game.time.step` runs ticks one at a time only while the game is paused: `game.time.pause()` first.",
        source: "runtime", severity: "fatal", expected: true,
    },
    STORE_UNWRITABLE: {
        title: "What the mod keeps can't be saved",
        description: "The world's mods/ folder couldn't be written: the disk may be full, or the folder not ours to write.",
        source: "runtime", severity: "fatal",
    },
    STORE_UNREADABLE: {
        title: "What the mod kept can't be read",
        description: "Its file in the world's mods/ folder isn't JSON any more. It was changed by hand, or a write was cut short.",
        source: "runtime", severity: "fatal",
    },
    NOT_DATA: {
        title: "Only data can be kept",
        description: "The store and schedules keep plain data: numbers, strings, booleans, null, arrays and objects of them. Not functions, classes, undefined or a value that refers to itself.",
        source: "runtime", severity: "fatal", expected: true,
    },
    WRONG_WORLD: {
        title: "That's on another world",
        description: "A world's calendar, its ground and a place on it are that world's. Use the world the position is on (`player.world`), or a column of this one.",
        source: "runtime", severity: "fatal", expected: true,
    },
    // ── your account and the registry ──────────────────────────────────────
    SIGNED_OUT: {
        title: "You're not signed in",
        description: "Publishing needs your ArcLabs account: run `terra login`.",
        source: "cloud", severity: "fatal", expected: true,
    },
    LOGIN_EXPIRED: {
        title: "The sign-in code expired",
        description: "A code lasts a few minutes. Run `terra login` again and approve it in the browser before it runs out.",
        source: "cloud", severity: "fatal", expected: true,
    },
    ACCOUNT_REFUSED: {
        title: "Your sign-in was refused",
        description: "The key terra holds is no longer accepted: it was revoked or it expired. Run `terra login` again.",
        source: "cloud", severity: "fatal", expected: true,
    },
    REGISTRY_UNREACHABLE: {
        title: "Can't reach the registry",
        description: "The request didn't get an answer. Check the connection; ARCLABS_URL says which server terra talks to.",
        source: "cloud", severity: "fatal", expected: true,
    },
    REGISTRY_REFUSED: {
        title: "The registry refused it",
        description: "The registry checked the request and said no. Its reason is below.",
        source: "cloud", severity: "fatal", expected: true,
    },
    MOD_NOT_PUBLISHED: {
        title: "No such mod on the registry",
        description: "Nothing is published under that name, or the version asked for doesn't exist. Names are @scope/name.",
        source: "cloud", severity: "fatal", expected: true,
    },
    MOD_TOO_NEW: {
        title: "That mod needs a newer terra",
        description: "It was built against a newer mod API than this terra has. Update Terraverse, or install an older version of the mod.",
        source: "cloud", severity: "fatal", expected: true,
    },
    PUBLISH_INVALID: {
        title: "This can't be published as it is",
        description: "Something about the project stops it going to the registry. The detail says what to change.",
        source: "manifest", severity: "fatal", expected: true,
    },
} as const satisfies Record<string, Entry>

type Entry = Pick<AxonErrorLike, "title" | "description" | "source" | "severity"> & { expected?: true }

export type ErrorCode = keyof typeof MAP

export type ErrOpts = {
    /** The specific detail behind the generic title: which mod, which file, which name. */
    detail?: string
    context?: Record<string, unknown>
    cause?: unknown
}

/** A failure with a code from the map. Renders through arcline's errorReport as it is. */
export class TerraError extends Error implements AxonErrorLike {
    readonly code: ErrorCode
    readonly title: string
    readonly description: string
    readonly source: AxonErrorLike["source"]
    readonly severity: AxonErrorLike["severity"]
    readonly expected: boolean
    readonly context: Record<string, unknown> | undefined
    readonly frames: AxonErrorLike["frames"]

    constructor(code: ErrorCode, opts: ErrOpts = {}) {
        const entry: Entry = MAP[code]
        super(opts.detail ?? entry.title, { cause: opts.cause })
        this.name = code
        this.code = code
        this.title = entry.title
        this.description = entry.description
        this.source = entry.source
        this.severity = entry.severity
        this.expected = entry.expected === true
        this.context = opts.context
        // wrapping a thrown error, where it was thrown is what matters, not where it was wrapped
        const stack = opts.cause instanceof Error ? opts.cause.stack : this.stack
        this.frames = stack ? parseStack(stack) : []
    }
}

/** Throw this: `throw err("PREFIX_TAKEN", { detail: "…" })`. */
export function err(code: ErrorCode, opts?: ErrOpts): TerraError {
    return new TerraError(code, opts)
}

/** Anything thrown, as a TerraError: one of ours as it is, anything else as UNEXPECTED. */
/** Whether a code names a failure: the engine refuses a mod's call by one (a reply [false, [code, detail]]). */
export function isErrorCode(code: unknown): code is ErrorCode {
    return typeof code === "string" && Object.hasOwn(MAP, code)
}

export function errOf(thrown: unknown): TerraError {
    if (thrown instanceof TerraError) return thrown
    const detail = thrown instanceof Error ? thrown.message : String(thrown)
    return err("UNEXPECTED", { detail: detail, cause: thrown })
}
