// Holdout: our first game beyond survival, a round-based undead siege. Small enough to play
// alone, and built only on the public mod API, so whatever it can't say yet is the API's next
// step (README.md). The rules are the local mod in mods/horde.
export default defineServer({
    title: "Holdout",

    // The star system, as a world code: every planet in it is a world here. Fixed once
    // the universe is made: a different system is a different universe.
    system: "TF28.aHZlZGs5d2Y.BAKAqoCAAWZAgICAgICAgICCVQ",

    // not the system's planets: a disc of rolling land, small enough to know, nothing past
    // its edge but a fall
    world: { shape: "disc", size: 256, land: "noise" },

    // a siege: mortal, and nothing built but what the yard sells
    rules: {
        damage: true,
        creative: false,
        // always the evening: the light going, never gone (the sun sets at 18 on a disc)
        hour: 17,
    },

    access: {
        join: "friends",
    },
})
