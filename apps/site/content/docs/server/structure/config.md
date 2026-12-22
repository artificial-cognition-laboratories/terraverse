---
title: server.config.ts
description: How this universe is set up. Its star system and worlds, its mods' settings, and who may join. Read without running any mod.
icon: vscode-icons:file-type-typescript
---

# server.config.ts

How this universe is set up. Which mods it runs is in [package.json](/docs/server/structure/package);
this is everything else.

```ts
export default defineServer({
    system: "TF9.dGVycmE",
    worlds: { verdant: "@verdant", ember: "@ember" },

    settings: {
        "@you/kilns": { kilnHeat: 1500 },
    },

    rules: { damage: true, creative: false },

    access: {
        join: "friends",
        roles: { admin: ["@cody"] },
    },
})
```

Read **without running any mod**, which is what lets the game's server settings edit it and
the registry show what a published server is.

## A disc or a cube

A game rarely wants a whole planet. `world` swaps the system's planets for a bounded piece of
flat land: one up, bedrock at the bottom, nothing past the edge. A player who falls off it dies
of the fall, or is put back at the spawn if they can't die.

```ts
export default defineServer({
    system: "TF29.aHZlZGs5d2Y",
    world: { shape: "disc", size: 256, land: "noise" },
})
```

- **`shape`**: `"disc"` (round from above, a quarter as deep as it's across) or `"cube"`
  (square, as deep as it's across).
- **`size`**: blocks across, from 128 to 16384 in doublings.
- **`land`**: `"terrain"`, the default, cuts the system's planet's land out at `at` and lays it
  flat, with its soil, rivers and trees. `"noise"` makes rolling hills and lakes from the
  system's land settings instead.
- **`relief`**: `"planet"`, the default, keeps the land's hills and valleys. `"flat"` levels it,
  one height all round with the planet's soil and plants on it: ground to build a map on. It
  needs `land: "terrain"`.
- **`at`**: where on the planet the land is cut from, `[latitude, longitude]` in degrees.

The create menu makes the same worlds (Planet shape, then Land), and both write the shape into
the world code, so a disc's code makes that disc anywhere.

[Setup](/docs/server/setup) walks through each part.

Not designed yet.
