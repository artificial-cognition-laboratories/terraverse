// Survival: the main game Terraverse provides. A whole star system to live in, from the stone age
// up: mortal, nothing given, everything made. Next to no content of its own yet; it runs the
// official mods, and grows into the game (README.md).
export default defineServer({
    title: "Survival",

    // The star system, as a world code: every planet in it is a world here. Fixed once
    // the universe is made: a different system is a different universe.
    system: "TF28.cTNyM2ZwZDg.BAKAqoCAAWZAgICAgICAgICCVQ",

    rules: {
        damage: true,
        creative: false,
    },

    access: {
        join: "friends",
    },
})
