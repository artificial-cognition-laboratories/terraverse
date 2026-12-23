// Every number Delve is balanced by, in one table: change the game's feel here, nowhere else.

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
    loadout: [["tools:iron_shortsword", 1], ["magic:rimecleaver", 1]] as readonly [ItemName, number][],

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
                name: "the Fringe", from: 34, atOnce: 4,
                kinds: [
                    { species: "fauna:zombie", weight: 2, xp: 12, coins: [1, 4] },
                    { species: "fauna:rimeling", weight: 2, xp: 10, coins: [1, 3] },
                    { species: "fauna:frozen_thrall", weight: 1, xp: 16, coins: [2, 5] },
                ],
            },
            {
                name: "the Barrows", from: 160, atOnce: 6,
                kinds: [
                    { species: "fauna:zombie", weight: 2, xp: 12, coins: [1, 4] },
                    { species: "fauna:skeleton", weight: 2, xp: 22, coins: [3, 8] },
                    { species: "fauna:ghoul", weight: 1, xp: 30, coins: [4, 10] },
                    { species: "fauna:frozen_thrall", weight: 2, xp: 16, coins: [2, 5] },
                    { species: "fauna:ice_bear", weight: 1, xp: 40, coins: [5, 12] },
                ],
            },
            {
                name: "the Deepwild", from: 300, atOnce: 7,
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
    /** The flasks on the belt, beside life: what each fills, and how many draughts it holds. */
    flasks: [
        { id: "life", name: "Life flask", fills: "life", most: 3 },
        { id: "mana", name: "Mana flask", fills: "mana", most: 3 },
    ] as const,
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
    ] as const,

    /** The forge's wares, for coin. */
    wares: [
        { id: "tools:iron_longsword", name: "Iron longsword", cost: 40 },
        { id: "magic:rimecleaver", name: "Rimecleaver", cost: 120 },
        { id: "magic:emberwake", name: "Emberwake", cost: 180 },
        { id: "magic:ashbringer", name: "Ashbringer", cost: 220 },
        { id: "magic:shard_of_the_glacier", name: "Shard of the Glacier", cost: 300 },
        { id: "magic:tome_of_cinders", name: "Tome of Cinders", cost: 560 },
        { id: "magic:staff_of_the_long_winter", name: "Staff of the Long Winter", cost: 260 },
        { id: "magic:stormcaller", name: "Stormcaller", cost: 420 },
        { id: "magic:heart_of_the_falling_star", name: "Heart of the Falling Star", cost: 900 },
    ] as readonly { id: ItemName; name: string; cost: number }[],
} as const
