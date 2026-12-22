export default defineMod({
    title: "Horde",
    store: {
        // where the yard stands: built there the first time, and at every match after
        universe: {} as { arena: { world: string; at: Vec3 } }, // where the arena's start stands, kept
    },
})
