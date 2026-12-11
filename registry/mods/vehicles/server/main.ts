// Buggies to drive while the game's being made (sprint 142): nothing but parts, joined.

import "./buggy2"
import "./plane"
import "./sabre"
import { corners } from "./corners"
import { engine, frame, hub, seat, wheel } from "./parts"

const wheels = corners({
    wheel: { front: wheel, back: wheel }, hub: { left: hub, right: hub },
    front: 38, back: 7, axle: 6, hubs: 8, wheels: 12,
    spring: { travel: "medium", firmness: "medium" },
    drive: "all",
})

content.machines.create("vehicles:buggy", {
    parts: {
        frame: { part: frame },
        engine: { part: engine, at: [8, 7, 0] },
        seat: { part: seat, at: [20, 7, 0] },
        ...wheels.parts,
    },
    joints: [
        { from: "frame", to: "engine", joint: "fixed" },
        { from: "frame", to: "seat", joint: "fixed" },
        ...wheels.joints,
    ],
})
