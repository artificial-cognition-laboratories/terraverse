// Every number Holdout is balanced by, in one table: change the game's feel here, nowhere else.
import type { MapName } from "./arena"

export const RULES = {
    /** The map played (arena/index.ts's MAPS). */
    map: "farm" as MapName,
    /** What each player holds at the start of a match, and again when they stand back up. */
    loadout: [["arms:pistol", 1], ["arms:pistol_round", 60]] as readonly [ItemName, number][],
    /** s the summary shows before a new match */
    nextMatch: 10,
    price: { door: 750 },
    /** Points for a hit, a kill, a kill by the head, a board put back. */
    pay: { hit: 10, kill: 50, headshot: 80, board: 10 },
    /** Boards a player is paid for each round; more are free. */
    boardsARound: 8,
    /** What the Store's wall sells. */
    wares: [
        { id: "shotgun", name: "Shotgun", cost: 1000 },
        { id: "shells", name: "Shells ×24", cost: 500 },
    ],
    horde: {
        first: 6, more: 3, // zombies in round n: first + more × (n − 1)
        atOnce: 12,        // the most alive at once
        every: 1.5,        // s between one coming and the next
        breather: 15,      // s between rounds
        retarget: 3,       // s: how often each looks again for the nearest
        ghoulsFrom: 4,     // the round ghouls start coming in, a few of them
    },
} as const
