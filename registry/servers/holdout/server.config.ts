// Holdout: our first game beyond survival, a round-based undead siege. Small enough to play
// alone, and built only on the public mod API, so whatever it can't say yet is the API's next
// step (README.md). The rules are the local mod in mods/horde.
export default defineServer({
    title: "Holdout",

    // The star system, as a world code: every planet in it is a world here. Fixed once
    // the universe is made: a different system is a different universe.
    system: "TF30.aHZlZGs5d2Y.BAKAqoCAAWZAgICAgICAgICCVQ",

    // not the system's planets: a disc of level ground to build the map on, small enough to
    // know, nothing past its edge but a fall
    world: { shape: "disc", size: 256, relief: "flat" },

    // a siege: mortal, and nothing built but what the yard sells
    rules: {
        damage: true,
        creative: false,
        // always the evening: the sun low, half an hour before it sets (at 18 on a disc), long shadows, the
        // lamps and fires lit
        hour: 17.5,
    },

    access: {
        join: "friends",
    },
})
