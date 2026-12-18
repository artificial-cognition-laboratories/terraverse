// Holdout: our first game beyond survival, a round-based undead siege. Small enough to play
// alone, and built only on the public mod API, so whatever it can't say yet is the API's next
// step (README.md). The rules are the local mod in mods/horde.
export default defineServer({
    title: "Holdout",

    // The star system, as a world code: every planet in it is a world here. Fixed once
    // the universe is made: a different system is a different universe.
    system: "TF28.aHZlZGs5d2Y.BAKAqoCAAWZAgICAgICAgICCVQ",

    access: {
        join: "friends",
    },
})
