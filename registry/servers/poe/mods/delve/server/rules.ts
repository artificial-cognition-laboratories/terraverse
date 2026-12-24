// Every number Delve is balanced by, in one table: change the game's feel here, nowhere else.

/** A ring's camps: how many, between which distances out, what guards them and what they pay. */
export type CampRing = {
    count: number; from: number; to: number
    guards: { species: string; n: number }[]
    chief: { species: string; title: string; genes: Record<string, number>; hp: number }
    xp: number; coins: readonly [number, number]
    /** Armour pieces of each set and potions, given at the chest (once armour and potions exist; till then, coin). */
    loot: Record<string, number>
}

/** A ring of the wilds: from `from` m out from the town's middle, what's found there and what it pays. */
export type Ring = {
    name: string
    from: number
    /** Each kind found, and how often against the others. */
    kinds: readonly { species: BlockName; weight: number; xp: number; coins: readonly [number, number] }[]
    /** The most of ours about one player at once here. */
    atOnce: number
}

export const RULES = {
    /** For building the game, not playing it: every hero's given an egg of each here at join, to hatch and look at.
     *  TEMP(2026-12-23): off before Delve is played for real. */
    dev: {
        eggs: [
            "fauna:ice_warden_egg", "fauna:frost_giant_egg", "fauna:glacier_golem_egg", "fauna:avalanche_troll_egg",
            "fauna:tuskbreaker_egg", "fauna:roc_egg", "fauna:ice_bear_egg", "fauna:frozen_thrall_egg", "fauna:rimeling_egg",
        ] as ItemName[],
    },

    /** What a new hero holds; given again if they've lost it. */
    loadout: [["tools:iron_shortsword", 1], ["magic:rimecleaver", 1], ["delve:life_potion", 3]] as readonly [ItemName, number][],

    /** XP to go from level n to n + 1: base × n^growth. */
    levels: { base: 60, growth: 1.4, top: 50 },
    /** Of their coins, the share a hero drops when they die (lost: picked up by nobody, yet). */
    deathToll: 0.1,

    town: {
        /** m round its middle where nothing hostile comes. */
        safe: 34, // just past its wall (24 m out): step through a gate and you're in the Fringe
    },

    wilds: {
        /** s between one look about each player and the next. */
        every: 2,
        /** m from the player a new one stands: out of sight's edge, not in their face. */
        near: 26,
        far: 44,
        /** Ours further than this from every player are taken away. */
        gone: 110,
        /** s between one sending each after the nearest player and the next. */
        retarget: 3,
        /** Rings, inmost first: each holds from its `from` to the next one's. */
        rings: [
            {
                name: "the Fringe", from: 34, atOnce: 2, // wanderers on the roads: the fights chosen are at camps
                kinds: [
                    { species: "fauna:zombie", weight: 2, xp: 12, coins: [1, 4] },
                    { species: "fauna:rimeling", weight: 2, xp: 10, coins: [1, 3] },
                    { species: "fauna:frozen_thrall", weight: 1, xp: 16, coins: [2, 5] },
                ],
            },
            {
                name: "the Barrows", from: 160, atOnce: 3,
                kinds: [
                    { species: "fauna:zombie", weight: 2, xp: 12, coins: [1, 4] },
                    { species: "fauna:skeleton", weight: 2, xp: 22, coins: [3, 8] },
                    { species: "fauna:ghoul", weight: 1, xp: 30, coins: [4, 10] },
                    { species: "fauna:frozen_thrall", weight: 2, xp: 16, coins: [2, 5] },
                    { species: "fauna:ice_bear", weight: 1, xp: 40, coins: [5, 12] },
                ],
            },
            {
                name: "the Deepwild", from: 300, atOnce: 4,
                kinds: [
                    { species: "fauna:ghoul", weight: 3, xp: 30, coins: [4, 10] },
                    { species: "fauna:skeleton", weight: 2, xp: 22, coins: [3, 8] },
                    { species: "fauna:brute", weight: 1, xp: 70, coins: [12, 25] },
                    { species: "fauna:avalanche_troll", weight: 1, xp: 140, coins: [25, 45] },
                    { species: "fauna:tuskbreaker", weight: 1, xp: 160, coins: [30, 50] },
                    { species: "fauna:glacier_golem", weight: 0.5, xp: 220, coins: [40, 70] },
                ],
            },
        ] satisfies Ring[],
    },

    /** A hero's build (sprint 196): life at level 1 and each level more; the most of any harm armour or a
     * resistance turns aside. */
    build: { life: 40, lifePerLevel: 4, cap: 0.75 },

    /** Armour (sprint 196): % of physical harm a whole set turns aside (summed with the tree's, capped by build.cap),
     * and each slot's share of it. */
    armour: {
        sets: { leather: 24, bronze: 40, iron: 56 },
        /** Coin for a whole set at the armourer's (a piece its slot's share of it, × 4: armour is dear). */
        cost: { leather: 30, bronze: 90, iron: 220 },
        slots: { head: 0.2, chest: 0.4, legs: 0.25, feet: 0.15 },
    },

    /** Potions (sprint 196): drunk from the hand, each for its seconds: life or mana back over them, or a grant. */
    potions: {
        /** Coin each at the apothecary's. */
        cost: { life: 8, mana: 8, haste: 25, frost: 30, fire: 30, might: 40 },
        kinds: {
            life: { name: "Life potion", says: "life back", colour: ["#4a0810", "#8a1420", "#c42030", "#e85060"], seconds: 3, life: 30, mana: 0, grant: {} },
            mana: { name: "Mana potion", says: "mana back", colour: ["#08204a", "#14408a", "#2060c4", "#5090e8"], seconds: 3, life: 0, mana: 40, grant: {} },
            haste: { name: "Haste potion", says: "+25% speed", colour: ["#1a3a10", "#2e6a1c", "#4aa030", "#80d060"], seconds: 20, life: 0, mana: 0, grant: { speedPct: 25 } },
            frost: { name: "Frost ward", says: "+50% cold resistance", colour: ["#10304a", "#2a6a8a", "#60b0d0", "#b0e8f8"], seconds: 30, life: 0, mana: 0, grant: { coldRes: 50 } },
            fire: { name: "Fire ward", says: "+50% fire resistance", colour: ["#4a1a08", "#8a3a10", "#d06a20", "#f0a050"], seconds: 30, life: 0, mana: 0, grant: { fireRes: 50 } },
            might: { name: "Potion of might", says: "+30% damage", colour: ["#3a1a3a", "#6a2a6a", "#a040a0", "#d080d0"], seconds: 20, life: 0, mana: 0, grant: { physicalPct: 30, spellPct: 30 } },
        },
    },

    /** Imbuing (sprint 196): the forge sets a plain sword with an element, for coin: what each adds a blow. */
    imbue: {
        fire: { name: "Flaming", harm: 4, aura: "magic:embers", cost: 150 },
        storm: { name: "Charged", harm: 3, aura: "magic:crackle", cost: 150 },
        cold: { name: "Rimed", harm: 3, aura: "magic:frost_mist", cost: 120 },
    },

    /** Camps (sprint 196): raided for their chest, claimed for the town. Placed once per world, kept. */
    camps: {
        /** m between one camp's middle and the next's, and from the Warden's lair. */
        apart: 90,
        /** m a camp's ground may rise or fall across it and still be sited there. */
        level: 4,
        /** m from a camp a hero wakes it: its guards stood and set, waiting. */
        wake: 70,
        /** m from a camp its guards come for a hero (or sooner, if one's hurt). */
        alarm: 26,
        /** m from a camp a guard that's chased too far goes back. */
        leash: 60,
        /** s an unclaimed camp, cleared but its chest unopened, keeps its dead dead (then stands again). */
        regroup: 240,
        /** By ring (the wilds' names): how many camps, their guards, the chief and what the chest holds. */
        rings: {
            "the Fringe": {
                count: 3, from: 70, to: 150,
                guards: [{ species: "fauna:rimeling", n: 3 }, { species: "fauna:frozen_thrall", n: 2 }],
                chief: { species: "fauna:frozen_thrall", title: "Thrall-chief", genes: { height: 2.6 }, hp: 90 },
                xp: 90, coins: [30, 50], loot: { leather: 1, potions: 2 },
            },
            "the Barrows": {
                count: 3, from: 185, to: 285,
                guards: [{ species: "fauna:skeleton", n: 3 }, { species: "fauna:frozen_thrall", n: 2 }, { species: "fauna:ghoul", n: 1 }],
                chief: { species: "fauna:ice_bear", title: "Old Rimeback", genes: {}, hp: 220 },
                xp: 260, coins: [80, 120], loot: { bronze: 1, potions: 3 },
            },
            "the Deepwild": {
                count: 3, from: 325, to: 470,
                guards: [{ species: "fauna:ghoul", n: 3 }, { species: "fauna:skeleton", n: 2 }, { species: "fauna:brute", n: 1 }],
                chief: { species: "fauna:avalanche_troll", title: "Troll-king", genes: { height: 8 }, hp: 500 },
                xp: 700, coins: [200, 300], loot: { iron: 1, potions: 4 },
            },
        } as Record<string, CampRing>,
        /** Camp names: first half and second, picked by each camp's place. */
        names: [["Frost", "Rime", "Ash", "Bone", "Grey", "Hollow", "Wolf", "Cold", "Black", "Shiver"],
            ["claw", "hold", "fang", "watch", "pit", "fire", "barrow", "stead", "cairn", "ward"]],
    },

    boss: {
        name: "The Warden",
        /** Ice-crusted plate and a red tabard, 4.5 m (faunagen's ice_warden; its halberd and lantern wait on attachments). */
        species: "fauna:ice_warden" as BlockName,
        genes: {} as Record<string, number>,
        hp: 400,
        /** Its lair: this far out from the town's middle, toward the east. */
        out: 420,
        /** m from the lair a player sees its bar, and it wakes. */
        sight: 48,
        /** s after it falls before it stands in its lair again. */
        returns: 300,
        xp: 600,
        coins: [150, 220] as readonly [number, number],
    },

    /** Mana: base, and more each level; what comes back each second. */
    mana: { base: 40, perLevel: 6, regen: 3 },
    /** The spells the HUD has a slot for, by the item that casts each, its look, and what it costs. */
    spells: [
        { id: "magic:rimecleaver", name: "Ice Shard", tone: "cold", cost: 6 },
        { id: "magic:emberwake", name: "Fireball", tone: "fire", cost: 8 },
        { id: "magic:staff_of_the_long_winter", name: "Frost Nova", tone: "cold", cost: 14 },
        { id: "magic:stormcaller", name: "Arc", tone: "storm", cost: 12 },
        { id: "magic:shard_of_the_glacier", name: "Ice Spikes", tone: "cold", cost: 16 },
        { id: "magic:ashbringer", name: "Flame Slam", tone: "fire", cost: 14 },
        { id: "magic:tome_of_cinders", name: "Cinder Storm", tone: "fire", cost: 26 },
        { id: "magic:heart_of_the_falling_star", name: "Meteor", tone: "fire", cost: 30 },
        { id: "magic:wand_of_needles", name: "Needles", tone: "cold", cost: 2 },
        { id: "magic:ember_fan", name: "Ember Fan", tone: "fire", cost: 16 },
        { id: "magic:rod_of_seekers", name: "Seekers", tone: "storm", cost: 14 },
        { id: "magic:glacial_lance", name: "Lance", tone: "cold", cost: 12 },
    ] as const,

    /** The forge's wares, for coin. */
    wares: [
        { id: "tools:iron_longsword", name: "Iron longsword", says: "longer reach, harder blows", cost: 40, section: "Blades" },
        { id: "magic:rimecleaver", name: "Rimecleaver", says: "ice shards, quick", cost: 120, section: "Spells" },
        { id: "magic:emberwake", name: "Emberwake", says: "a fireball", cost: 180, section: "Spells" },
        { id: "magic:ashbringer", name: "Ashbringer", says: "a slam of flame", cost: 220, section: "Spells" },
        { id: "magic:shard_of_the_glacier", name: "Shard of the Glacier", says: "a line of ice spikes", cost: 300, section: "Spells" },
        { id: "magic:tome_of_cinders", name: "Tome of Cinders", says: "a rain of cinders", cost: 560, section: "Spells" },
        { id: "magic:staff_of_the_long_winter", name: "Staff of the Long Winter", says: "a frost nova", cost: 260, section: "Spells" },
        { id: "magic:stormcaller", name: "Stormcaller", says: "chain lightning", cost: 420, section: "Spells" },
        { id: "magic:heart_of_the_falling_star", name: "Heart of the Falling Star", says: "a falling star", cost: 900, section: "Spells" },
        { id: "magic:wand_of_needles", name: "Wand of Needles", says: "frost as fast as you click", cost: 160, section: "Spells" },
        { id: "magic:ember_fan", name: "Ember Fan", says: "five fireballs in a fan", cost: 280, section: "Spells" },
        { id: "magic:rod_of_seekers", name: "Rod of Seekers", says: "three orbs that hunt", cost: 380, section: "Spells" },
        { id: "magic:glacial_lance", name: "Glacial Lance", says: "pierces five in a line", cost: 340, section: "Spells" },
    ] as readonly { id: ItemName; name: string; says: string; cost: number; section: string }[],
} as const
