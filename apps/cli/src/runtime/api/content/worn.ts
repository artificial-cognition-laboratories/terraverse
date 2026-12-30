/** The slots of what a player wears, in the order the engine keeps them (worn::SLOTS). */
export const WEAR_SLOTS = ["head", "chest", "legs", "feet", "hands"] as const
export type WearSlot = (typeof WEAR_SLOTS)[number]
