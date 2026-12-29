import table from "./creatures.json"

type Drops = NonNullable<CreatureDef["drops"]>
type Left = "hide" | "fur" | "wool" | "feather" | "bone" | "horn"
const some = (what: Left, least: number, most: number, chance?: number): Drops[number] =>
    ({ item: `fauna:${what}`, count: [least, most], ...(chance === undefined ? {} : { chance: chance }) })

// By its size: what a fowl, a hare, a deer or an ox has on it
const small = { fur: [some("fur", 1, 1), some("bone", 1, 1, 0.5)], bird: [some("feather", 1, 3), some("bone", 1, 1, 0.3)] }
const large = [some("hide", 2, 4), some("bone", 2, 4)]
const horned = [...large, some("horn", 2, 2)]
const dead = [some("bone", 1, 3)]

/**
 * What each creature leaves where it dies. Here and not in creatures.json, which is the lab's (a body, its temper and
 * where it lives). Every one's said, a few that leave nothing too, so one added to the lab's table is asked about here.
 */
export const DROPS: Record<keyof typeof table.creatures, Drops> = {
    bear: [some("fur", 3, 5), some("bone", 2, 4)],
    ice_bear: [some("fur", 4, 6), some("bone", 2, 4)],
    wolf: [some("fur", 1, 2), some("bone", 1, 2)],
    fox: small.fur,
    rabbit: small.fur,
    squirrel: [some("fur", 1, 1)],
    boar: [some("hide", 1, 2), some("bone", 1, 3)],
    pig: [some("hide", 1, 2), some("bone", 1, 2)],
    deer: [some("hide", 1, 3), some("bone", 1, 3)],
    elk: large,
    horse: large,
    camel: large,
    cow: horned,
    goat: [some("hide", 1, 2), some("bone", 1, 2), some("horn", 2, 2)],
    ibex: [some("hide", 1, 2), some("bone", 1, 2), some("horn", 2, 2)],
    sheep: [some("wool", 2, 4), some("hide", 1, 1), some("bone", 1, 2)],
    crocodile: [some("hide", 2, 4), some("bone", 1, 3)],
    tuskbreaker: [some("hide", 6, 10), some("bone", 4, 8), some("horn", 2, 2)],
    chicken: small.bird,
    crow: small.bird,
    duck: small.bird,
    eagle: small.bird,
    gull: small.bird,
    heron: small.bird,
    owl: small.bird,
    owl2: small.bird,
    finch: [some("feather", 1, 1)],
    roc: [some("feather", 8, 16), some("bone", 4, 8)],
    lizard: [],
    newt: [],
    frog: [],
    tortoise: [some("bone", 1, 2)],
    zombie: dead,
    ghoul: dead,
    brute: [some("bone", 2, 5)],
    skeleton: [some("bone", 2, 4)],
    frozen_thrall: dead,
    avalanche_troll: [some("hide", 2, 4), some("bone", 3, 6)],
    frost_giant: [some("bone", 6, 12)],
    glacier_golem: [], // (ice, all through)
    ice_warden: [],
    rimeling: [],
}

/** What shears take, and leave it alive to grow again. */
export const FLEECES: Partial<Record<string, Pick<CreatureDef, "fleece">>> = {
    sheep: { fleece: { item: "fauna:wool", count: [2, 4], days: 2 } },
}
