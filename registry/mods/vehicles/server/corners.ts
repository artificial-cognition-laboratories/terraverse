// A buggy's four corners: each a hub on its spring and a wheel on the hub. The front pair steers, the back pair's driven.

type Corners = {
    wheel: { front: PartType; back: PartType }
    hub: { left: PartType; right: PartType }
    /** Where the axles are along it, and how high. */
    front: number; back: number; axle: number
    /** From its middle to a hub, and to a wheel's middle. */
    hubs: number; wheels: number
    spring: { travel: "short" | "medium" | "long"; firmness: "soft" | "medium" | "firm" }
}

export const corners = (c: Corners) => ({
    parts: {
        hubFL: { part: c.hub.left, at: [c.front, c.axle, -c.hubs] }, wheelFL: { part: c.wheel.front, at: [c.front, c.axle, -c.wheels] },
        hubFR: { part: c.hub.right, at: [c.front, c.axle, c.hubs] }, wheelFR: { part: c.wheel.front, at: [c.front, c.axle, c.wheels] },
        hubBL: { part: c.hub.left, at: [c.back, c.axle, -c.hubs] }, wheelBL: { part: c.wheel.back, at: [c.back, c.axle, -c.wheels] },
        hubBR: { part: c.hub.right, at: [c.back, c.axle, c.hubs] }, wheelBR: { part: c.wheel.back, at: [c.back, c.axle, c.wheels] },
    },
    joints: [
        { from: "frame", to: "hubFL", joint: "sprung", spring: c.spring }, { from: "hubFL", to: "wheelFL", joint: "steered" },
        { from: "frame", to: "hubFR", joint: "sprung", spring: c.spring }, { from: "hubFR", to: "wheelFR", joint: "steered" },
        { from: "frame", to: "hubBL", joint: "sprung", spring: c.spring }, { from: "hubBL", to: "wheelBL", joint: "driven" },
        { from: "frame", to: "hubBR", joint: "sprung", spring: c.spring }, { from: "hubBR", to: "wheelBR", joint: "driven" },
    ],
} as const)
