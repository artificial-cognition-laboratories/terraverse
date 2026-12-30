// Every number Holdout is balanced by, in one table: change the game's feel here, nowhere else.
import type { MapName } from "./arena"

export const RULES = {
    /** The map played (arena/index.ts's MAPS). */
    map: "farm" as MapName,
    /** What each player holds at the start of a match, and again when they stand back up. */
    loadout: [["arms:m1911", 1], ["arms:combat_knife", 1], ["arms:45_acp", 56], ["arms:mk2", 2]] as readonly [ItemName, number][],
    /** s the summary shows before a new match */
    nextMatch: 10,
    price: { door: 750 },
    /** Points for a hit, a kill, a kill by the head, a board put back. */
    pay: { hit: 10, kill: 50, headshot: 80, board: 10 },
    /** Boards a player is paid for each round; more are free. */
    boardsARound: 8,
    /** What the wall sells: each gun once, and its rounds after that. */
    wall: [
        { gun: "arms:kar98k", name: "Karabiner 98k", cost: 200, round: "arms:792_mauser", rounds: 50 },
        { gun: "arms:m1_carbine", name: "M1 Carbine", cost: 600, round: "arms:30_carbine", rounds: 120 },
        { gun: "arms:m1897", name: "M1897 trench gun", cost: 1000, round: "arms:12_gauge", rounds: 54 },
        { gun: "arms:mp40", name: "MP 40", cost: 1000, round: "arms:9mm", rounds: 192 },
        { gun: "arms:thompson", name: "Thompson", cost: 1200, round: "arms:45_acp", rounds: 200 },
    ],
    /** The Crate: one of these, and nobody says which. `weight`: how often, against the others. */
    crate: {
        cost: 950,
        guns: [
            { gun: "arms:ak47", name: "AK-47", weight: 4, round: "arms:762x39", rounds: 180 },
            { gun: "arms:model_29", name: "Model 29", weight: 4, round: "arms:44_magnum", rounds: 72 },
            { gun: "arms:spas12", name: "SPAS-12", weight: 3, round: "arms:12_gauge", rounds: 56 },
            { gun: "arms:mg42", name: "MG 42", weight: 3, round: "arms:792_mauser", rounds: 300 },
            { gun: "arms:p90", name: "P90", weight: 3, round: "arms:57x28", rounds: 250 },
            { gun: "arms:stg44", name: "StG 44", weight: 3, round: "arms:792_kurz", rounds: 180 },
            { gun: "arms:rpg7", name: "RPG-7", weight: 2, round: "arms:pg7", rounds: 10 },
            { gun: "arms:m2_flamethrower", name: "M2 flamethrower", weight: 1, round: "arms:flame_fuel", rounds: 480 },
            { gun: "arms:m134", name: "M134 minigun", weight: 1, round: "arms:762_nato", rounds: 1500 },
        ],
    },
    horde: {
        first: 6, more: 3, // zombies in round n: first + more × (n − 1)
        atOnce: 12,        // the most alive at once
        every: 1.5,        // s between one coming and the next
        breather: 15,      // s between rounds
        retarget: 3,       // s: how often each looks again for the nearest
        ghoulsFrom: 4,     // the round ghouls start coming in, a few of them
    },
} as const
