// A short shot with all a shot has: a cast that moves, a cue, a stock piece pinned to it and one of the mod's own.
content.films.create("tour:short", {
    set: { at: [0, 0] },
    shots: {
        walk: {
            seconds: 2,
            cast: { sheep: { species: "fauna:sheep", at: [6, 0, 6] } },
            camera: camera.dolly({ from: [0, 3, 0], to: [2, 3, 0], look: "sheep", lens: 35 }),
            over: [
                { piece: "ui:label", props: { text: "Sheep" }, pin: { at: "sheep", off: [0, 1.6, 0] }, at: "off" },
                { piece: "tour:count", props: { of: 7 } },
            ],
            async action({ cast, set, wait, cue }) {
                cast.sheep!.go(set.at([14, 0, 6]))
                await wait(0.5)
                cue("off")
            },
        },
        // (nothing walks in it: the same to the byte each time)
        land: {
            seconds: 2,
            camera: camera.dolly({ from: [0, 3, 0], to: [2, 3, 0], look: [6, 0, 6], lens: 35 }),
            over: [{ piece: "tour:count", props: { of: 7 } }],
        },
    },
    // a straight cut and then a dissolve: joined, they're each other's hard case
    cut: ["walk", "walk", { shot: "walk", dissolve: 0.5 }],
})
