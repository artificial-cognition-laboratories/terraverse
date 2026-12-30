// First light (sprint 207's first film).
//
// The one idea: a whole day in one valley nobody made. The sun finds it, it wakes, and the light goes again.
// What someone should feel: that it's a place, and that it was there before they looked.
//
// Wide and close in turn, one slow move a shot. The valley lies to the south of the set, its peaks behind it; the
// wall it's named against is to the east, where the sun comes over.
content.films.create("reel:first_light", {
    set: { near: [-2.679, 225.043], hour: 7 },
    shots: {
        // The place, before anything's said of it: the light coming down the peaks
        dawn: {
            seconds: 9,
            hour: [6.7, 8.3],
            camera: camera.dolly({ from: [-8, 20, 0], to: [6, 24, -8], look: [10, 10, -100], lens: 26, ground: true }),
            over: [{ piece: "ui:title", props: { text: "First light" }, at: 3, for: 5 }],
        },
        // Down in it: what the valley's made of, near enough to touch
        grass: {
            seconds: 5,
            hour: 7.6,
            camera: camera.dolly({ from: [4, 1.1, -14], to: [7, 1.3, -20], look: [14, 1.5, -60], lens: 35, aperture: 2.8, focus: 5, ground: true }),
        },
        // It's lived in: a herd crossing, side on
        horses: {
            seconds: 5,
            hour: 9,
            cast: {
                lead: { species: "fauna:horse", at: [14, 0, -40] },
                second: { species: "fauna:horse", at: [10, 0, -42] },
                third: { species: "fauna:horse", at: [9, 0, -38] },
                last: { species: "fauna:horse", at: [5, 0, -41] },
            },
            camera: camera.dolly({ from: [15, 3, -25], to: [19, 3, -26], look: { at: "lead", off: [-2, 1, 0] }, lens: 40, ground: true }),
            action({ cast, set }) {
                cast.lead!.go(set.at([54, 0, -40]), { pace: 0.21 })
                cast.second!.go(set.at([50, 0, -42]), { pace: 0.2 })
                cast.third!.go(set.at([49, 0, -38]), { pace: 0.22 })
                cast.last!.go(set.at([45, 0, -41]), { pace: 0.23 })
            },
        },
        // One of them, close
        deer: {
            seconds: 5,
            hour: 9.4,
            cast: { deer: { species: "fauna:deer", at: [24, 0, -33] } },
            camera: camera.dolly({ from: [29, 3, -27.5], to: [31, 2.8, -28], look: { at: "deer", off: [0.3, 1.1, 0] }, lens: 55, aperture: 2, ground: true }),
            action({ cast, set }) {
                cast.deer!.go(set.at([44, 0, -36]), { pace: 0.12 })
            },
        },
        // Up again: how much of it there is
        rise: {
            seconds: 7,
            hour: [10.5, 11],
            camera: camera.crane({ at: [0, 0, -20], height: [5, 48], look: [40, 0, -120], lens: 24, ground: true }),
        },
        // The day goes over it, and the sky it was under all along
        dusk: {
            seconds: 11,
            hour: [16.8, 20.6],
            camera: camera.dolly({ from: [0, 24, 0], to: [-6, 26, 6], look: [[10, 24, -100], [10, 75, -100]], lens: 22, ground: true }),
            over: [{ piece: "ui:end", props: { text: "Terraverse" }, at: 7 }],
        },
    },
    cut: ["dawn", { shot: "grass", dissolve: 0.8 }, "horses", "deer", { shot: "rise", dissolve: 0.6 }, { shot: "dusk", dissolve: 1 }],
    fade: { in: 1.5, out: 1.5 },
    music: "reel:first_light",
})
