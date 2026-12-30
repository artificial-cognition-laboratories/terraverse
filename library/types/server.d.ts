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
        /** One texture on every face, or the top and bottom apart from the sides. A block two tall (`height: 2`) has
         * one for each half: { lower, upper }, each either of those. Needed unless it's made from a `shape`. */
        texture?: BlockTexture | { lower: BlockTexture; upper: BlockTexture }
        /** What it is, solid, within its metre cube (each part 0–16 every way, in sixteenths): a workbench, a chair, a
         * lantern. It's drawn as its shape at the world's grain, facing whoever placed it (its front is +z, toward you),
         * selected and bumped into by the box round what's filled, and its icon is drawn from it. Instead of `texture`
         * and `box`; not with `grain`, `swings` or `height`. */
        shape?: Shape
        /** A station: used (right-clicked), it opens for whoever used it. "crafting": a bench, the whole 3 × 3
         * crafting grid (the inventory has a 2 × 2). "kiln" or "furnace": an oven, a slot for what's fired, one for
         * its fuel and one for what it makes (content.recipes.fire). Default none. */
        station?: "crafting" | "kiln" | "furnace"
        /** What it is among others: "planks", "log". A recipe takes any thing with a tag as "tag:planks". */
        tags?: readonly string[]
        /** A charge: it goes off when a detonator sets it off, or a blast reaches it. Placed like any block; one whose fragments
         * fly in a `cone` faces away from whoever placed it. */
        charge?: BurstDef & { joules: number }
        /** 0–14: how bright it shines, lighting what's round it (14 is the sun's). Default 0. */
        light?: number
        /** Its shape when it isn't a whole cube, in sixteenths from its corner: one box, a list of them, or how it
         * stands on a floor, against a wall (the wall at x = 0) and hung from a ceiling (default: the floor's upside
         * down), each placed by what it was put against. Each face shows the part of its texture the box covers. */
        box?: BlockBox | BlockBox[] | { floor: BlockBox; wall: BlockBox; ceiling?: BlockBox }
        /** Whether bodies stand on it and bump into it. Default true; false to walk through it, as a torch. */
        solid?: boolean
        /** Shown in the inventory and held, for a block that doesn't read as a cube. Default: drawn from its faces. */
        icon?: Texture
        /** An effect worn while it's held (content.effects): a torch's flame, and the light it gives round its holder. */
        aura?: string
        /** It has a grain, as a log does: it lies along x, y or z, turned as it's put down (on its side against a wall),
         * and a scene's or world.set's `axis` says which. Its texture's `top` is its ends. Default false. */
        grain?: boolean
        /** A door: right-clicked, it swings a quarter turn about the left end of its box (its box lies along one edge,
         * drawn as it faces +z: [0, 0, 0, 16, 16, 3]), and back. Placed, it faces whoever places it, hinged at the
         * side of its middle they aim at. Needs a box standing as placed. Default false.
         * "flat", for a block made from a shape (a trapdoor): drawn lying flat, it flips up against the back of its
         * block when it's used (F), and back down; put against the upper half of a face or under a ceiling, it lies at
         * the top of its block. */
        swings?: boolean | "flat"
        /** For a block made from a shape: what it looks like open. Used (F), it opens (shutters folding back), and
         * closes again. */
        opens?: Shape
        /** With `opens`: it's turned end for end as it opens, to open away from whoever opened it (a gate). Default
         * false. */
        away?: boolean
        /** A store (a chest, a wardrobe): its own slots, opened with F beside the player's inventory, falling out
         * when it's broken. 1–108; a chest's is 27. */
        storage?: { slots: number }
        /** For a block made from a shape: a piece bigger than a block, [across, high, deep] in blocks (each 1–4, at
         * most 8 in all), its shape that many metres. Put where they aim is its front-left-bottom block; the rest go
         * right, up and away from whoever places it, and it's placed, dug and used whole. */
        size?: [number, number, number]
        /** Where it may be put: "wall", only against one, its back (the shape's z = 0) to it; "ceiling", only under
         * one, hanging. Default anywhere. */
        mount?: "wall" | "ceiling"
        /** For a block made from a shape: it joins its neighbours, a fence or a pane. Its shape is the post; `side`, the
         * arm drawn reaching to the shape's back (z 0), is turned toward each neighbour it joins: one of the group `to`,
         * or a whole solid block. Without `side`, it's a block that group joins and that doesn't change (a gate). */
        connects?: { to: string; side?: Shape }
        /** A body goes up it, walked into or with Space held; crouched, it holds on; otherwise it lets itself down
         * slowly: a ladder, a vine. Default false. */
        climbable?: boolean
        /** Sat on with F, facing its front; F or Space gets up. `height` is its seat's, in sixteenths (a chair's 7). */
        seat?: { height: number }
        /** Lain in with F: its sleeper wakes there after dying, and at night they sleep; when everyone's asleep, it's
         * morning. With `seat`, the height they lie at. */
        bed?: boolean
        /** 1 or 2: a block two tall (a door) takes the block above it too, and goes whole when either half is broken.
         * Its texture is then { lower, upper }. Default 1. */
        height?: 1 | 2
    }

    /** One texture on every face, or the top and bottom apart from the sides. */
    type BlockTexture = Texture | { top?: Texture; bottom?: Texture; sides: Texture }

    /** A thing a recipe names: its name, or what content.blocks or content.items gave; or, for what it takes, any thing
     * with a tag ("tag:planks"). */
    type RecipeThing = BlockName | ItemName | `tag:${string}` | { readonly name: string }

    /** What's made in the crafting grid, and how many. */
    interface RecipeMakes {
        makes: RecipeThing
        /** How many it makes, 1–99. Default 1. */
        count?: number
    }

    /** Put in this pattern, anywhere in the grid: up to 3 rows of up to 3 letters, each row as long, a space an
     * empty slot; the key says what each letter is. A pattern that fits in 2 × 2 is made in the inventory too; a
     * bigger one only at a crafting bench (a block with `station: "crafting"`). */
    interface ShapedRecipe extends RecipeMakes {
        pattern: readonly string[]
        key: Readonly<Record<string, RecipeThing>>
    }

    /** These things, in any slots: 1–9 of them (4 or fewer is made in the inventory too). */
    interface ShapelessRecipe extends RecipeMakes {
        from: readonly RecipeThing[]
        /** Tools it's made with ("tag:chisel"), in the grid beside the rest: kept, and worn by a use. */
        with?: readonly RecipeThing[]
    }

    interface Recipes {
        /** Declare a recipe, for your own things or another mod's. Load only. Every name must be a thing there is
         * when the world starts, and every tag one some thing has. Throws ARGUMENT_INVALID, CONTENT_SEALED. */
        create(def: ShapedRecipe | ShapelessRecipe): void
        /** What a kiln or a furnace makes of a thing put in it, fired for `seconds` while its fuel burns. */
        fire(def: { from: RecipeThing; makes: RecipeThing; count?: number; seconds: number; at: "kiln" | "furnace" }): void
        /** What burns in a kiln or a furnace, and for how many seconds a piece. */
        fuel(def: { from: RecipeThing; seconds: number }): void
    }

    /** [x1, y1, z1, x2, y2, z2] in sixteenths of a block, each 0–16. */
    type BlockBox = readonly [number, number, number, number, number, number]

    interface BlockType {
        readonly name: BlockName
    }

    interface Blocks {
        /** Declare a block. Load only. Throws NAME_TAKEN, NAME_NOT_YOURS, ASSET_MISSING, CONTENT_SEALED. */
        create(name: OwnName, def: BlockDef): BlockType
        /** Any block, the engine's or a mod's: once the universe runs. Throws BLOCK_UNDECLARED. */
        get(name: BlockName): BlockType
        list(): readonly BlockType[]
    }

    interface ItemDef {
        /** What it is among others: "linen", "dye". A recipe takes any thing with a tag as "tag:linen". */
        tags?: readonly string[]
        /** What players see it called. Default: from its name. */
        description?: string
        /** What it is, solid: its icon is drawn from it unless you give one. Give a shape, an icon or both. */
        shape?: Shape
        /** How finely it's drawn in the hand: 16 cells a metre (default, the world's grain), 32, for a small thing whose detail
         * matters, or 64 or 128 for one of small parts (a gun). Its size is its shape's either way. Not for a machine's part. */
        grain?: 16 | 32 | 64 | 128
        /** How it's carried and where the hands go on it, in the sixteenths its shape is drawn in ([x, y] is through the middle
         * of its depth): "pistol" is brought up to the eye in the right hand, the left cupping it at `support` if given; "long" is
         * shouldered, the right hand at `grip`, the left forward at `support`. `sight` is how high its line of sight is (its
         * top, left out): what's brought to the eye. Left out, it's held as a tool is, from its shape. */
        hold?: { carry: "pistol" | "long"; grip: ShapeVec; support?: ShapeVec; sight?: number }
        /** Shown in the inventory. In the hand, the shape if it has one, else this extruded into a thick sprite: clear pixels are its outline. Default: art.icon(shape). */
        icon?: Texture
        /** Which way its icon is drawn from its shape: straight on, or from a corner (a pair of boots). Default "front". */
        view?: "front" | "iso"
        /** A tool: held one at a time, and listed with the tools. Default false, or true with a form. */
        tool?: boolean
        /** The hand tool it is, whatever it's made of: an axe fells trees and cuts logs, a saw cuts logs, a shovel digs loose ground. What it does is the form's; how well, what it's `of`. */
        form?: ToolForm
        /** What the form's made of: "flint", "bronze". Its weight, swing, speed at its work and harm follow. Default steel. A form refuses
         * what it couldn't be made of (content.materials.for). */
        of?: GearMaterialId
        /** A gun: the dig button fires it, R loads it from the rounds carried. A tool. */
        gun?: GunDef
        /** A gun's parts that move (sprint 208), each a shape where it sits at rest; `shape` is then what doesn't move, and the item is all
         * of it together. When each moves is the engine's, by the gun's `action`: a slide snaps back as it fires and stays
         * back on an empty magazine, a bolt's turned and drawn between shots, a magazine drops out and a new one goes in. */
        moving?: Partial<Record<MovingPart, MovingDef>>
        /** A grenade: the dig button throws it, and it goes off after its fuse. */
        grenade?: GrenadeDef
        /** A detonator: the dig button sets off every charge its holder placed within `range` m. A tool. */
        detonator?: { range: number }
        /** A spout: the dig button pours its stream while held, landing as the world's matter; R fills it from that liquid close by (anywhere, in creative). A tool. */
        spout?: SpoutDef
        /** A spell: the dig button casts it, at most once each `cooldown`. A tool. */
        spell?: SpellDef
        /** An effect (content.effects) worn at the hand while it's held: a staff's mist, a blade's embers. Loop it. */
        aura?: string
        /** Worn (sprint 196): it goes in that slot of what they wear, one to a slot. What it does is your game's:
         * players.on("wear") says what they wear as it changes. */
        wear?: WearSlot
        /** What it is on the body (sprint 205): a shape for each bone it's on, moving with it. Drawn at 32 cells a metre in the bone's
         * own frame, in sixteenths: its joint at [0, 0, 0], y up, z ahead of the wearer, x to the right of someone facing them. The body
         * inside is a box: the head 8 × 8 × 8 up from its joint, the chest 8 × 8 × 4 up, the hips 8 × 4 × 4 up; the rest hang down 4
         * across: upper arm 4.8, forearm 4, hand 2, thigh 6, shin 6 to the sole. For a bone there are two of, draw the one on the right
         * as you face them (x away from the body): the other is its mirror. Its shape, unless you give one, is all of it together. */
        fitted?: Partial<Record<FigureBone, Shape>>
        /** What it stops as armour (sprint 205): how it's made, `of` what. The share of each kind of harm (cut, pierce, blunt) it turns
         * aside, what it weighs, which slows its wearer, and how many blows it stands follow. Left out, it's only clothes. It refuses what it
         * couldn't be made of (content.materials.for). */
        armour?: ArmourConstruction
        /** Its lining (sprint 205): the body's own boxes are this on each bone it's on but the head, so it's what shows where a joint opens. */
        under?: ArtMaterial
        /** Drunk (sprint 196): right-clicked in hand, one's gone and players.on("drink") hears it; what it does is yours. */
        drink?: boolean
        /** A blade imbued (sprint 196): each melee blow with it also does `harm` of `element` (a player's stats on it).
         * Give it an aura to show it. */
        imbue?: { element: "cold" | "fire" | "storm"; harm: number }
    }

    type WearSlot = "head" | "chest" | "legs" | "feet" | "hands"

    /** A bone of the player's figure. Of the last five there are two, a side each. */
    type FigureBone = "head" | "chest" | "hips" | "upperArm" | "forearm" | "hand" | "thigh" | "shin"

    /**
     * A spell (sprint 184): what casting it does, run by the engine. It plays an effect (content.effects), and
     * what it reaches it heats or chills toward `temperature`, harms, and pushes: the world's matter does the rest
     * (water freezes, wood catches).
     */
    interface SpellDef {
        /** "nova": all round the caster. "slam": a half circle before them, on the ground. "bolt": flies where
         * they aim, at `speed`, till it strikes something, and lands there as a nova of its own. "chain": lightning,
         * at the body nearest their aim, then jumping `count` times to the next within `reach`; its effect played
         * along each arc, its length the arc's. "line": `count` novas marching from them along their aim, one each
         * `every` s. "fall": a bolt dropped from `height` over where they aim: a meteor. "storm": `count` falls,
         * one each `every` s, spread `spread` round where they aim. */
        kind: "nova" | "slam" | "bolt" | "chain" | "line" | "fall" | "storm"
        /** Played where it's cast (a bolt's: as it flies, following it). */
        effect: string
        /** A bolt's: played where it lands. */
        impact?: string
        /** What it sounds like cast, heard from the caster: one of a mod's sounds ("magic:fireball": its
         * assets/sounds/fireball.ogg, or fireball.1.ogg, fireball.2.ogg... one picked each time). Silent without. */
        sound?: string
        /** What it sounds like where it lands (a nova, a bolt's landing, each jump or fall): a mod's sound. Silent without. */
        hitSound?: string
        /** m: how far a nova or slam reaches, a bolt's landing reaches, a chain's each jump. */
        reach: number
        /** m it flies or is aimed at most (default 60); a bolt's m/s (default 30). */
        range?: number
        speed?: number
        /** K: blocks reached are brought this hot (a fire's ~1200), or this cold (a frost's ~250). Left out: neither. */
        temperature?: number
        /** Health taken from each creature or player reached (not the caster). Default 0. */
        harm?: number
        /** What its harm is made of (default "physical"): a player's stats and armour are by it. */
        element?: "physical" | "cold" | "fire" | "storm"
        /** m/s what's reached is thrown away from where it landed. Default 0. */
        push?: number
        /** s before it can be cast again. */
        cooldown: number
        /** A chain's jumps, a line's novas, a storm's falls, a bolt's loosed at once (fanned over `fan`). Default 1. */
        count?: number
        /** s between each of a line's or storm's. Default 0.1. */
        every?: number
        /** m round where it's aimed a storm's falls land. Default 0. */
        spread?: number
        /** m over where it's aimed a fall starts. Default 30. */
        height?: number
        /** A bolt's (sprint 196): degrees its `count` bolts are fanned over (a multishot). Default 0. */
        fan?: number
        /** A bolt's: degrees a second it turns toward the nearest body ahead (seeking). Default 0. */
        homing?: number
        /** A bolt's: bodies it passes through, striking each, before it lands. Default 0. */
        pierce?: number
    }

    /** A shot: a mass at a speed, slowed by the air and pulled down. What's left of its energy when it hits is the harm it does. */
    interface SpoutDef {
        /** What it pours, a substance or a rock: "water"; "basalt" hot enough is lava. What it does where it lands is that matter's. */
        matter: string
        /** K it pours at. Default 293. */
        kelvin?: number
        /** Drops a second while it's held, and litres in each. */
        rate: number
        litres: number
        /** m/s each leaves at: how far the stream reaches. */
        speed: number
        /** Degrees each drop strays at most. Default 0. */
        spread?: number
        /** Litres it holds. */
        tank: number
        /** The effect each drop plays from the muzzle along its way (content.effects): its arc, in voxels. */
        effect?: string
    }

    interface ShotDef {
        /** m/s as it leaves. */
        speed: number
        grams: number
        /** Its diameter: what the air pushes on. */
        mm: number
    }

    /** A gun's part that moves: its shape, and how far it goes. */
    interface MovingDef {
        shape: Shape
        /** How far it slides, all the way: sixteenths ([-0.6, 0]: back along the gun). */
        by?: ShapeVec
        /** What it turns about ([x, y] is through its middle), and how far, all the way: degrees in its picture, anticlockwise, or
         * [about x, about y, about z]. A cylinder's and a spinner's is one shot's worth: [60, 0, 0] is a sixth of a turn round the barrel. */
        about?: ShapeVec
        turn?: number | readonly [number, number, number]
    }

    /** `slide`: what goes back and home as it fires (a pistol's slide, a rifle's charging handle or bolt carrier). `bolt`, `pump`,
     * `lever`: worked by hand between shots, by that action. `hammer`: drawn cocked, falls by its turn. `cylinder`: goes on one
     * place a shot, and out by its `by` to be loaded. `magazine`: out and back in. `barrel`: broken open to be loaded. `spinner`:
     * barrels that turn while it fires. `string`: a bow's, drawn back; `round`: the arrow on it, or the rocket in its tube. */
    type MovingPart = "slide" | "bolt" | "pump" | "lever" | "hammer" | "cylinder" | "magazine" | "barrel" | "spinner" | "string" | "round"

    interface GunDef extends ShotDef {
        /** The item it's loaded with: a round each shot. */
        round: BlockName
        /** How it works. "semi" (default): a shot a press, its parts worked by the shot. "auto": for as long as it's held.
         * "burst": `burst` shots a press. "revolver": a shot a press, its cylinder turned. "bolt", "lever", "pump": worked by hand between
         * shots. "single": one press, one shot, nothing seen to move (a flintlock, a tube). "draw": a bow, drawn while the
         * button's held and loosed as it's let go, as hard as it was drawn. */
        action?: "single" | "bolt" | "lever" | "pump" | "revolver" | "semi" | "burst" | "auto" | "draw"
        /** Shots a second, at most. */
        rate: number
        /** Shots a press fires, for a burst. Default 3. */
        burst?: number
        /** What it weighs: its recoil is its round's momentum over this. */
        kg: number
        /** Shots each round fires: a shotgun's pellets. Default 1. */
        pellets?: number
        /** Degrees each strays at most from where it's aimed, down its sights and standing still. Default 0. From the hip, moving
         * and firing fast all add to it. */
        spread?: number
        /** Rounds it holds. A bow's is 1. */
        magazine?: number
        /** Seconds to load it: all of it, or with `loads: "each"` each round. A bow's is its draw. */
        reload?: number
        /** "whole": a magazine changed. "each": a round at a time, firing breaking it off. Default "whole". */
        loads?: "whole" | "each"
        /** How much nearer things are down its sights. Default 1.33; from 3 it's a scope, and seen through one. */
        zoom?: number
        /** An automatic's: s its barrels take to come up to speed before it fires. Default 0. */
        spin?: number
        /** A bow's: s to draw it all the way. */
        draw?: number
        /** What it fires goes off where it lands: a rocket, a launched grenade. */
        bursts?: BurstDef
        /** What it fires is left where it lands, whole more often than not: an arrow. */
        sticks?: boolean
        /** Its shot's momentum leaves behind it: a rocket's tube. Default false. */
        recoilless?: boolean
        /** What it sounds like firing: one of a mod's sounds ("arms:m1911": its assets/sounds/m1911.ogg, or m1911.1.ogg, m1911.2.ogg... one picked each shot), heard from the muzzle. Silent without. */
        sound?: string
        /** What it sounds like being loaded, heard from the player: a mod's sound. Silent without. */
        reloadSound?: string
        /** Effects (content.effects) played in place of its plain flash and spark: at the muzzle of the gun in the hand as it fires
         * (held: it goes where the gun goes), each shot's tracer flown from it to where the shot lands (slower than a real
         * bullet, so the eye can follow it: give it `inherit` to leave a trail), and where each shot lands, thrown back the way it came. */
        effects?: { muzzle?: string; tracer?: string; impact?: string }
    }

    /** What goes off: a grenade, a rocket where it lands, a charge. */
    interface BurstDef {
        /** The energy it releases: 4.2 MJ is a kilogram of TNT. Default 0: smoke, or only fire. */
        joules?: number
        /** Its casing flying apart: how many pieces (default 0), and each one. */
        fragments?: number
        fragment?: ShotDef
        /** Degrees off the way it faces its fragments fly, for one that's aimed (a charge). Default 180: every way. */
        cone?: number
        /** m round it set alight, and burnt. Default 0. */
        fire?: number
        /** An effect (content.effects) played there, in place of its plain fireball and smoke. */
        effect?: string
        /** What it sounds like: one of a mod's sounds. Silent without. */
        sound?: string
    }

    interface GrenadeDef extends BurstDef {
        /** Seconds from its throw till it goes off. */
        fuse: number
        /** m/s it's thrown at. */
        throw: number
        /** It goes off on the first thing it touches: a bottle of burning petrol. Default false. */
        strikes?: boolean
    }

    /** The hand tools and weapons there are. What each does, and how it's fought with, is the engine's (forms.json). */
    type ToolForm = "axe" | "saw" | "pickaxe" | "hoe" | "shovel" | "longsword" | "shortsword"
        | "hammer" | "chisel" | "knife" | "sickle" | "scythe" | "shears"
        | "club" | "mace" | "warhammer" | "battleaxe" | "dagger" | "sabre" | "rapier" | "greatsword" | "spear" | "halberd"
        | "machete" | "bat" | "crowbar"

    /** How armour's made: quilted cloth, hide, plates laced to a coat, rings, shaped sheets, woven fibre and hard plates. */
    type ArmourConstruction = "padded" | "leather" | "scale" | "mail" | "plate" | "modern"

    /** What tools, weapons and armour are made of. */
    type GearMaterialId =
        | "wood"
        | "bone"
        | "stone"
        | "flint"
        | "obsidian"
        | "copper"
        | "bronze"
        | "brass"
        | "iron"
        | "steel"
        | "stainless_steel"
        | "titanium"
        | "aluminium"
        | "silver"
        | "gold"
        | "platinum"
        | "cast_iron"
        | "lead"
        | "tungsten"
        | "tungsten_carbide"
        | "diamond"
        | "ruby"
        | "sapphire"
        | "emerald"
        | "garnet"
        | "topaz"
        | "linen"
        | "wool"
        | "silk"
        | "leather"
        | "hardened_leather"
        | "fur"
        | "aramid"
        | "ceramic"

    interface GearMaterial {
        readonly id: GearMaterialId
        /** "Wrought iron". */
        readonly name: string
        /** heavy: only a blunt head. edge: too brittle for a whole head, so it's set in a steel one. glass: keen, and shatters. */
        readonly group: "wood" | "bone" | "stone" | "glass" | "metal" | "heavy" | "edge" | "cloth" | "hide" | "composite"
        /** Vickers: what it digs, and how long its edge lasts. */
        readonly hardness: number
        /** MPa. */
        readonly strength: number
        /** J/m² a crack through it costs: little, and it shatters. */
        readonly toughness: number
    }

    interface ItemType {
        readonly name: BlockName
    }

    interface Items {
        /** Declare a hand-sized thing. Load only. It does nothing yet but exist, show and stack. Throws NAME_TAKEN, NAME_NOT_YOURS, ASSET_MISSING, CONTENT_SEALED. */
        create(name: OwnName, def: ItemDef): ItemType
        /** Any item, the engine's or a mod's: once the universe runs. Throws ITEM_UNDECLARED. */
        get(name: ItemName): ItemType
        list(): readonly ItemType[]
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
        /** What it leaves where it dies: `count` [least, most] of an item (default one), with a `chance` over 0 to 1 (default always). One a
         * mod spawned leaves nothing: what its kills give is that game's to say. */
        drops?: { item: string; count?: number[]; chance?: number }[]
        /** What shears take off it, alive: `count` of an item, grown back in that many of the world's days. */
        fleece?: { item: string; count?: number[]; days: number }
    }

    interface CreatureType {
        readonly name: string
    }

    interface Creatures {
        /** Declare a creature species. Load only. Throws NAME_TAKEN, NAME_NOT_YOURS, CONTENT_SEALED. */
        create(name: OwnName, def: CreatureDef): CreatureType
    }

    /**
     * An effect made of voxels (sprint 183), as the effects lab writes one (`bun dev:effects`): its emitters, each
     * throwing voxels from a shape, pushed by forces and changed over their lives by curves. Lengths m, times s.
     * The engine reads it when the world starts, refusing what's wrong and saying where.
     */
    interface EffectDef {
        /** s it emits for. Default 1. */
        life?: number
        /** Emits again from the start till it's stopped. */
        loop?: boolean
        /** The light it gives what's round it: `radius` m, its brightness over its life (each time round), fading over `fade` s once it stops (default 0.25). */
        light?: { colour: string; radius: number; intensity?: EffectCurve; fade?: number }
        emitters: EffectEmitter[]
    }

    /** A number held over a voxel's life, or [[at 0–1, value], ...]. */
    type EffectCurve = number | readonly (readonly [number, number])[]

    interface EffectEmitter {
        /** "bolt": lightning, a jagged forking line `length` along the way (a chain's: to what it struck), wandering `radius` from straight, made again each `flicker` s (default 0.08). */
        shape?: "point" | "sphere" | "shell" | "ring" | "disc" | "cone" | "line" | "bolt"
        radius?: number
        /** The radius it's grown to by the time it stops emitting: a shockwave's ring. */
        sweep?: number
        flicker?: number
        /** A cone's half opening, degrees. */
        angle?: number
        length?: number
        /** Voxels a second while it emits, and all at once as it starts. One of them at least. */
        rate?: number
        burst?: number
        /** s into the effect it starts and stops emitting. */
        from?: number
        until?: number
        /** m/s out of its shape: a number, or [least, most]. */
        speed?: number | readonly [number, number]
        /** m/s along the effect's way, and the share of the effect's own motion each is thrown with. */
        along?: number
        inherit?: number
        life?: number | readonly [number, number]
        size?: number | readonly [number, number]
        /** Its size over its life, a share of its birth size. */
        grow?: EffectCurve
        /** "#rrggbb", or [[at, "#rrggbb"], ...]. */
        colour?: string | readonly (readonly [number, string])[]
        /** Light it gives: 0 lit by the world only. */
        emission?: EffectCurve
        /** "glow": light over what's behind; "solid": a lit cube. */
        blend?: "glow" | "solid"
        forces?: { gravity?: number; drag?: number; churn?: number; churnSize?: number; swirl?: number; pull?: number }
        collide?: "none" | "bounce" | "settle"
        bounce?: number
    }

    interface EffectType {
        readonly name: string
    }

    interface Effects {
        /** Declare an effect. Load only. Throws NAME_TAKEN, NAME_NOT_YOURS, CONTENT_SEALED. */
        create(name: OwnName, def: EffectDef): EffectType
    }

    // ── things and scenes ───────────────────────────────────────────────────

    /** A thing's name: "props:lamp_post". */
    type ThingName = `${string}:${string}`
    /** A scene's name: "horde:town". */
    type SceneName = `${string}:${string}`

    /** Something made of blocks, placed whole in a scene: a lamp post, a wall buy, a machine. */
    interface ThingDef {
        /** Its blocks, as offsets from where it's put, as it faces: x to its right, y up, z ahead. Whole blocks. */
        cells: readonly { at: Vec3; block: BlockName }[]
    }

    interface Things {
        /** Declare a thing. Load only. Throws NAME_TAKEN, NAME_NOT_YOURS, CONTENT_SEALED. */
        create(name: OwnName, def: ThingDef): { readonly name: ThingName }
    }

    /** A map, declared once: the ground it lays, the sky it clears, how it's checked, and what's in it. */
    interface SceneDecl {
        /**
         * Laid under everything, `depth` deep: over `extent` (corner to corner, in the scene's places), or
         * `margin` blocks round all that's in it. Its edge is the scene's.
         */
        ground: { block: BlockName; depth: number } & ({ margin: number } | { extent: { from: Flat; to: Flat } })
        /** Air cleared over it, `up` high and `margin` round the ground, so nothing grows through a wall. */
        clear: { up: number; margin: number }
        /**
         * What the check walks: from a point mark, every storey and region must be reached with the doors open;
         * `sealed`, the ground's edge must be out of reach with every opening shut.
         */
        walk?: { from: string; sealed?: boolean }
        /** What its random choices (mixes, scatter, passes) start from: the same seed, the same scene. Default its name's. */
        seed?: number | string
        /** Describes what's in it, against the scene at the place it's put: run each time it's placed. */
        layout(scene: SceneLayout): void
    }

    interface Scenes {
        /** Declare a scene. Load only. Throws NAME_TAKEN, NAME_NOT_YOURS, CONTENT_SEALED. */
        create(name: OwnName, def: SceneDecl): { readonly name: SceneName }
    }

    // ── films ───────────────────────────────────────────────────────────────

    /** A film's name: "tour:first_light". */
    type FilmName = `${string}:${string}`
    /** A place in a shot: a point of its scene by name, one of its cast by name, or [x, y, z] from its set's origin; or one of those and an offset from it. */
    type FilmSpot = string | Vec3 | { at: string | Vec3; off: Vec3 }

    /** How a shot's seen, whatever the move. */
    interface CameraLens {
        /** mm of a full frame: 18 wide, 35 as the eye takes it in, 85 a portrait, 200 far off. Two: a zoom. Default 35. */
        lens?: number | readonly [number, number]
        /** Degrees, clockwise. Two: over the shot. */
        roll?: number | readonly [number, number]
        /** How it starts and ends. Default "inOut" for a move, "linear" for hold and orbit. */
        ease?: "linear" | "in" | "out" | "inOut"
        /** Held in a hand: 0 a tripod (default), 1 someone walking. */
        shake?: number
        /** [x, y, z] places' heights are over the land under each, rather than the set's origin. */
        ground?: boolean
        /** f-number: 1.4 throws what's near and far out of focus; none, all's sharp. Filmed only, not played live. */
        aperture?: number
        /** Blocks to what's sharp. Default: what it looks at. */
        focus?: number
    }

    /** What a camera's move comes to: plain data, for a shot's `camera`. */
    interface CameraTrack { readonly places: readonly FilmSpot[]; readonly looks: readonly FilmSpot[] }

    interface CameraApi {
        /** It stands still. */
        hold(e: { at: FilmSpot; look: FilmSpot } & CameraLens): CameraTrack
        /** From one place to another, looking at one thing, or from one to another. */
        dolly(e: { from: FilmSpot; to: FilmSpot; look: FilmSpot | readonly [FilmSpot, FilmSpot] } & CameraLens): CameraTrack
        /** Through each place at an even pace, its look going through each of its own. */
        path(e: { through: readonly FilmSpot[]; look: FilmSpot | readonly FilmSpot[] } & CameraLens): CameraTrack
        /** Round something, `radius` off and `height` over it (two: from one to the other), `from` degrees (0 south of it, 90 west), `by` how many more. */
        orbit(e: { round: FilmSpot; radius: number | readonly [number, number]; height: number | readonly [number, number]; from?: number; by: number; look?: FilmSpot } & CameraLens): CameraTrack
        /** Straight up or down over a place. */
        crane(e: { at: FilmSpot; height: readonly [number, number]; look: FilmSpot | readonly [FilmSpot, FilmSpot] } & CameraLens): CameraTrack
        /** With one of the cast: `from` it (to `to`, over the shot), looking at `look` from its feet (default [0, 0.8, 0]), `lag` s behind its every turn (default 0.35). */
        follow(who: string, e: { from: Vec3; to?: Vec3; look?: Vec3; lag?: number } & CameraLens): CameraTrack
    }
    /** The moves a shot's camera makes. */
    const camera: CameraApi

    /** What a shot's `setup` and `action` are given. */
    interface FilmShotContext {
        /** Its creatures, by the names it gave them: `cast.deer.go(set.point("ford"))`. */
        readonly cast: Readonly<Record<string, Body>>
        readonly set: {
            readonly world: World
            readonly origin: Vec3
            /** A point of the set's scene, in the world. */
            point(name: string): Vec3
            /** Any spot, in the world. */
            at(spot: FilmSpot): Vec3
        }
        /** s of the shot's own time. */
        wait(seconds: number): Promise<void>
        /** What's over the picture with this for its `at` comes on now. */
        cue(name: string): void
    }

    /** The game's own pieces for over a picture, and their props. */
    interface StockFilmPieces {
        /** Big, in the middle, or `place: "low"`. */
        "ui:title": { text: string; sub?: string; place?: "low" }
        /** Down in the left corner: what's being shown. */
        "ui:caption": { text: string; sub?: string }
        /** Small, for a `pin`: what that is. */
        "ui:label": { text: string; sub?: string }
        /** The last card, the picture dimmed behind it. */
        "ui:end": { text: string; sub?: string }
    }
    /** Mods' own, by name (view/film/<name>.vue): typed by terra prepare. */
    interface ModFilmPieces {}
    type FilmPieces = StockFilmPieces & ModFilmPieces

    /** Something drawn over a shot's picture. */
    type ShotOver = { [P in keyof FilmPieces]: {
        piece: P
        props: FilmPieces[P]
        /** s into the shot (default 0), or a cue its action gives. */
        at?: number | string
        /** s it's up, its own coming and going included. Default the whole shot. */
        for?: number
        /** Kept over a place, or one of the cast; hidden when that's out of sight. */
        pin?: FilmSpot
    } }[keyof FilmPieces]

    interface FilmShotDef {
        /** At most 120. */
        seconds: number
        camera: CameraTrack
        /** The hour the sky's at, or from one to another over the shot. Default the set's. */
        hour?: number | readonly [number, number]
        /** Creatures hatched for it and gone after, each where it's put (on the land there), held there till the shot rolls; `still`, all through it. */
        cast?: Record<string, { species: string; at: FilmSpot; genes?: Record<string, number>; still?: boolean }>
        over?: readonly ShotOver[]
        /** Before it rolls: blocks laid, a lamp lit. */
        setup?(e: FilmShotContext): void | Promise<void>
        /** As it rolls, in the shot's own time. */
        action?(e: FilmShotContext): void | Promise<void>
    }

    interface FilmDef {
        set?: {
            /** The world code it's shot on (default the server's), and which of its bodies ("luna"; default where players land). */
            code?: string
            world?: string
            /** Where: on a planet, [latitude, longitude] in degrees; on a flat world `at`, [x, z]. Default where players land. */
            near?: readonly [number, number]
            at?: readonly [number, number]
            /** A declared scene, built there: its points are places by name. */
            scene?: SceneName
            hour?: number
            /** Whether creatures found wild there are about. Default false: only the cast. */
            wild?: boolean
        }
        shots: Record<string, FilmShotDef>
        /** Its shots in order, each a name, or with the s it dissolves in over the one before. Default all of them, as declared. */
        cut?: readonly (string | { shot: string; dissolve?: number })[]
        /** One of your tracks ("tour:theme": assets/music/theme.mp3). */
        music?: string
        /** s up from black, and down to it. */
        fade?: { in?: number; out?: number }
    }

    interface Films {
        /**
         * Declare a film: shot by `terra film`, or played live through a player's camera (`player.camera.play`).
         * Load only. Throws NAME_TAKEN, NAME_NOT_YOURS, CONTENT_SEALED, FILM_INVALID.
         */
        create(name: OwnName, def: FilmDef): { readonly name: FilmName }
    }

    interface PlayerCamera {
        /**
         * One shot of a film, or without `shot` the whole of it as it's cut, through their camera, live: a cutscene.
         * Their body stays where it is; jumping skips it. Its set is a scene that's placed, or `at` its origin, or
         * where they stand: nothing's built, and what's to be seen should be near them. Throws FILM_UNKNOWN, FILM_INVALID.
         */
        play(film: FilmName, shot?: string | null, e?: { scene?: PlacedScene; at?: Vec3 }): Promise<{ readonly skipped: boolean }>
        /** Theirs again, now. */
        stop(): void
    }

    /** A style's name: "towns:brick_terrace". A prefab's: "towns:porch". */
    type StyleName = `${string}:${string}`
    type PrefabName = `${string}:${string}`

    /** How a window is dressed: panes of glass, glass with shutters beside it, boards over it, bars, or nothing. */
    type WindowDress = "glass" | "shutters" | "boarded" | "bars" | "empty"

    /** A roof, a shell a stair thick: its surface stairs climbing from each eave, the same upside down under them. */
    interface RoofDef {
        /** gable (its ridge along its long side), hip (from all four eaves), shed (one slope), flat. Default gable. */
        kind?: "flat" | "gable" | "hip" | "shed"
        /** Its surface. */
        block: BlockMix
        /** Its underside, seen from inside and under the eaves. Default its surface. */
        under?: BlockMix
        /** A gable's outermost columns, past its end walls when it overhangs: the trim along its edge. */
        verge?: BlockMix
        /** Along its top. Default its surface. */
        ridge?: BlockMix
        /** Past the walls all round (default 0): eaves hanging at and below the walls' top. */
        overhang?: number
        /** A shed's: the side it climbs toward, its high wall (default north). */
        toward?: Side
        /** A gable's: the way its ridge runs. Default along its longer side; a wing's, away from what it joins. */
        runs?: "x" | "z"
    }

    /** How a building's built: every part a block or a mix. A building's own parts are laid over its style's. */
    interface StyleDef {
        walls: BlockMix
        /** The walls above the ground storey, when they differ: plaster over a stone ground floor. */
        upper?: BlockMix
        /** A timber frame: a post on each bay line and beams at each floor and the top, a quarter proud of the walls
         * (or in their line), from storey `from` up (default 0). `every`: the bay width, when the style gives none. */
        frame?: { block: BlockMix; every?: number; from?: number; proud?: boolean }
        /** How far each storey over the ground one stands out past it (0–3, default 0): an overhanging upper floor. */
        jetty?: number
        /** About how wide its walls' bays are (default the frame's `every`, else 4): each wall split into equal bays,
         * mirrored about its middle, the same lines on every storey. */
        bay?: number
        /** Its walls are logs (a block with a grain): laid along each wall, crossing at the corners, their ends standing
         * `ends` (0–2, default 1) out of them by turns. */
        logs?: { ends?: number }
        /** What closes the walls up to the roof's underside: a gable's end triangles. Default the top walls. */
        gable?: BlockMix
        /** The lowest `height` rows of the outside walls (default 1). */
        base?: { block: BlockMix; height?: number }
        /** The four corners' columns, ground to roof. */
        corners?: BlockMix
        /** A course round the outside at each upper floor. */
        band?: BlockMix
        /** Round the top of the walls, one out: stairs upside down facing out. */
        cornice?: BlockMix
        /** Upper floors, and the ground floor's when given. */
        floor?: BlockMix
        roof?: RoofDef
        window?: {
            /** Default "glass". */
            dress?: WindowDress
            glass?: BlockName
            /** What boards, shutters or bars it. Default the frame, else the walls. */
            boards?: BlockMix
            /** Up its sides; a sill under it projecting out; a lintel over it (default the frame). */
            frame?: BlockMix
            sill?: BlockMix
            lintel?: BlockMix
        }
        door?: {
            /** A door asset (content.things) stood in each column of the doorway, facing out. None: an open doorway. */
            thing?: ThingName
            frame?: BlockMix
            lintel?: BlockMix
        }
    }

    interface Styles {
        /** Declare a style. Load only. Throws NAME_TAKEN, NAME_NOT_YOURS, CONTENT_SEALED. */
        create(name: OwnName, def: StyleDef): { readonly name: StyleName }
    }

    /** What a prefab's built with, in its own frame: x to its right, y up, z ahead; a side as if it faced north. */
    interface PrefabBuilder {
        block(at: Vec3, block: BlockMix | "air", form?: Form): void
        fill(from: Vec3, to: Vec3, block: BlockMix | "air", form?: Form): void
        /** A shape (the `shape` global's) laid with its origin at `at`, at quarters. */
        lay(shape: Shape, at: Vec3, e?: { block?: BlockName }): void
        thing(name: string, kind: ThingName, e: { at: Vec3; facing?: Side; tags?: readonly string[] }): void
        prefab(name: string, kind: PrefabName, e: { at: Vec3; facing?: Side; mirror?: boolean; params?: Record<string, unknown> }): void
    }

    /** A piece built once and placed many times, turned and mirrored as a whole: a porch, a stall, a chimney. */
    interface PrefabDef {
        build(p: PrefabBuilder, params: Readonly<Record<string, unknown>>): void
    }

    interface Prefabs {
        /** Declare a prefab. Load only. Throws NAME_TAKEN, NAME_NOT_YOURS, CONTENT_SEALED. */
        create(name: OwnName, def: PrefabDef): { readonly name: PrefabName }
    }

    interface ContentApi {
        readonly things: Things
        readonly scenes: Scenes
        readonly films: Films
        readonly styles: Styles
        readonly prefabs: Prefabs
        readonly effects: Effects
        readonly blocks: Blocks
        readonly items: Items
        readonly parts: Parts
        readonly machines: Machines
        readonly plants: Plants
        readonly creatures: Creatures
        readonly recipes: Recipes
        /** The matter's substances, read-only: once the universe runs. */
        readonly substances: {
            /** Throws SUBSTANCE_UNKNOWN. */
            get(id: string): Substance
            list(): readonly Substance[]
        }
        /** What tools, weapons and armour are made of, read-only: while mods load too, so a mod can make a form of each. */
        readonly materials: {
            get(id: GearMaterialId): GearMaterial
            list(): readonly GearMaterial[]
            /** Those a form, or a construction of armour, can be made of. */
            for(form: ToolForm | ArmourConstruction): readonly GearMaterial[]
        }
    }

    /** What things are. Declared while mods load, sealed after. */
    const content: ContentApi

    // ── scene layout ────────────────────────────────────────────────────────
    // Places in a scene are blocks from its origin: x east, z north, y up from the ground, whose top is y 0.
    // Everything is laid in one order whatever order it's described in: sky, ground, paint, walls, floors,
    // stairs, openings (and their dressing), prefabs, things, loose blocks, then passes over the whole. Every name is
    // the scene's once; what doesn't fit is refused by name. The finest grain is a quarter (0.25 m): a block's shape
    // is a Form, a stock shape (slab, stairs, pane…) faced and flipped, or quarters of its own.

    /** A place or a size on the ground: [x, z]. */
    type Flat = readonly [x: number, z: number]
    type Side = "north" | "south" | "east" | "west"
    /** Where along a wall: "middle", or blocks from its west or south end. */
    type Along = "middle" | number
    /** Where on a storey: "middle", or [x, z] from its building's south-west corner. */
    type Inside = "middle" | Flat

    /** Several blocks by weight, picked per block from the scene's seed: "random" scatters them, "noise" clumps them `scale` across. */
    interface Mix {
        mix: readonly (readonly [block: BlockName, weight: number])[]
        by?: "random" | "noise"
        scale?: number
    }
    /** A block, or a mix of them: anywhere a scene takes a block. */
    type BlockMix = BlockName | Mix

    /** A block's shape: a stock form made facing north (stairs climb north; a pane runs east-west), turned to face its side. */
    interface Form {
        shape?: "slab" | "plate" | "half" | "panel" | "stairs" | "pane" | "post" | "beam"
        /** Quarters of its own, 64 bits (bit x + 4z + 16y), instead of a stock shape. */
        quarters?: bigint
        facing?: Side
        upside?: boolean
        mirror?: boolean
        /** Stairs only: a corner as it meets another turned a quarter. */
        corner?: "inner-left" | "inner-right" | "outer-left" | "outer-right"
        /** Panes and posts: the world's sides it reaches out to. */
        joins?: readonly Side[]
        /** A block with a grain (a log): the way it runs, its ends toward x, y (standing, the default) or z. */
        axis?: "x" | "y" | "z"
    }

    /** Which blocks a pass works on: of these blocks, open to the air (on top, a side, either), in an area, rows over the ground. */
    interface PassQuery {
        blocks?: readonly BlockName[]
        open?: "any" | "up" | "side"
        in?: Area
        rows?: readonly [number, number]
    }
    /** What a pass sees: the scene as laid before the passes (in the world's places), and how to change it. */
    interface PassView {
        select(q: PassQuery): Vec3[]
        get(at: Vec3): BlockName | "air"
        shape(at: Vec3): bigint
        set(at: Vec3, block: BlockMix | "air", form?: Form): void
        random(): number
    }

    /** What a scene is described with: the `layout` of a SceneDecl. */
    interface SceneLayout {
        /**
         * A building: wall to wall `size`, at [x, z] or beside another (sharing the wall between, `along` it from its
         * low corner), in a style. Overlap is refused. Beside one and `joined`, it's a wing: no wall of its own
         * against the other, and its roof runs on into the other's, meeting it in valleys (an L, a T, a porch).
         */
        building(name: string, def: BuildingDef & ({ at: Flat } | { beside: readonly [SceneBuilding, Side]; along?: number; joined?: boolean })): SceneBuilding
        /** A wall standing alone, straight east-west or north-south: a fence, a map's edge. Cut gates in it. */
        wall(name: string, def: { from: Flat; to: Flat; height: number; block: BlockMix; facing?: Side }): SceneWall
        /** The ground's top `depth` blocks (default 1) made `block`, corner to corner: a street, a square. */
        paint(def: { from: Flat; to: Flat; block: BlockMix | "air"; depth?: number }): void
        /** Blocks put after all else, corner to corner (y from the ground), shaped: rubble, a breach ("air"). */
        blocks(def: { from: Vec3; to: Vec3; block: BlockMix | "air"; form?: Form }): void
        /** One block put after all else, shaped: a step, a sill. */
        block(at: Vec3, block: BlockMix | "air", form?: Form): void
        /** A shape (the `shape` global's) laid with its origin at `at`, at quarters: an arch, a column. */
        lay(shape: Shape, at: Vec3, e?: { block?: BlockName }): void
        /** A prefab at [x, z] on the ground (or [x, y, z]), facing a side (default south), mirrored or not. */
        prefab(name: string, kind: PrefabName, def: { at: Flat | Vec3; facing?: Side; mirror?: boolean; params?: Record<string, unknown> }): void
        /** Each place from `from` to `to`, `every` apart: lamp posts down a street. */
        repeat(def: { from: Flat; to: Flat; every: number }, fn: (at: Flat, i: number) => void): void
        /** Up to `count` places at random in an area, `apart` from each other, off every building (or out of `avoid`); seeded. */
        scatter(def: { from: Flat; to: Flat; count: number; apart?: number; avoid?: readonly { x0: number; z0: number; x1: number; z1: number }[]; seed?: string }, fn: (at: Flat, i: number, random: () => number) => void): void
        /** Numbers 0 to 1, a stream of its own for each name, the same every time the scene's laid. */
        random(name: string): () => number
        /** Exposed tops crumbled (more the higher) and rubble dropped at their feet. `amount` 0 to 1. */
        decay(name: string, def: { amount: number; where?: PassQuery; rubble?: BlockMix; seed?: string }): void
        /** A block (moss) creeping up walls open to the air, thickest at the foot. */
        overgrow(name: string, def: { amount: number; with: BlockMix; where?: PassQuery; height?: number; seed?: string }): void
        /** Any work over the scene once it's laid. */
        pass(name: string, fn: (v: PassView) => void): void
        /** Where to look at it from, named (y from the ground): what `terra view --render` draws. */
        view(name: string, def: { from: Vec3; toward: Vec3; hour?: number }): void
        /** A named place on the ground: `height` over it, default 1. */
        mark(name: string, def: { at: Flat; height?: number }): Vec3
        /** A named patch of ground the check must walk into: a street, a zone. */
        region(name: string, def: { from: Flat; to: Flat }): Area
        /** A thing on the ground: at [x, z], `up` over it (default 0), facing a side (default south). */
        thing(name: string, kind: ThingName, def: { at: Flat; facing?: Side; up?: number; tags?: readonly string[] }): PlacedThing
        /** The buildings described so far. */
        readonly buildings: readonly SceneBuilding[]
    }

    /** A building: its size, storeys and facing, its style, and any of the style's parts said over it. */
    interface BuildingDef extends Partial<Omit<StyleDef, "roof">> {
        /** Wall to wall: [x, z]. */
        size: Flat
        /** Each storey's height, floor to ceiling, lowest first. Default one storey `height` (default 4) high. */
        storeys?: readonly number[]
        height?: number
        /** The side it fronts (default south): what its front, back, left and right are. */
        facing?: Side
        /** A declared style's name, or one given whole. Its walls are the style's unless given here. */
        style?: StyleName | StyleDef
        /** Its roof, each part over its style's. */
        roof?: Partial<RoofDef>
        /** How many bays each side has; a front's are its back's and a left's its right's unless said. */
        bays?: { front?: number; back?: number; left?: number; right?: number }
    }

    /** A building: its sides and `mark`/`thing`/`partition`/`stairs` are its ground storey's. */
    interface SceneBuilding extends SceneStorey {
        readonly name: string
        readonly corner: Flat
        readonly size: Flat
        /** The top of its walls, and of its roof, over the ground. */
        readonly height: number
        readonly top: number
        readonly facing: Side
        readonly storeys: readonly SceneStorey[]
        storey(index: number): SceneStorey
    }

    interface SceneStorey {
        readonly index: number
        /** Its floor over the ground, and its height to the ceiling. */
        readonly base: number
        readonly height: number
        readonly north: SceneWall
        readonly south: SceneWall
        readonly east: SceneWall
        readonly west: SceneWall
        /** Its sides by the way its building faces; left and right its own, looking out of its front. */
        readonly front: SceneWall
        readonly back: SceneWall
        readonly left: SceneWall
        readonly right: SceneWall
        /** Furniture (things) against its outer walls facing in, chosen by weight, kept off doorways, stairs and what's placed. */
        dress(name: string, def: { things: readonly (readonly [kind: ThingName, weight: number])[]; count: number; seed?: string; tags?: readonly string[] }): PlacedThing[]
        /** A named place on its floor: `height` over it, default 1. */
        mark(name: string, def: { at: Inside; height?: number }): Vec3
        /** A thing inside: on the floor, or `up` over it (`up: height` hangs it from the ceiling). */
        thing(name: string, kind: ThingName, def: { at: Inside; facing?: Side; up?: number; tags?: readonly string[] }): PlacedThing
        /** An inner wall, side to side, floor to ceiling: "x" runs east-west at z `at`, "z" south-north at x `at`. */
        partition(name: string, def: { along: "x" | "z"; at: number; block?: BlockMix }): SceneWall
        /** A straight flight to the next floor, a stair a block climbing toward a side, from its foot at [x, z]. */
        stairs(name: string, def: { at: Flat; toward: Side; width?: number }): Area
    }

    /** A wall: what's cut in it and put on it. Rows count up from its floor; nothing is cut at its ends. */
    interface SceneWall {
        readonly side: Side
        readonly length: number
        /** Its bay lines, 0 to its length (a frame's posts stand on them), and how many bays they make. */
        readonly lines: readonly number[]
        readonly bays: number
        /** A doorway from the floor up (height default 3), framed, its door asset stood in it (the style's): or filled with `fill`. */
        door(name: string, def: { width: number; height?: number; at?: Along; bay?: number; fill?: BlockMix | "air"; tags?: readonly string[]; style?: StyleDef["door"] }): SceneOpening
        /** A window `sill` rows over the floor (height default 2), dressed by the style; `fill` given is boards over its outside. Its outside is `reach` (default 4) out. */
        window(name: string, def: { width: number; height?: number; sill?: number; at?: Along; bay?: number; fill?: BlockMix | "air"; reach?: number; tags?: readonly string[]; style?: StyleDef["window"] }): SceneOpening
        /** A prefab stood against its outside facing out: at along it, `up` rows over the floor (default 0). */
        prefab(name: string, kind: PrefabName, def: { at: Along; up?: number; mirror?: boolean; params?: Record<string, unknown> }): void
        /** A thing on its face, `up` rows over the floor (default 2): outside, or `inside`; facing away from the wall. */
        thing(name: string, kind: ThingName, def: { at: Along; up?: number; inside?: boolean; tags?: readonly string[] }): PlacedThing
        /** A named patch of its face: nothing's cut. */
        mark(name: string, def: { width: number; height: number; at?: Along; bay?: number; sill?: number }): Area
    }

    /** A gap cut in a wall, and what fills it shut. */
    interface SceneOpening {
        readonly name: string
        readonly kind: "door" | "window"
        readonly side: Side
        /** Its blocks, lowest row first. */
        readonly cells: readonly Vec3[]
        readonly area: Area
        /** A place on the ground outside it. */
        readonly outside: Vec3
        readonly fill: BlockMix | "air"
        readonly form?: Form
        readonly tags: readonly string[]
        /** Cleared. */
        open(): void
        /** Filled with its `fill` again. */
        shut(): void
    }

    /** A thing where it stands. */
    interface PlacedThing {
        readonly name: string
        /** The declared thing: "props:lamp_post". */
        readonly kind: ThingName
        readonly tags: readonly string[]
        readonly facing: Side
        readonly at: Vec3
        readonly cells: readonly { at: Vec3; block: BlockName }[]
        readonly area: Area
    }

    /** A scene placed in a world: described, ready to check and build, everything in it found by name. */
    interface PlacedScene {
        readonly name: SceneName
        /** Where it was placed: its ground's top, at its south-west corner. */
        readonly origin: Vec3
        /** Its ground and what's on it, to the tallest roof and four over. */
        readonly whole: Area
        /** Throws if it has none of that name. */
        point(name: string): Vec3
        area(name: string): Area
        opening(name: string): SceneOpening
        placed(name: string): PlacedThing
        readonly openings: readonly SceneOpening[]
        readonly things: readonly PlacedThing[]
        /** What's wrong with it, each naming its place; none when it's sound. */
        check(): string[]
        /** Checked, then laid in the world, new: throws SCENE_INVALID, and builds nothing, if it fails. */
        build(): Promise<void>
    }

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
        /** 0–1 (default 1): how much each cell of a shape in the world differs from the next. Low for what's smooth: polished plate. */
        fleck?: number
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
        /** Over and under, light and dark turn about, each `scale` sixteenths across (0.5): mail, cloth. `mix` 0–1 (0.5). */
        weave?: { scale?: number; mix?: number }
        /** 0–1: how many single dark specks. */
        speck?: number
        /** 0–1: how much a glowing material flickers. */
        flicker?: number
    }

    interface ArtIconOptions {
        /** "front" (default): straight on, as a tool lies in the hand. "iso": from above and to the side, as the inventory shows a block. */
        view?: "front" | "iso"
        /** 32 (default), 16, or 64 for a thing whose small parts tell it from another, pixels square. */
        size?: 16 | 32 | 64
    }

    interface ArtApi {
        /** Paint a texture from a definition. Load only. Throws ART_INVALID, saying where. */
        texture(def: ArtTextureDef): ArtTexture
        /** How a substance looks, for shapes and faces. Throws ART_INVALID, saying where. */
        material(def: ArtMaterialDef): ArtMaterial
        /** What tools are made of, as it looks in the game: the same bronze in every mod's hands. `changed`: any of art.material's fields, over it. */
        of(material: GearMaterialId, changed?: Partial<ArtMaterialDef>): ArtMaterial
        /** A block of the world as a material: a shape of it laid into the world (world.lay) fills its sixteenths with that block. */
        block(name: BlockName): ArtMaterial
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

        readonly hp: number
        readonly hpMax: number
        /** A negative amount heals. `by`: the player it's counted to. At 0 they're dead, on the death screen, till they respawn or are revived. */
        hurt(amount: number, e?: { by?: Player }): void
        heal(amount: number): void
        /** Up again at full health, where they are: a downed player picked up. */
        revive(): void

        /** Into what they carry: → how many didn't fit. Throws ITEM_UNDECLARED. */
        give(item: ItemName, count?: number): number
        /** Out of what they carry: → how many were taken, at most what they had. */
        take(item: ItemName, count?: number): number
        count(item: ItemName): number
        /** What's in their hand; null for nothing. */
        readonly held: { readonly item: ItemName; readonly count: number } | null
        /** What your mod shows them. */
        readonly ui: PlayerUi
        /** Their camera, taken for a shot of a film: a cutscene. */
        readonly camera: PlayerCamera
        /** The spells they may cast: one locked is refused them, its reason shown (mana spent, a silence). */
        readonly spells: {
            lock(item: ItemName, reason: string): void
            unlock(item: ItemName): void
        }
        /** What they wear now, by slot (null: nothing). */
        worn(): Readonly<Record<WearSlot, ItemName | null>>
        /** What your game makes of them (sprint 196), the engine applying each where it lives. */
        readonly stats: {
            /**
             * Set whole, each time any of it changes (your sum of their tree, gear, potions): `life` their most health
             * (default 20), `speed` × their walking (default 1), `dealt` × each element's harm they strike with,
             * `taken` × each element's harm struck at them (armour below 1, a weakness over; default 1 each), `crit` how much oftener a blow by hand is a critical
             * one than its weapon has it (`chance`, 0–1) and how much harder that lands (`harm`, added to its × 1.75).
             */
            set(s: PlayerStats): void
        }
    }

    type Element = "physical" | "cold" | "fire" | "storm"
    type PlayerStats = { life?: number; speed?: number; dealt?: Partial<Record<Element, number>>; taken?: Partial<Record<Element, number>>; crit?: { chance?: number; harm?: number } }

    /** Where the game lets a HUD piece sit; it lays out each anchor's pieces in mod load order. */
    type Anchor = "top-left" | "top" | "top-right" | "left" | "crosshair" | "right" | "bottom-left" | "bottom" | "bottom-right"

    /** The game's own HUD pieces, and their props. */
    interface StockPieces {
        "ui:counter": { label: string; value: number; unit?: string }
        /** value: 0–1, how full. */
        "ui:bar": { label: string; value: number }
        "ui:text": { text: string }
        "ui:list": { title?: string; rows: [string, string][] }
        "ui:summary": { title: string; rows: [string, string][]; button?: string }
    }

    /**
     * Your mod's own HUD pieces (view/hud/<name>.vue) and their props, as their `defineProps` say: terra
     * prepare writes them into your mod's types. Another mod's are its own.
     */
    interface ModPieces {}

    /** Your mod's own panels (view/<name>.vue): their props and what they ask for, from `defineProps` and `defineEmits`. */
    interface ModPanels {}

    /** A panel a player has open: `player.ui.open` returns it. */
    interface Panel<Events extends Record<string, unknown[]>> {
        /** Its props, all of them anew: it draws what it's sent. */
        update(props: object): void
        /** Closed: its `close` listeners hear it too. */
        close(): void
        /** What it asks for (its `defineEmits`), each with its arguments. Throw Refused to tell them why not. */
        on<E extends keyof Events & string>(event: E, fn: (...args: Events[E]) => unknown): Disposer
        /** It's closed, by the player (Esc, its ×) or by you. */
        on(event: "close", fn: () => unknown): Disposer
    }

    interface PlayerUi {
        /**
         * Show, change or (with null) take away a HUD piece: the game's (`ui:counter`) or your own
         * (`horde:points`, view/hud/points.vue). `at`: its anchor (default top-right); `as`: its name, when
         * you show one kind more than once. A piece never takes input.
         */
        hud<H extends keyof StockPieces>(piece: H, props: StockPieces[H] | null, opts?: { at?: Anchor; as?: string }): void
        hud<H extends keyof ModPieces>(piece: H, props: ModPieces[H] | null, opts?: { at?: Anchor; as?: string }): void
        /** A line over the game for a few seconds (default 3). */
        toast(text: string, opts?: { seconds?: number }): void
        /** Your game's own music, round and round in place of the game's playlist: one of your tracks ("horde:shredder": assets/music/shredder.mp3, or .ogg). null gives the playlist back. */
        music(track: string | null): void
        /** The game's own HUD pieces your game draws its own of, hidden for them: `{ health: false }` (its hearts). Left out, shown. */
        stock(shown: { health?: boolean; breath?: boolean; hotbar?: boolean; crosshair?: boolean }): void
        /**
         * Open one of your panels (view/<name>.vue) for them, centred in the game's frame with `title` over it.
         * It takes their mouse and keyboard while it's open; Esc closes it.
         */
        open<P extends keyof ModPanels>(
            panel: P,
            props: ModPanels[P] extends { props: infer Props } ? Props : never,
            /** frame: "game" (default) puts it in the game's panel, its title and Close; "bare" shows the view alone, floating (Esc closes it). */
            opts?: { title?: string; frame?: "game" | "bare" },
        ): Panel<ModPanels[P] extends { events: infer E extends Record<string, unknown[]> } ? E : {}>
    }

    /** Where a shot struck a player or a body. */
    type HitPart = "head" | "body" | "legs"

    interface PlayerEvents {
        /** `by`: a player who did it; `body`: a creature a mod holds; `part`: where a shot struck. */
        hurt: { readonly player: Player; readonly hp: number; readonly damage: number; readonly by?: Player; readonly body?: Body; readonly part?: HitPart }
        died: { readonly player: Player; readonly by?: Player; readonly body?: Body }
        /** A spell they cast (an item's spell, ItemDef.spell), as it went off: what a mod charges for it. */
        cast: { readonly player: Player; readonly item: ItemName }
        /** What they wear changed (sprint 196): all of it, by slot. */
        wear: { readonly player: Player; readonly worn: Readonly<Record<WearSlot, ItemName | null>> }
        /** One drunk from their hand (ItemDef.drink), gone (sprint 196). */
        drink: { readonly player: Player; readonly item: ItemName }
    }

    interface Players {
        on(event: "join" | "leave", fn: (player: Player) => unknown): Disposer
        on<E extends keyof PlayerEvents>(event: E, fn: (e: PlayerEvents[E]) => unknown): Disposer
        /** Everyone connected now. */
        list(): readonly Player[]
        /** Someone connected now, by account. */
        get(name: AccountName): Player | undefined
        /**
         * Whether the dead respawn when they choose (the default), or wait for your mod's `revive()`:
         * `respawning(false, "Out until the next round")` holds them, the reason on their death screen.
         * Not saved: say it at load.
         */
        respawning(on: true): void
        respawning(on: false, reason: string): void
    }

    /** A screen's key, as each player has it bound: the wiki's (G), the library's. */
    type GameKey = "wiki" | "library"

    interface Keys {
        /**
         * Take one of the game's keys: pressed, `fn` hears it, and the screen it opened doesn't. `label` says what
         * it does now. One mod a key; let go by the disposer. A handler that throws Refused tells the player why.
         */
        take(key: GameKey, e: { label: string }, fn: (player: Player) => unknown): Disposer
    }

    interface Time {
        /** Seconds of game time since the universe began. */
        readonly now: number
        /** In game time, for this run: gone if the server restarts. */
        after(d: Duration, fn: () => unknown): Disposer
        every(d: Duration, fn: () => unknown): Disposer
        wait(d: Duration): Promise<void>
        /**
         * Move the whole universe forward, every world together: the sky, the weather and the
         * rivers follow, and timers come due. At most 24 hours of game time at once. Resolves in
         * the first window past it. Blocks near players don't yet live through the time skipped.
         */
        skip(d: Duration): Promise<void>

        /** For labs and admins: hold the world still (physics, matter, timers). Mods still get windows, with no time passing. */
        pause(): void
        resume(): void
        readonly paused: boolean
        /** While paused: run this many server steps (default 1). Resolves once they have. Throws NOT_PAUSED. */
        step(ticks?: number): Promise<void>
        /** Game time per real second, 0.05–4. 1 is real time; ignored while paused. */
        rate: number

        /**
         * Something to happen later, kept across restarts: `name` is one of the schedules your mod.config.ts
         * declares, `data` what it carries (plain data). Comes due to the handler `on` registered for it.
         */
        schedule<K extends keyof DeclaredSchedules & string>(name: K, when: Duration, data: DeclaredSchedules[K]): void
        /** Handle a schedule when it comes due. Register it every load: a function can't be saved. One handler a name. */
        on<K extends keyof DeclaredSchedules & string>(name: K, fn: (data: DeclaredSchedules[K]) => unknown): Disposer
    }

    /** A schedule's name → its data, from mod.config.ts. */
    type DeclaredSchedules = ModDeclared extends { schedules: infer S } ? S : {}
    /** A store's shape, from mod.config.ts's `store`. */
    type DeclaredStore<K extends "universe" | "world"> = ModDeclared extends { store: { [P in K]: infer S } } ? S : {}

    /**
     * What a mod keeps, saved as it's written: plain data only (NOT_DATA otherwise). Async: it waits for
     * the universe to be running when called while mods load.
     */
    interface Store<S> {
        get<K extends keyof S & string>(key: K): Promise<S[K] | undefined>
        set<K extends keyof S & string>(key: K, value: S[K]): Promise<void>
        delete(key: keyof S & string): Promise<void>
        /** Read, change and write in one step: nothing else writes in between. */
        update<K extends keyof S & string>(key: K, fn: (old: S[K] | undefined) => S[K]): Promise<S[K]>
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

    /** A build as data (world.copy): its size, its blocks by name, each cell packed (base64). Plain data: a store keeps it. */
    interface Structure {
        readonly size: Vec3
        readonly palette: readonly (BlockName | "air")[]
        readonly cells: string
    }

    /** What a body's told to do; `breaks`: it strikes a block in its way until it gives.
     *  `pace`: how fast, of its top speed (default 0.9; most walk at about 0.15). */
    type BodyGoal = { breaks?: boolean; pace?: number }

    /** What's heard of a body. */
    interface BodyEvents {
        /** `part`: where a shot struck (the head takes most). */
        hurt: { readonly body: Body; readonly hp: number; readonly damage: number; readonly player?: Player; readonly part?: HitPart }
        died: { readonly body: Body; readonly player?: Player }
        broke: { readonly body: Body; readonly pos: Vec3; readonly block: BlockName }
    }

    /**
     * A creature a mod made or found: its species' body, walked by the engine. Left free it's its own
     * (its temper); a goal has it chase, go or hold, pathing round what it can't break. It outlives
     * its creature: `alive` turns false, and its verbs throw BODY_GONE.
     */
    interface Body {
        /** Its object's id: the same body each time it's found. */
        readonly id: number
        readonly world: string
        readonly species: BlockName
        readonly alive: boolean
        readonly position: Vec3
        readonly velocity: Vec3
        readonly hp: number
        readonly hpMax: number
        /** Its genes, by id: its species' own, with any it was spawned with over them. */
        genes(): Readonly<Record<string, number>>
        chase(player: Player, e?: BodyGoal): void
        go(pos: Vec3, e?: BodyGoal): void
        hold(): void
        /** Its own again: it wanders, and does what its temper does. */
        free(): void
        /** A negative amount heals. `by`: the player it's counted to. */
        hurt(amount: number, e?: { by?: Player }): void
        remove(): void
        on<E extends keyof BodyEvents>(event: E, fn: (e: BodyEvents[E]) => unknown): Disposer
    }

    interface Bodies {
        /**
         * One of a species (content.creatures), standing at a place. Genes out of their range are kept to it.
         * `hp`: its health when full, over what its size gives (a boss; 1–65535, a player has 20).
         * `seed`: which one of them it is, and what it does by chance: the same animal again. Default any. Throws SPECIES_UNKNOWN, NOT_MADE.
         */
        spawn(species: BlockName, pos: Vec3, e?: { genes?: Record<string, number>; hp?: number; seed?: number }): Body
        /** The creatures within `radius` m (at most 128). */
        near(pos: Vec3, radius: number): readonly Body[]
        /** Any body's events: those a mod spawned or found. */
        on<E extends keyof BodyEvents>(event: E, fn: (e: BodyEvents[E]) => unknown): Disposer
    }

    /** A substance, as the matter's table has it. */
    interface Substance {
        readonly id: string
        readonly name: string
        readonly formula: string
        /** g/mol */
        readonly molarMass: number
        /** K at 1 atm; null where it doesn't boil there. */
        readonly boil: number | null
        /** kg/m³, as a solid */
        readonly density: number
        /** J/(kg·K) */
        readonly heatCapacity: number
    }

    /**
     * What the blocks are doing. You never spread fire or move water: the engine does, simulating them. You
     * add heat or matter, and the universe does the rest.
     */
    interface WorldMatter {
        /** K */
        temperature(pos: Vec3): number
        /** Heat in (positive) or out (negative), J. */
        heat(pos: Vec3, joules: number): void
        /** A temperature outright (0–4000 K), whatever it takes. Doesn't conserve. */
        setTemperature(pos: Vec3, kelvin: number): void
        /** Lit, if there's anything to burn and air to burn it in. */
        ignite(pos: Vec3): void
        /** Matter added to a block's open space, kg (default 293 K). Doesn't conserve. Throws SUBSTANCE_UNKNOWN. */
        put(pos: Vec3, substance: string, kg: number, e?: { kelvin?: number }): void
    }

    /** The weather at a place, now. */
    interface WeatherReading {
        /** K */
        readonly temperature: number
        /** 0–1 */
        readonly humidity: number
        /** mm/h */
        readonly precipitation: number
        readonly snow: boolean
        /** m/s, east and north */
        readonly wind: readonly [number, number]
        /** Pa */
        readonly pressure: number
    }

    /** A planet of the game: its calendar, its land, its blocks and matter, its bodies, its weather and what it keeps. */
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
        /**
         * Where one stands at a latitude and longitude of this planet (degrees), or on the nearest land to it: a place
         * by where it is on the globe, the same in every run of its code, as x and z aren't. Throws NOT_PLACED.
         */
        near(latitude: number, longitude: number): Vec3
        /** Effects (content.effects) played here: smoke over a camp, a burst of coin. */
        readonly effects: {
            /**
             * Played at `at` (blocks), going `dir` (default up); `on`: held by a body, `at` its offset, going where it
             * goes. A looping effect plays till it's stopped (and every one stops when the mods start again).
             */
            play(effect: string, at: Vec3, e?: { dir?: Vec3; on?: Body }): { stop(): void }
        }
        /** What your mod keeps for this world (mod.config.ts's `store.world`). */
        readonly store: Store<DeclaredStore<"world">>
        /** Its creatures, as mods make and drive them. */
        readonly bodies: Bodies
        readonly matter: WorldMatter
        readonly weather: {
            /** Now, here; null where the world has no weather (a flat world, a seam). */
            at(pos: Vec3): WeatherReading | null
        }
        /** One of a mod's sounds ("hello:door": its assets/sounds/door.ogg), heard from a place. Throws ASSET_MISSING. */
        sound(name: string, pos: Vec3, e?: { gain?: number; distance?: number }): void
        /**
         * Something to do at a place: a player in reach looking at `area` is shown "Hold F: text · cost";
         * holding F for `hold` seconds (default 0), still looking, calls `fn` once. Throwing Refused
         * shows them why. Areas follow the blocks' rules (WRONG_WORLD).
         */
        prompt(area: Area, e: { text: string; cost?: string | number; hold?: number }, fn: (player: Player) => unknown): { remove(): void }

        // Blocks. A place on another world throws WRONG_WORLD; land nobody has been to isn't made yet
        // (NOT_MADE) until `load` has it made; an area is at most 64³ (AREA_TOO_LARGE). Building
        // (set, fill, replace) makes and unmakes matter: for arenas, admin tools and set-ups.

        /** The block at a place: its name, or "air". */
        get(pos: Vec3): BlockName | "air"
        /** Shaped as `form` (a slab, stairs facing east), or whole. */
        set(pos: Vec3, block: BlockName | "air", form?: Form): void
        fill(area: Area, block: BlockName | "air", form?: Form): void
        /**
         * A shape laid into the world, its origin at `at`'s least corner: every node it fills some of becomes the
         * block it's made of (art.block; `block` for parts of no block), cut to the sixteenths it fills. A node is
         * one block: where blocks meet inside one, the one filling more of it wins. Arches, cornices, stairs, panes.
         */
        lay(shape: Shape, at: Vec3, e?: { block?: BlockName }): void
        /**
         * An area's blocks as data (at most 64³): keep it in a store, and paste it back to reset an arena or
         * lay a map down. Blocks and their orientation; not their matter, nor what's standing there.
         */
        copy(area: Area): Structure
        /** Its least corner at `at`. `air: "keep"` leaves what's there where it has air. Turning one isn't wired yet. */
        paste(structure: Structure, at: Vec3, e?: { air?: "keep" | "replace" }): void
        /** What's `from` in the area becomes `to`. */
        replace(area: Area, from: BlockName | "air", to: BlockName | "air"): void
        /** Every place in an area holding a block. */
        find(area: Area, block: BlockName | "air"): readonly Vec3[]
        /** Have the land over an area made, if nobody has been there. Resolves once it is (NOT_MADE after a minute). */
        load(area: Area): Promise<void>
        /** Its scenes: `world.scenes.place("horde:town", at)`, at its ground's south-west corner. Throws SCENE_UNKNOWN. */
        readonly scenes: { place(name: SceneName, at: Vec3): PlacedScene }

        /**
         * Hold players to a rule in an area: who may break and who may place there (unsaid: nobody), and
         * the reason they're shown when they can't. Held by the engine, so a dig never waits on a mod. It
         * holds players only: a blast or a falling block goes where it goes.
         */
        guard(area: Area, rule: GuardRule): Disposer

        /** A block placed or broken on this world: after the fact. To stop one, guard the area. */
        on(event: "placed" | "broken", fn: (e: BlockEvent) => unknown): Disposer
    }

    /** An area of blocks, both corners included. */
    interface Area {
        readonly min: Vec3
        readonly max: Vec3
    }

    /** Who may: anyone, nobody, or whoever holds a permission. */
    type Allow = "anyone" | "nobody" | PermissionName

    interface GuardRule {
        break?: Allow
        place?: Allow
        /** Shown to a player stopped by it. */
        reason: string
    }

    interface BlockEvent {
        readonly world: World
        readonly pos: Vec3
        readonly block: BlockName
        /** Who did it; undefined when nobody did (it fell, a blast). */
        readonly player?: Player
    }

    interface Worlds {
        /** A world by name: each a body of the system ("home", "moon"), or "world" where the world isn't a planet. Throws WORLD_UNKNOWN. */
        get(name: string): World
        list(): readonly World[]
        /** A block placed or broken on any world. */
        on(event: "placed" | "broken", fn: (e: BlockEvent) => unknown): Disposer
        /**
         * Whether creatures are found wild about players, by their species' lands and the dark, in every
         * world: on unless a mod says otherwise (a game whose creatures are its own: `wild(false)`). Those
         * already about stay. Not saved: say it at load.
         */
        wild(on: boolean): void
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
        readonly worlds: Worlds
        readonly players: Players
        /** What players type in chat. */
        readonly commands: Commands
        /** The game's keys, taken for what your game does: its G (the wiki's key) a shop, say. */
        readonly keys: Keys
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
        /** What it keeps for the whole universe (mod.config.ts's `store.universe`). */
        readonly store: Store<DeclaredStore<"universe">>
    }

    /** This mod: who it is, and what the server chose for it. In each mod's code, its own. */
    const mod: ModApi
}
