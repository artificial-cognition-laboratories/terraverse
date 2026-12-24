// Delve (working title): a hunting game in the Path of Exile vein, on a disc a kilometre across. A town at the
// middle with its forge; wilds round it that get meaner the further out you go; the Warden in its lair. Coin and
// levels from what you kill, spent at the forge (game.md). Built only on the public mod API, as Holdout is: the
// rules are the local mod in mods/delve.
export default defineServer({
    title: "Delve",

    // The star system, as a world code. Fixed once the universe is made: a different system is a different universe.
    system: "TF30.aHZlZGs5d2Y.BAKAqoCAAWZAgICAgICAgICCVQ",

    // not the system's planets: a kilometre of the home planet's own land, cut out as a disc, the town at its
    // middle. Chosen on its biome map (terragen's render tool): temperate grassland and woods on its western
    // continent, high ground to the north.
    world: { shape: "disc", size: 1024, at: [15, -20] },

    // mortal; the land is the map, so nothing is built or broken but what the game does
    rules: {
        damage: true,
        creative: false,
        // the afternoon: light to hunt by
        hour: 8, // held there: always morning over the wilds
    },

    access: {
        join: "friends",
    },
})
