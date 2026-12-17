// The wire between the engine and the sidecar, declared once. `bun run gen` writes
// apps/game/src/server/app/mods/sidecar/ops.h from this file, so the two sides can't drift.
//
// A frame is a u32 (little endian) length, then a MessagePack array [op, id, payload].
// id is 0 when no answer is wanted.

export const PROTOCOL = 14

// What a frame is.
export const Op = {
    // sidecar → engine, once, after every mod's server half has loaded:
    // { protocol, blocks: BlockDef[], items: { name, description, icon, voxels, tool, part, design }[], media: { name, path }[],
    // plants: { name, json }[], creatures: { name, json }[] } (sprint 176: a species' lineage as JSON, read by the engine;
    // sprint 177: a creature species, the faunagen lab's specimen as JSON)
    // An item's voxels are nil, or { size: [x, y, z], palette: 0xRRGGBB[], cells: (0 | colour + 1)[] }:
    // x fastest, then y (up), then z, each cell a sixteenth of a metre (sprint 132)
    // Its part is nil, or { mass, matter: each colour's substance, engine: nil | { kW, rpm, gears: km/h[], slip }, seat: nil | [x, y, z],
    // propeller: boolean, jet: nil | { kN } };
    // its design nil, or { parts: { item, corner }[], joints: { from, to, joint, at, axis, travel, firmness,
    // control: nil | { by: "pitch" | "roll" | "yaw", degrees } }[] }
    // (sprint 142; propellers and controls, 143; jets, 144). Points are in a shape's axes: x ahead, y up, z to its right.
    // Sprint 183: effects: { name, json }[] (an effect's definition, read by the engine), an item's spell (SpellRow,
    // nil for none), and a gun's effects: { muzzle, impact } (each an effect's name, or nil)
    content: 1,
    // engine → sidecar: open a window. { now, dt, events: Event[] }
    step: 2,
    // sidecar → engine: the window is done.
    idle: 3,
    // sidecar → engine: [Call, ...args]. Answered with reply when id isn't 0.
    call: 4,
    // engine → sidecar: [true, value] or [false, reason]
    reply: 5,
    // engine → sidecar: stop now. The sidecar exits without answering.
    stop: 6,
    // sidecar → engine: [Level, mod or "", text]
    log: 7,
} as const

// What the engine can be asked inside a window.
export const Call = {
    "player.tell": 1,       // name, text
    "game.announce": 2,     // text
    "players.list": 3,      // → names
    "commands.set": 4,      // [[path, description, usage, permission, [[arg, type, optional, options, description, [[value, description], …]], …]], …]: the whole set
    "player.can": 5,        // name, permission → whether they may
    "player.kick": 6,       // name, reason
    "player.position": 7,   // name → [x, y, z] in blocks, or nil before they're placed
    "time.skip": 8,         // seconds of game time: the universe's clock forward, the sky's with it
    "world.time": 9,        // x, y, z → [body, year, day, hour, daylight, season, day seconds], or nil on seam or off a planet
    "player.place": 10,     // name, x, y, z (blocks) → "" once they're on their way there (held while the land's made), else why not
    "world.spawn": 11,      // body → [x, y, z]: where players new to it land
    "world.ground": 12,     // body, x, z → the y one stands at on that column, as the land was made; nil if it's not that body's
} as const

// What happened since the last window.
export const Event = {
    join: 1,                // [Event.join, name]
    leave: 2,               // [Event.leave, name]
    command: 3,             // [Event.command, name ("" from the console), command, the rest of the line]
} as const

/**
 * How the engine's process ends, beyond 0 and 1. `restart`: the mods now declare different
 * content than the universe started with, so it stopped to be started again (terra dev and
 * terra serve do), rather than run on with content that doesn't match.
 */
export const Exit = {
    restart: 75,
} as const

export const Level = {
    info: 1,
    warn: 2,
    error: 3,
} as const
