// A mod's server half: server/main.ts and everything it imports.
export {}

declare global {
    // ── content ─────────────────────────────────────────────────────────────

    /** A file in the mod's assets/textures/, or a picture art.texture drew. */
    type Texture = TextureName | ArtTexture

    interface BlockDef {
        /** What it's made of: its weight, strength, grip and whether light passes come from it. Every block digs like stone for now. */
        matter: string
        /** 0–1: how much of the block is matter. Default 1. */
        share?: number
        /** What players see it called. Default: from its name, "kilns:granite_brick" → "Granite brick". */
        description?: string
        /** One texture on every face, or the top and bottom apart from the sides. */
        texture: Texture | { top?: Texture; bottom?: Texture; sides: Texture }
        /** A charge: it goes off with this energy when a detonator sets it off, or a blast reaches it. Placed like any block. */
        charge?: { joules: number }
    }

    interface BlockType {
        readonly name: BlockName
    }

    interface Blocks {
        /** Declare a block. Load only. Throws NAME_TAKEN, NAME_NOT_YOURS, ASSET_MISSING, CONTENT_SEALED. */
        create(name: OwnName, def: BlockDef): BlockType
    }

    interface ItemDef {
        /** What players see it called. Default: from its name. */
        description?: string
        /** What it is, solid: its icon is drawn from it unless you give one. Give a shape, an icon or both. */
        shape?: Shape
        /** Shown in the inventory. In the hand, the shape if it has one, else this extruded into a thick sprite: clear pixels are its outline. Default: art.icon(shape). */
        icon?: Texture
        /** A tool: held one at a time, and listed with the tools. Default false, or true with a form. */
        tool?: boolean
        /** The hand tool it is, whatever it's made of: an axe fells trees and cuts logs, a saw cuts logs, a shovel digs loose ground. What it does is the form's; its material, from its shape, is what it's made of. */
        form?: ToolForm
        /** A gun: the dig button fires it, R loads it from the rounds carried. A tool. */
        gun?: GunDef
        /** A grenade: the dig button throws it, and it goes off after its fuse. */
        grenade?: GrenadeDef
        /** A detonator: the dig button sets off every charge its holder placed within `range` m. A tool. */
        detonator?: { range: number }
    }

    /** A shot: a mass at a speed, slowed by the air and pulled down. What's left of its energy when it hits is the harm it does. */
    interface ShotDef {
        /** m/s as it leaves. */
        speed: number
        grams: number
        /** Its diameter: what the air pushes on. */
        mm: number
    }

    interface GunDef extends ShotDef {
        /** The item it's loaded with: a round each shot. */
        round: BlockName
        /** Shots a second, at most. */
        rate: number
        /** Fires for as long as the button's held. Default false: once a press. */
        auto?: boolean
        /** Shots each round fires: a shotgun's pellets. Default 1. */
        pellets?: number
        /** Degrees each strays at most from where it's aimed. Default 0. */
        spread?: number
        /** Rounds it holds. */
        magazine: number
        /** Seconds to load it. */
        reload: number
    }

    interface GrenadeDef {
        /** Seconds from its throw till it goes off. */
        fuse: number
        /** The energy it releases: 4.2 MJ is a kilogram of TNT. */
        joules: number
        /** m/s it's thrown at. */
        throw: number
        /** Its casing flying apart: how many pieces (default 0), and each one. */
        fragments?: number
        fragment: ShotDef
    }

    /** The hand tools there are. A pickaxe and the swords swing, and do no more yet. */
    type ToolForm = "axe" | "saw" | "pickaxe" | "shovel" | "longsword" | "shortsword"

    interface ItemType {
        readonly name: BlockName
    }

    interface Items {
        /** Declare a hand-sized thing. Load only. It does nothing yet but exist, show and stack. Throws NAME_TAKEN, NAME_NOT_YOURS, ASSET_MISSING, CONTENT_SEALED. */
        create(name: OwnName, def: ItemDef): ItemType
    }

    interface PartDef {
        /** What players see it called. Default: from its name. */
        description?: string
        /** What it is, solid: x is ahead, y up, z to its right. At most 64 sixteenths a side. Its cells are what's drawn and bumped into. */
        shape: Shape
        icon?: Texture
        /** kg. What its cells are made of shares it out, so where it's heavy follows from its materials. */
        mass: number
        /** It turns the machine's driven wheels. */
        engine?: {
            kW: number
            rpm: number
            /** km/h each gear reaches at `rpm`, the lowest first. Default: four, to suit the machine's weight. */
            gears?: number[]
            /** How much faster than the ground a driven wheel may turn before the engine eases off: 0.1 is a tenth. Default 0.1; 1 and over spins them. */
            slip?: number
        }
        /** Its driver sits here (the seat's top), facing +x. */
        seat?: ShapeVec
        /** Its machine's engines turn it instead of the wheels, pulling the machine ahead: harder the wider it is and the denser the air, less the faster it goes. */
        propeller?: true
        /** A jet: it pushes the machine ahead by itself, along its front, kN at full throttle in sea level's air; about as hard at any pace, less in thinner air, none in none. It spools up and down over a few seconds. Not with `propeller`. */
        jet?: { kN: number }
    }

    const partBrand: unique symbol
    /** What content.parts.create returns: only that is a part. */
    interface PartType extends ItemType {
        readonly [partBrand]?: never
    }

    interface Parts {
        /** Declare a thing made whole and joined into machines: a wheel, an engine, a frame. Load only. Throws PART_INVALID and what items.create does. */
        create(name: OwnName, def: PartDef): PartType
    }

    interface MachineJoint<Id extends string> {
        from: Id
        to: Id
        /** "free" turns (a trailer's wheel); "steered" and "driven" are wheels; "sprung" is a hub on its spring, a wheel turning on it; "control" is a hinge its pilot moves (an aileron, an elevator, a rudder). */
        joint: "fixed" | "free" | "hinge" | "steered" | "driven" | "steered-driven" | "sprung" | "control"
        /** Where. Default: the origin of `to`'s shape. */
        at?: ShapeVec
        /** What it turns about. Default "z", a wheel's axle. */
        axis?: "x" | "y" | "z"
        /** A sprung joint's. Default medium, medium. */
        spring?: { travel?: "short" | "medium" | "long"; firmness?: "soft" | "medium" | "firm" }
        /** A control joint's, and only its: what moves it, and how far at full stick (at most 60°). Its back edge goes down that far, or a fin's to the right,
         *  with the stick pushed (pitch), to the right (roll) or the right pedal (yaw); negative, up or to the left. */
        control?: { by: "pitch" | "roll" | "yaw"; degrees: number }
    }

    interface MachineDef<Id extends string> {
        description?: string
        icon?: Texture
        /** Its parts by a name of your own, each with its shape's origin `at` whole sixteenths. The first is its root. */
        parts: Record<Id, { part: PartType; at?: ShapeVec }>
        joints?: readonly MachineJoint<NoInfer<Id>>[]
    }

    interface Machines {
        /** Declare a machine made of parts: in the creative menu, placed whole. It faces +x. Load only. Throws MACHINE_INVALID and what items.create does. */
        create<Id extends string>(name: OwnName, def: MachineDef<Id>): ItemType
    }

    /**
     * A plant species: a lineage as the floragen lab writes one (its ★ Add to game). The world's generator grows it
     * wherever its climate suits it, its kin beside it; what isn't whole is refused when the world starts, saying why.
     */
    interface PlantDef {
        /** What it grows as: "tree", "shrub", "herb", "grass", "palm", "fern"… (the lab's kinds). */
        kind: string
        name: string
        /** Species of one family (a tree and its siblings) live in the same places in a world, so they grow together. */
        family?: string
        seed: number
        /** By gene id; a gene left out is its usual. */
        genes: Record<string, number>
        cover: { on: boolean; tufted: number; flowers: number }
        /** 0–1: how much cold, drought and shade it stands; sodden 0–2, how wet its ground may be. */
        cold: number
        dry: number
        shade: number
        sodden: number
        stores: boolean
        evergreen: boolean
        wetFeet: boolean
        colours: { bark: string; leaf: string; vein: string; bloom: string; autumn: string; fruit: string }
    }

    interface PlantType {
        readonly name: OwnName
    }

    interface Plants {
        /** Declare a plant species the world grows. Load only. Throws NAME_TAKEN, NAME_NOT_YOURS, CONTENT_SEALED. */
        create(name: OwnName, def: PlantDef): PlantType
    }

    /**
     * A creature species (sprint 177): the faunagen lab's specimen, as it writes one. An egg of each is the game's
     * (`<name>_egg`), and hatches one, a little different each time; what isn't whole is refused when the world
     * starts, saying why.
     */
    interface CreatureDef {
        /** Its body plan: "quadruped", "bird" or "biped" (two legs, upright, with arms). */
        plan: string
        /** The lab's preset it was started from ("deer", "crow"…). */
        preset: string
        /** By gene id: every one of its plan's, inside its range. */
        genes: Record<string, number>
        /** "#rrggbb" each. */
        coat: { back: string; belly: string; legs: string; face: string; feet: string }
        /** Which individual of its genes it is (0: them exactly). */
        individual: number
        /** How it meets a player: "calm", "shy" (runs when hurt; the default), "defensive" (turns on what hurts it)
         * or "hostile" (goes after one it sees, and strikes within reach). */
        temper?: "calm" | "shy" | "defensive" | "hostile"
        /** Where it's found wild, about players: in the light where the land is one of `biomes` (the world's:
         * "forest", "desert"…), or with `dark`, anywhere dark (night, caves); `group` is how many come together, [least, most] (the engine refuses any other).
         * Left out, it comes only from its egg. */
        lives?: { biomes?: string[]; dark?: boolean; group?: number[] }
    }

    interface CreatureType {
        readonly name: string
    }

    interface Creatures {
        /** Declare a creature species. Load only. Throws NAME_TAKEN, NAME_NOT_YOURS, CONTENT_SEALED. */
        create(name: OwnName, def: CreatureDef): CreatureType
    }

    interface ContentApi {
        readonly blocks: Blocks
        readonly items: Items
        readonly parts: Parts
        readonly machines: Machines
        readonly plants: Plants
        readonly creatures: Creatures
    }

    /** What things are. Declared while mods load, sealed after. */
    const content: ContentApi

    // ── art ─────────────────────────────────────────────────────────────────

    /** #rgb, #rrggbb or #rrggbbaa; or, inside a texture with a palette, one of its letters. */
    type ArtColor = `#${string}` | string

    /**
     * One pass of paint, over what's already there. Noise and grain wrap at the edges, so
     * a block's faces tile; every seed gives the same picture on every machine.
     */
    type ArtLayer =
        /** Every pixel this colour. */
        | { fill: ArtColor }
        /** Blotches (stone, dirt): colours darkest first, a blob every `scale` pixels (default 4). */
        | { noise: readonly ArtColor[]; scale?: number; seed?: number }
        /** Streaks (wood): along "y" runs them top to bottom (default), "x" side to side. */
        | { grain: readonly ArtColor[]; along?: "x" | "y"; seed?: number }
        /** Single pixels scattered: `density` 0–1 of them (default 0.1). */
        | { speck: ArtColor; density?: number; seed?: number }
        /** A grid in the palette's letters, one string per row; "." and " " leave what's under. */
        | { rows: readonly string[] }
        /** A frame round the edge, `width` pixels (default 1). */
        | { border: ArtColor; width?: number }
        /** The light, top-left: edges facing it lightened, edges facing away darkened, by 0–1. Shapes as well as squares. */
        | { bevel: number }
        /** A line round whatever's drawn, on the clear pixels beside it: an item's silhouette. */
        | { outline: ArtColor }

    interface ArtTextureDef {
        /** 16 (default) or 32 pixels square. */
        size?: 16 | 32
        /** One character to a colour. "." and " " are always clear. */
        palette?: Record<string, ArtColor>
        /** Painted in order. */
        layers?: readonly ArtLayer[]
        /** A last layer of rows, on top: `{ palette, rows }` alone is a whole picture. */
        rows?: readonly string[]
    }

    /** A picture art drew, for a block's texture or an item's icon. */
    interface ArtTexture {
        readonly size: number
    }

    /** A substance as it looks: what shapes and faces are made of. Its weight and strength are the substance's. */
    interface ArtMaterial {
        readonly matter: string
    }

    interface ArtMaterialDef {
        /** The substance it is: "wood", "bronze", "silica". Oak and birch are both wood, and look different. */
        matter: string
        /** 1–8 colours, darkest first: every pixel drawn of it is one of these, or its shadow, darker still. */
        base: readonly ArtColor[]
        /** What shows where its edges are rubbed, in patches: bare steel under paint. Only on a shape in the world, not its icon. */
        worn?: ArtColor
        /** How its surface varies. None: a plain surface. */
        pattern?: ArtPattern
        /** 0 polished – 1 matte (default 0.8): how tight its highlight is. */
        rough?: number
        /** 0–1 (default 0): how much it shines like metal. */
        metal?: number
        /** Lights itself (fire, embers): shadows and the light don't touch it. */
        glow?: boolean
        seed?: number
    }

    /** Variation across a surface, in sixteenths of a metre. Each part optional; they add. */
    interface ArtPattern {
        /** 0–1 (default 0.5): soft, large variation. */
        blotch?: number
        /** Streaks along an axis (wood): a darker line every `scale`, `lines` of it (0–1) dark, wandering by `wobble`. */
        grain?: { along?: "x" | "y" | "z"; scale?: number; wobble?: number; lines?: number }
        /** Flat facets `size` across (knapped flint, granite), `mix` 0–1 how much they differ. */
        crystals?: { size?: number; mix?: number }
        /** Courses of bricks `w` × `h`, `mortar` between. */
        bricks?: { w?: number; h?: number; mortar?: number }
        /** 0–1: how many single dark specks. */
        speck?: number
        /** 0–1: how much a glowing material flickers. */
        flicker?: number
    }

    interface ArtIconOptions {
        /** "front" (default): straight on, as a tool lies in the hand. "iso": from above and to the side, as the inventory shows a block. */
        view?: "front" | "iso"
        /** 32 (default) or 16 pixels square. */
        size?: 16 | 32
    }

    interface ArtApi {
        /** Paint a texture from a definition. Load only. Throws ART_INVALID, saying where. */
        texture(def: ArtTextureDef): ArtTexture
        /** How a substance looks, for shapes and faces. Throws ART_INVALID, saying where. */
        material(def: ArtMaterialDef): ArtMaterial
        /** A shape as the inventory shows it: framed to fill the picture, lit from the top-left, outlined. Load only. */
        icon(shape: Shape, opts?: ArtIconOptions): ArtTexture
        /** A material on a block's face, tiling: 16 pixels (default) or 32. Load only. */
        surface(material: ArtMaterial, opts?: { size?: 16 | 32 }): ArtTexture
        /** A log's end: `count` rings (default 3) of wood, bark round the edge. Load only. */
        rings(def: { wood: ArtMaterial; bark: ArtMaterial; count?: number; size?: 16 | 32 }): ArtTexture
    }

    /** Pictures drawn from code: no image files to make. Light, camera and palette are the game's, so everything matches. `terra art render` shows them. */
    const art: ArtApi

    // ── shape ───────────────────────────────────────────────────────────────

    /** A point or size in sixteenths of a metre (the world's finest grain), in the world's axes: x right, y up, z toward you. z is 0 if left out. */
    type ShapeVec = readonly [x: number, y: number] | readonly [x: number, y: number, z: number]

    /** Degrees, counter-clockwise: about z (in the picture's plane), or [x, y, z], turned about x, then y, then z. */
    type ShapeTurn = number | readonly [x: number, y: number, z: number]

    /** A solid, every part of a material. Pure: making one changes nothing until content takes it. */
    interface Shape {
        /** This, with `other` taken away. The cut's faces are this one's material. */
        cut(other: Shape): Shape
        /** Only where this and `other` both are. */
        and(other: Shape): Shape
        /** Turned about `about` (default [8, 8, 0]): build a thing upright, then lean it as a whole. */
        turn(deg: ShapeTurn, about?: ShapeVec): Shape
        move(by: ShapeVec): Shape
    }

    interface ShapeApi {
        /** A box centred `at`, `size` [w, h, depth], its edges rounded by `bevel`. */
        box(def: { at: ShapeVec; size: ShapeVec; bevel?: number; rotate?: ShapeTurn; material: ArtMaterial }): Shape
        /** A rod from one point to another: a haft, a leg. Radius r, tapering to r2 at `to`. Its material's grain runs along it. */
        capsule(def: { from: ShapeVec; to: ShapeVec; r: number; r2?: number; material: ArtMaterial }): Shape
        /** A cylinder centred `at`, radius r, h long along `axis` (default "z"). */
        cylinder(def: { at: ShapeVec; r: number; h: number; axis?: "x" | "y" | "z"; rotate?: ShapeTurn; material: ArtMaterial }): Shape
        sphere(def: { at: ShapeVec; r: number; material: ArtMaterial }): Shape
        /** A bar bent round `at` from one angle to another (degrees: 0 right, 90 up), thinning toward both ends by `taper` 0–1, flattened in z by `depth`: a pick's head, a sickle. */
        arc(def: { at: ShapeVec; radius: number; r: number; from: number; to: number; taper?: number; depth?: number; material: ArtMaterial }): Shape
        /** An outline drawn in x, y (3 or more points, in order), `depth` thick in z, edges rounded by `bevel`: a blade, a leaf, a sign. */
        prism(def: { points: readonly (readonly [number, number])[]; depth: number; bevel?: number; z?: number; material: ArtMaterial }): Shape
        /** Every part: where they overlap, the nearer surface shows. */
        union(...shapes: Shape[]): Shape
        /** A union melted together over `k` sixteenths: a lump, a flame. */
        blend(k: number, ...shapes: Shape[]): Shape
    }

    /** Solids from a few primitives, in sixteenths of a metre. Throws SHAPE_INVALID, saying which and where. */
    const shape: ShapeApi

    // ── game ────────────────────────────────────────────────────────────────

    interface Player {
        /** "@cody": unique and permanent. */
        readonly name: AccountName
        /** False once they've left; then everything else throws PLAYER_GONE. */
        readonly connected: boolean
        /** Where they are, in blocks. Throws NOT_PLACED before they're in the world. */
        readonly position: Vec3
        /** The world they're on. Throws NOT_PLACED before they're in the world. */
        readonly world: World
        /**
         * Put them somewhere, in blocks: for spawns, arenas and admin tools. Not a way to travel. They're
         * held while the land there is made, then set down. `world`, if given, must be the one `pos` is on
         * (WRONG_WORLD). Refused, saying why, while they're in a seat or already on their way somewhere,
         * or if `pos` is on a seam.
         */
        place(pos: Vec3, world?: World): void
        /** A line in their chat, from the server. */
        tell(message: string): void
        /** Whether they hold a permission. Admins (the engine's `server` privilege) hold every one; roles don't grant any yet. */
        can(permission: PermissionName): boolean
        /** Disconnect them, with a reason they're shown. They can come back. */
        kick(reason: string): void
    }

    interface Players {
        on(event: "join" | "leave", fn: (player: Player) => void | Promise<void>): Disposer
        /** Everyone connected now. */
        list(): readonly Player[]
        /** Someone connected now, by account. */
        get(name: AccountName): Player | undefined
    }

    interface Time {
        /** Seconds of game time since the universe began. */
        readonly now: number
        /** In game time, for this run: gone if the server restarts. */
        after(d: Duration, fn: () => void | Promise<void>): Disposer
        every(d: Duration, fn: () => void | Promise<void>): Disposer
        wait(d: Duration): Promise<void>
        /**
         * Move the whole universe forward, every world together: the sky, the weather and the
         * rivers follow, and timers come due. At most 24 hours of game time at once. Resolves in
         * the first window past it. Blocks near players don't yet live through the time skipped.
         */
        skip(d: Duration): Promise<void>
    }

    type Season = "spring" | "summer" | "autumn" | "winter"
    /** dawn and dusk are when the sun crosses the horizon there, today. */
    type Moment = "dawn" | "noon" | "dusk" | "midnight"

    /** A place's time on its world, as it was when read. */
    interface CalendarReading {
        /** This world's own years and days, from 1: its year is one orbit. */
        readonly year: number
        readonly day: number
        /** 0–24, local: it's noon on one side of a world and midnight on the other. */
        readonly hour: number
        /** Here: the south's are the north's, half a year on. */
        readonly season: Season
        /** 0–1: the share of today the sun is up here. */
        readonly daylight: number
        /** Game seconds in one of this world's days; null where the sun never moves. */
        readonly dayLength: number | null
        /** Game seconds until the next moment, or hour (0–24), here; null if it won't come. Now counts as a day away. */
        until(when: Moment | number): number | null
    }

    interface Calendar {
        /** The time at a place on this world. Throws WRONG_WORLD for a place on another. */
        at(pos: Vec3): CalendarReading
    }

    /** A planet of the game. Only its name and calendar are wired so far. */
    interface World {
        /** The body's id in the system: "home", "moon". */
        readonly name: string
        readonly calendar: Calendar
        /** Where players new to this world land. Throws NOT_PLACED if it has no land to stand on. */
        readonly spawn: Vec3
        /**
         * The y one stands at on a column (blocks), as the land was made: what's been built or dug since
         * isn't counted. Over water, its surface. Throws WRONG_WORLD for a seam or another world's column.
         */
        ground(x: number, z: number): number
    }

    /** A value the palette offers while an argument's typed: a word, or a word and what it means. */
    type CommandSuggestion = string | { value: string; description?: string }

    /** What any argument may say of itself, for the palette. */
    interface CommandArgShown {
        optional?: boolean
        /** What it is, shown while it's typed: "0600 style, or a time of day by name". */
        description?: string
        /** Values to offer as it's typed. Offered, not required: `options` is what restricts. */
        suggest?: readonly CommandSuggestion[]
    }

    type CommandArg =
        | ({ type: "string"; options?: readonly string[] } & CommandArgShown)
        | ({ type: "number" | "integer"; min?: number; max?: number } & CommandArgShown)
        | ({ type: "boolean" } & CommandArgShown)
        | ({ type: "player" | "position" } & CommandArgShown)

    type CommandArgs = Record<string, CommandArg>

    /** What each argument arrives as: a "player" as a Player, a "position" as a Vec3. */
    type ParsedArg<A extends CommandArg> =
        A extends { type: "string"; options: readonly (infer O)[] } ? O :
        A extends { type: "string" } ? string :
        A extends { type: "number" | "integer" } ? number :
        A extends { type: "boolean" } ? boolean :
        A extends { type: "player" } ? Player :
        A extends { type: "position" } ? Vec3 : never

    type ParsedArgs<A extends CommandArgs> = {
        [K in keyof A]: A[K] extends { optional: true } ? ParsedArg<A[K]> | undefined : ParsedArg<A[K]>
    }

    interface CommandDef<A extends CommandArgs> {
        /** Shown in chat's /help. */
        description: string
        /** In the order they're typed. The last, if a string, takes the rest of the line. */
        args?: A
        /** Who may run it. Default: everyone. The server console may run anything. */
        permission?: PermissionName
        run(e: {
            /** undefined from the server console */
            player?: Player
            args: ParsedArgs<A>
            /** To whoever ran it, wherever they are. */
            reply(text: string): void
        }): void | Promise<void>
    }

    interface Commands {
        /** "kiln light" or ["kiln", "light"]: typed /kiln light. Throws COMMAND_TAKEN. */
        create<const A extends CommandArgs = {}>(path: string | readonly string[], def: CommandDef<A>): Disposer
    }

    interface GameApi {
        readonly players: Players
        /** What players type in chat. */
        readonly commands: Commands
        readonly time: Time
        /** A line to everyone connected. */
        announce(message: string): void
    }

    /** What's being played: its people and its clock. */
    const game: GameApi

    // ── mod ─────────────────────────────────────────────────────────────────

    /** This mod's settings, typed from its mod.config.ts (prepare writes them into settings.d.ts). */
    interface ModSettings {}

    interface ModApi {
        /** "@you/kilns" */
        readonly name: string
        /** "kilns": what everything it creates is named under. */
        readonly prefix: string
        readonly version: string
        /** The server's choices, checked against what this mod declares, every default filled in. */
        readonly settings: Readonly<ModSettings>
    }

    /** This mod: who it is, and what the server chose for it. In each mod's code, its own. */
    const mod: ModApi
}
