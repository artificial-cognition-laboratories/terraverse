---
title: view/
description: A mod's panels and HUD pieces, as Vue files. Built by terra prepare, sent to players as they join, each run in a sandboxed frame of its own with the game's kit.
icon: vscode-icons:folder-type-view
---

# view/

What your mod shows players: panels and HUD pieces, each a `.vue` file. The server half
opens and updates them; they draw what they're sent and ask for what the player presses.

```bash
view/
├── shop.vue        # a panel: my_mod:shop, opened by the server, closed by the player
└── hud/
    └── points.vue  # a HUD piece: my_mod:points, shown at an anchor
```

A file's name is its piece's name, under your mod's prefix: lower case, digits and `_`. Any
other `.vue` or `.ts` file in a folder of its own (`view/parts/`) is yours to import from them.

## Panels

A panel's **props** are what the server sends it, and its **events** are what it asks the
server to do. That is the whole contract:

```vue
<!-- view/shop.vue -->
<script setup lang="ts">
type Gun = { name: string; cost: number }

defineProps<{ points: number; guns: Gun[] }>()
defineEmits<{ buy: [name: string] }>()
</script>

<template>
    <Panel title="The wall">
        <Readout :items="[{ label: 'Points', value: String(points) }]" />
        <Button v-for="gun in guns" :key="gun.name" :disabled="points < gun.cost" @click="$emit('buy', gun.name)">
            {{ gun.name }} · {{ gun.cost }}
        </Button>
    </Panel>
</template>
```

The server half is typed from it: `terra prepare` reads each piece's `defineProps` and
`defineEmits` into your mod's types, so a renamed prop stops `player.ui.open` compiling until
the server sends it.

```ts
// server/main.ts
const shop = player.ui.open("my_mod:shop", { points: 1500, guns: GUNS }, { title: "Store" })
shop.on("buy", name => {
    if (points.of(player) < cost(name)) throw new Refused("Not enough points")   // a toast, for them
    sell(player, name)
    shop.update({ points: points.of(player), guns: GUNS })
})
shop.on("close", () => log.info(`${player.name} left the wall`))
```

A panel opens centred, in the game's own frame with its title and a Close button. It takes the
player's mouse and keyboard while it's open; Esc closes the top one, and the server hears
`close`. A second panel opens over the first.

## On the HUD

A file under `hud/` is a HUD piece. The server shows, updates and hides it for each player with
`player.ui.hud("my_mod:points", { points: 500 }, { at: "top-left" })`, and `null` props take it away.

You choose an **anchor**, never a position. The game owns the screen: it places, stacks and
spaces every mod's pieces at each anchor, so two mods never draw over each other or over the
game's own HUD. A HUD piece never takes the keyboard or the mouse; anything to press belongs in
a panel or a [prompt](/docs/mods/api/game/worlds#prompts).

| Anchor | |
|---|---|
| `top-left`, `top`, `top-right` | Status: the round, a timer, objectives |
| `left`, `right` | Lists: a team, a feed |
| `bottom-left`, `bottom`, `bottom-right` | What you carry: points, ammo, perks |
| `crosshair` | Small and brief: a hit marker, a charge |

## The kit

`Panel`, `Button`, `Meter`, `Readout`, `Heading`, `Section`, `Progress` and `Notice` are the
game's own components, in every file here without an import, and `vue` is there to import from.
Your pieces get the game's light, edges and fonts, and keep matching when its theme changes.
Use them or don't: a piece's own markup and `<style scoped>` are its own. An editor sees their
types with `vue` as your mod's devDependency (types only: it's never bundled).

## Each piece in its own frame

`terra prepare` builds `view/` into one bundle for your mod, with Vue and the kit left out
(the game serves those). It goes to players as they join, as your textures do, by what's in it.

Each piece shown runs in a sandboxed frame of its own: the kit and theme are inside it, nothing
else of the game's page is. No bridge to the engine, no network, no other mod's frame, no
account. Props come in and events go out, and nothing else. A panel can do nothing a player
couldn't do by pressing its buttons, and when one fails, the game shows which and why where it
would have been.

## Without a .vue file

The common pieces come with the game, under `ui:`, so you can show them with no `view/` at all:

```ts check
player.ui.hud("ui:counter", { label: "Points", value: 1250 }, { as: "horde:points", at: "bottom-left" })
player.ui.hud("ui:bar", { label: "Generator", value: 0.4 }, { as: "horde:fuel", at: "top-right" })
player.ui.toast("Double Pay!", { seconds: 3 })
```

## What it can't reach

The world, other players' screens, the network, the player's files, and any other mod's pieces.
The build fails if `view/` imports from `server/`: a piece only shows what it's sent.
