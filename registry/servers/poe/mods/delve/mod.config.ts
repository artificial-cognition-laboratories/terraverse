type Hero = { xp: number; coins: number; tree: readonly string[] }

export default defineMod({
    title: "Delve",
    store: {
        universe: {} as {
            /** Where the town stands: found at the first player's spawn, kept from then on. */
            town: { world: string; at: Vec3 }
            /** Each player's level and purse, by account: kept between visits. */
            heroes: Record<string, Hero>
            /** The camps, sited once with the town: where, which ring, and whether the town holds it. */
            camps: { name: string; ring: string; at: Vec3; layout: number; claimed: boolean }[]
        },
    },
})
