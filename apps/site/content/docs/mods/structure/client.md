---
title: client/
description: The half of a mod that runs in each player's game. Sent by the server when they join, it draws panels, plays effects and asks the server to act.
icon: vscode-icons:folder-type-client
---

# client/

> **Not yet.** A mod's client half doesn't run yet: this page is its design. Today a mod reaches players
> from the server, through [`player.ui`](/docs/mods/api/game/players#ui), its [view/](/docs/mods/structure/view) and [prompts](/docs/mods/api/game/worlds#prompts).

The half of your mod that runs in each player's own game. The server sends it to them when
they join, and it runs until they leave.

```bash
client/
└── main.ts       # runs when the player joins
```

```ts
// client/main.ts
game.input.bind("my_mod:bellows", { key: "B", label: "Work the bellows" }, () => {
    server.send("bellows")
})

server.on("crack", ({ pos }) => {
    player.camera.shake({ strength: 0.4, at: pos })
    game.sound.play("brick_crack.ogg", { at: pos })
})
```

There is one player here, `player`, the one this is running for. Everything the client
half knows comes from the server: the blocks near them, what they hold, what your server
half sent. Nothing here can change the world. It draws, plays and asks.

## When it runs

```
player joins  →  definitions, assets and client code arrive  →  client/main.ts  →  they spawn
```

*`client/main.ts` isn't built yet: this page is the design. Panels and HUD pieces are, in
[view/](/docs/mods/structure/view).*

Each mod's `client/main.ts` runs in dependency order before the player is in the world, so
a keybind or HUD piece is ready by the first frame. Assets are cached by content, so a
player who has joined before downloads only what changed.

When they leave, it's all torn down. The world doesn't notice: the server half is still
running.

## Panels and the HUD

They live in [view/](/docs/mods/structure/view), and run today: `.vue` files the server opens
and updates, each in a sandboxed frame with the game's kit. `client/` is for what a view can't
do: keys, sounds, the camera.

## What it can't reach

The world, other players' screens, the network, the player's files, and any other mod's
client half except through what that mod exports. Code that touches the world can't run
here, and the build fails if `client/` imports from `server/`.
