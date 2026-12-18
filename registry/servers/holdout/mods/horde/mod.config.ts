export default defineMod({
    title: "Horde",
    store: {
        // where the yard stands: built there the first time, and at every match after
        universe: {} as { yard: { world: string; at: Vec3 } },
    },
})
