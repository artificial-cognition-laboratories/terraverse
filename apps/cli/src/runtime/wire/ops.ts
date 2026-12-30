// The wire between the engine and the sidecar, declared once. `bun run gen` writes
// apps/game/src/server/runtime/mods/sidecar/ops.h from this file, so the two sides can't drift.
//
// A frame is a u32 (little endian) length, then a MessagePack array [op, id, payload].
// id is 0 when no answer is wanted.

export const PROTOCOL = 25

// What a frame is.
export const Op = {
    // sidecar → engine, once, after every mod's server half has loaded:
    // (sprint 189: an item's spout is nil, or { matter, kelvin, rate, litres, speed, spread, tank, effect: nil | name })
    // { protocol, blocks: { name, description, tiles, matter, share, charge, light: 0–14, box: nil | { fixed: box[] } |
    // { floor, wall, ceiling } (boxes in sixteenths, [x1, y1, z1, x2, y2, z2]; the wall at x = 0), solid, icon: nil | media, aura: nil | effect,
    // mesh: nil | media (sprint 200: made from a shape), station: nil | "crafting" }[], items: { name, description, icon, voxels, tool, part, design }[], media: { name, path }[],
    // plants: { name, json }[], creatures: { name, json }[], recipes: { output: "name count", width, items: (name | "")[], shapeless, tools: name[] }[] } (sprint 176: a species' lineage as JSON, read by the engine;
    // sprint 177: a creature species, the faunagen lab's specimen as JSON)
    // An item's voxels are nil, or { size: [x, y, z], palette: 0xRRGGBB[], cells: (0 | colour + 1)[] }:
    // x fastest, then y (up), then z, each cell a sixteenth of a metre (sprint 132)
    // Its fitted is what it is worn (sprint 205): { bone: its place in worn::BONES, at: [x, y, z], voxels, under: nil | 0xRRGGBB }[], each
    // grid's corner in its bone's frame, in sixteenths, and what the body's coloured under it.
    // Its part is nil, or { mass, matter: each colour's substance, engine: nil | { kW, rpm, gears: km/h[], slip }, seat: nil | [x, y, z],
    // propeller: boolean, jet: nil | { kN } };
    // its design nil, or { parts: { item, corner }[], joints: { from, to, joint, at, axis, travel, firmness,
    // control: nil | { by: "pitch" | "roll" | "yaw", degrees } }[] }
    // (sprint 142; propellers and controls, 143; jets, 144). Points are in a shape's axes: x ahead, y up, z to its right.
    // Sprint 183: effects: { name, json }[] (an effect's definition, read by the engine), an item's spell (SpellRow,
    // nil for none), and a gun's effects: { muzzle, impact } (each an effect's name, or nil)
    // Sprint 208: a gun is GunRow (content/arms/gun.ts), a grenade's { fuse, throw, strikes, burst }, a block's charge a burst
    // (BurstRow), and an item's moving a gun's parts, its body the first: { part: its place in arms::works::Part, at, by, about,
    // turn (cells of the whole's grid, degrees), voxels }[]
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

// What the engine can be asked inside a window, grouped by noun: each noun its own hundred, so one
// can grow without renumbering another. A refused call is answered [false, [code, detail]], the
// code one of the mod API's (errors.ts: WRONG_WORLD, AREA_TOO_LARGE), and the mod catches it as that.
export const Call = {
    // events (0s): what the next windows carry
    "events.want": 1,       // event, on: send this kind of event (or stop), for some mod has a handler for it

    // game (100s)
    "game.announce": 100,   // text
    "content.blocks": 120,  // → every block's name, the engine's and the mods'
    "content.items": 121,   // → every item's name that isn't a block
    "commands.set": 110,    // [[path, description, usage, permission, [[arg, type, optional, options, description, [[value, description], …]], …]], …]: the whole set

    // players (200s): each by name
    "players.list": 200,    // → names
    "player.tell": 201,     // name, text
    "player.can": 202,      // name, permission → whether they may
    "player.kick": 203,     // name, reason
    "player.position": 204, // name → [x, y, z] in blocks, or nil before they're placed
    "player.place": 205,    // name, x, y, z (blocks) → "" once they're on their way there (held while the land's made), else why not
    "player.health": 206,   // name → [hp, hp max]; PLAYER_GONE
    "player.hurt": 207,     // name, amount (negative heals), by player ("" for none)
    "player.revive": 208,   // name: up again at full health, where they are
    "players.respawning": 213, // on (1/0), reason: whether the dead respawn when they choose; held, the reason's on their death screen
    "player.give": 209,     // name, item, count → how many didn't fit; ITEM_UNDECLARED
    "player.take": 210,     // name, item, count → how many were taken
    "player.count": 211,    // name, item → how many they carry
    "player.held": 212,     // name → [item or "", count]

    // time (300s)
    "time.skip": 300,       // seconds of game time: the universe's clock forward, the sky's with it
    "time.pause": 301,      // the world holds still; windows still open, each with dt 0
    "time.resume": 302,
    "time.step": 303,       // ticks: run that many server steps while paused (refused NOT_PAUSED otherwise)
    "time.rate": 304,       // rate: game time per real second, 0.05–4 (refused ARGUMENT_INVALID past them)

    // bodies (600s): creatures mods make and drive, each by its object's id; one gone is refused BODY_GONE
    "bodies.spawn": 600,    // world, species, x, y, z, genes (JSON { id: value }, or nil), hp (or nil: its size's), seed (u32, or nil: any) → id; SPECIES_UNKNOWN, WRONG_WORLD, NOT_MADE
    "bodies.near": 601,     // world, x, y, z, radius (m, at most 128) → ids
    "body.read": 602,       // id → [species, x, y, z, vx, vy, vz, hp, hp max], or nil once it's gone
    "body.genes": 603,      // id → JSON { id: value }, or nil
    "bodies.wild": 609,     // on (1/0): creatures found wild about players, in every world
    "body.goal": 604,       // id, "free" | "chase" | "go" | "hold", player (chase), x, y, z (go), breaks, pace (chase, go: 0 .. 1 of its top speed)
    "body.hurt": 605,       // id, amount (negative heals), player ("" for none)
    "body.remove": 606,     // id

    // matter, climate and sound (800s): each place checked to be on its world (WRONG_WORLD)
    "matter.temperature": 800, // world, x, y, z → K
    "matter.heat": 801,     // world, x, y, z, K: brought to it (lit, if it burns there)
    "matter.warm": 802,     // world, x, y, z, J
    "matter.add": 803,      // world, x, y, z, substance, mol, K; SUBSTANCE_UNKNOWN
    "content.substances": 804, // → JSON [{ id, name, formula, molarMass, boil, density, heatCapacity }]
    "climate.at": 805,      // world, x, y, z → [K, humidity, mm/h, snow, wind east, wind north, Pa], or nil
    "sound.play": 806,      // media, world, x, y, z, gain, metres

    // ui (700s): what mods show a player
    "ui.hud": 700,          // player, mod, id, anchor, kind ("ui:counter" …), props JSON
    "ui.hud.remove": 701,   // player, mod, id
    "ui.toast": 702,        // player, text, seconds
    "ui.panel": 703,        // player, mod, id, piece ("horde:shop"), title, props JSON, frame ("game" | "bare": the view draws its own, sprint 195): opened, or its props changed (sprint 187)
    "ui.panel.close": 704,  // player, mod, id
    "ui.music": 706,        // player, file (a mod's track, as media; "" none), title
    "ui.stock": 707,        // player, JSON { health?, breath?, hotbar?, crosshair?: false }: the game's own HUD pieces a mod draws its own of, hidden (sprint 194)
    "ui.key": 705,          // mod, key ("wiki"), label: one of the game's keys taken for the mod; label "": let go
    "prompt.set": 710,      // id, world, x0, y0, z0, x1, y1, z1, text, cost, hold (s)
    "prompt.remove": 711,   // id
    "player.stats": 715,    // name, life (most health), speed (× walking), dealt ×4, taken ×4 (by stats' elements: physical, cold, fire, storm), crit chance, crit harm (sprint 208)
    "player.worn": 716,     // name → [head, chest, legs, feet]: each worn item's name, "" for none (sprint 196)
    "effect.play": 713,     // world, name, x, y, z, dx, dy, dz, body (0: none; held by it, at its offset) → id; WRONG_WORLD, ARGUMENT_INVALID (sprint 196)
    "effect.stop": 714,     // id: a looping one stopped (one already over: nothing)
    "magic.lock": 712,      // player, item, reason: that spell refused them, the reason shown; "" lets them cast it (sprint 195)

    // cameras (720s): a player's, taken for a shot (sprint 207)
    "camera.play": 720,     // player, the shot as JSON (client/app/film/order.h): their camera's until it's done
    "camera.stop": 721,     // player: theirs again
    "camera.cue": 722,      // player, name: something's happened that what's over the picture waits on
    "camera.action": 723,   // player: a filmed shot's action has begun, so its frames can
    "camera.end": 724,      // player: the last shot's done, and the game started to film can close
    "camera.unseen": 726,   // player, on (1/0): no creature sees them, they're a film's camera
    "camera.day": 725,      // x, y, z, hour → [the sky's day when it's next that hour there, days in an hour], or nil where the sun stands still

    // store (500s): what each mod keeps, as JSON, saved as it's written; scope "universe", "world:<body>" or "schedules"
    "store.get": 500,       // mod, scope, key → JSON, or nil
    "store.set": 501,       // mod, scope, key, JSON (nil deletes)

    // world (400s): each by body, or by a position on it
    "world.time": 400,      // x, y, z → [body, year, day, hour, daylight, season, day seconds], or nil on seam or off a planet
    "world.spawn": 401,     // body → [x, y, z]: where players new to it land
    "world.ground": 402,    // body, x, z → the y one stands at on that column, as the land was made; nil if it's not that body's
    "worlds.list": 403,     // → every world's name: each body's id, or "world" where the world isn't a planet
    // blocks (410s): [world, x, y, z] or [world, x1, y1, z1, x2, y2, z2] (an area, at most 64³: AREA_TOO_LARGE);
    // a place on another world is refused WRONG_WORLD, a block not declared BLOCK_UNDECLARED, land not made NOT_MADE
    "world.near": 409,      // body, latitude, longitude (degrees) → [x, y, z]: the land there, or the nearest; nil if there's none near
    "world.get": 410,       // world, x, y, z → its block's name ("air" too), or nil where the land isn't made
    "world.set": 411,       // world, x, y, z, block, shape?: nil (whole) | base64 of 256 rows along x (y major, then z), u16 LE, axis?: nil | "x" | "y" | "z" (a grain's way)
    "world.fill": 412,      // world, area, block, shape?, axis? (as world.set's, every place cut to it)
    "world.replace": 413,   // world, area, from, to
    "world.find": 414,      // world, area, block → [x, y, z, x, y, z, …]
    "world.emerge": 415,    // world, area: have the land there made
    "world.made": 416,      // world, area → whether it all is
    "world.copy": 419,      // world, box → JSON { size, palette, cells (base64: palette index u16 LE, param2) }; NOT_MADE, AREA_TOO_LARGE
    "world.paste": 420,     // world, x, y, z, structure JSON, keep air; NOT_MADE, AREA_TOO_LARGE, BLOCK_UNDECLARED
    "world.guard": 417,     // id, world, area, break, place, reason: who may ("" anyone, "-" nobody, else a permission)
    "world.unguard": 418,   // id
} as const

// What happened since the last window: [Event, ...values]. Join, leave and command always come;
// the rest only while the runtime has asked for them (events.want).
export const Event = {
    join: 1,                // name
    leave: 2,               // name
    command: 3,             // name ("" from the console), command, the rest of the line
    placed: 4,              // world, x, y, z, block, player ("" for none)
    broken: 5,              // world, x, y, z, block, player ("" for none)
    bodyHurt: 6,            // id, hp, damage, player ("" for none), part ("head", "body", "legs"; "" for no shot)
    bodyDied: 7,            // id, player ("" for none)
    bodyBroke: 8,           // id, world, x, y, z, block: a block it broke in its way
    playerHurt: 9,          // name, hp, damage, by player ("" for none), by body (id, 0 for none), part
    playerDied: 10,         // name, by player, by body
    promptUsed: 11,         // id, player: held for its time
    panelEvent: 12,         // player, mod, id, name, args JSON: what a panel asked for, its defineEmits (sprint 187)
    panelClosed: 13,        // player, mod, id: the player closed it (Esc, or its ×)
    keyPressed: 14,         // player, key: one a mod took (ui.key), pressed
    playerWore: 16,         // player, head, chest, legs, feet, hands: what they wear changed ("" for none) (sprint 196)
    playerDrank: 17,        // player, item: one drunk from their hand, gone (sprint 196)
    cameraRolling: 18,      // player, shot: all it sees is there, and its action can begin (sprint 207)
    cameraDone: 19,         // player, shot, JSON { skipped, late, buried: s[] }: it's over, and what was wrong with it
    spellCast: 15,          // player, item: a spell they cast, as it went off (sprint 195)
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
