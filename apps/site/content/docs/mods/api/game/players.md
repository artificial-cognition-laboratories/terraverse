---
title: players
description: "game.players. Who is in the game. Joining and leaving, and each Player: who they are, where they are, what they may do, and the panels on their screen."
---

# game.players

Who's in the game.

```ts
interface Players {
    on(event: "join" | "leave", fn: (player: Player) => void): Disposer
    on<E extends keyof PlayerEvents>(event: E, fn: (e: PlayerEvents[E]) => void): Disposer

    // Everyone connected now.
    list(): readonly Player[]

    // Someone connected now, by account. undefined if they aren't.
    get(name: AccountName): Player | undefined
}

interface PlayerEvents {
    // by: a player who did it; body: a creature a mod holds; part: where a shot struck
    hurt: { player: Player; hp: number; damage: number; by?: Player; body?: Body; part?: "head" | "body" | "legs" }
    died: { player: Player; by?: Player; body?: Body }
}
```

*Not yet:* `ban` and `unban`.

There's no "the player" on the server. It might have nobody on it, or a hundred people, so a `Player`
is always one you were handed: by `join`, by a block being used, by a command, by a message.

## Player

```ts
interface Player {
    readonly name: AccountName      // "@cody". unique and permanent: an ArcLabs account
    readonly connected: boolean     // false once they've left. then everything else throws PLAYER_GONE
    readonly world: World
    readonly position: Vec3

    // Put their body somewhere: for spawns, arenas and admin tools. Not a way to travel.
    place(pos: Vec3, world?: World): void

    // Whether they hold a permission. Admins hold every one.
    can(permission: PermissionName): boolean

    // A line in their chat, from the server.
    tell(message: string): void

    // Disconnect them, with a reason they're shown. They can come back.
    kick(reason: string): void

    // Health. At 0 they're dead, on the death screen, till they respawn or are revived.
    readonly hp: number
    readonly hpMax: number
    hurt(amount: number, e?: { by?: Player }): void   // negative heals
    heal(amount: number): void
    revive(): void                                    // up again at full health, where they are

    // What they carry.
    give(item: ItemName, count?: number): number      // → how many didn't fit. ITEM_UNDECLARED
    take(item: ItemName, count?: number): number      // → how many were taken: at most what they had
    count(item: ItemName): number
    readonly held: { item: ItemName; count: number } | null   // what's in their hand

    readonly ui: PlayerUi
}
```

*Not yet:* `body` and `control(body)`, `roles` and `grant`, and the inventory by mass (counts for now).

### Health, and going down

```ts check
game.players.on("hurt", ({ player, damage, body, part }) => {
    if (part === "head") player.ui.toast("Headshot")
})

// Holdout: down, not dead, while a teammate can reach you
game.players.on("died", ({ player }) => downed.add(player))
const revived = (player: Player) => { downed.delete(player); player.revive() }
```

Shots hurt players and creatures by the energy they still carry, more in the head (2.5×) and less
in the legs; a creature's blow hurts by its weight. `died` is when health reaches 0: the player sees
the death screen until they respawn, so a mod that wants players *down* rather than dead keeps them
there and calls `revive` when they're picked up.

Roles, as they're designed (*not yet*):

```ts
interface Roles {
    list(): readonly RoleName[]
    has(role: RoleName): boolean
    add(role: RoleName): Promise<void>      // kept: saved with the server
    remove(role: RoleName): Promise<void>
}
```

### Dead until you say

By default the dead see their death screen and respawn when they choose. A game that keeps them out for a
while (a round, a match) holds them, and brings them back itself:

```ts check
game.players.respawning(false, "Out until the next round.")   // at load: on their death screen

// when the round starts
for (const p of game.players.list()) if (p.hp === 0) p.revive()
```

### After an await, check

```ts check
game.players.on("join", async player => {
    await game.time.wait({ seconds: 5 })
    if (!player.connected) return
    player.tell("Still here?")
})
```

A `Player` you hold onto outlives their connection. Once they've left, `connected` is `false`
and anything else on it throws `PLAYER_GONE`, rather than quietly doing nothing.

### Roles and grants

*Not yet: as designed.*

A role is who someone is on this server, kept until it's taken away: `admin`, `builder`, a ranks
mod's `moderator`. A grant is a single permission, for this player, often for a while:

```ts
player.grant("core:fly", { for: { minutes: 5 } })
player.grant("core:creative")    // until revoked, or they leave
```

Grants end when the player leaves; roles are saved with the server.

### Placing someone

`place` holds them where they are while the land at `pos` is made, then sets them down there,
so a far place is never a fall through land that isn't there yet. To land them on the ground,
ask the world where it is:

```ts check
const world = player.world
player.place([x, world.ground(x, z), z])
player.place(world.spawn)
```

It's refused, with the reason, while they're in a seat (they get up first) or already on their
way somewhere, and for a position on a seam between the planet's tiles. A `world` that isn't
the one `pos` is on throws `WRONG_WORLD`.

### place is not travel

Distance is real in Terraverse, and getting between places is part of the game. `place` exists
because games need it, to start a match or return someone to spawn. A mod that offers `/home`
changes what the universe is, and the server choosing to run it should know that.

## ui

Your mod's panels and HUD pieces, on this player's screen.

```ts
interface PlayerUi {
    // Open a panel, with its props. Typed from the panel's .vue file. Not yet.
    open<P extends PanelName>(panel: P, props: PanelProps<P>): Panel<P>

    // Show, update or (with null) hide a HUD piece at an anchor the game lays out (default top-right).
    // `as` names this one, when you show a piece more than once (the game's "ui:counter").
    // Today: the game's `ui:` pieces; your own .vue pieces are not yet.
    hud<H extends HudName>(piece: H, props: PanelProps<H> | null, opts?: { at?: Anchor; as?: string }): void

    // A line over the game for a few seconds.
    toast(text: string, opts?: { seconds?: number }): void
}

type Anchor = "top-left" | "top" | "top-right" | "left" | "right"
    | "bottom-left" | "bottom" | "bottom-right" | "crosshair"

interface Panel<P extends PanelName> {
    readonly open: boolean
    update(props: PanelProps<P>): void
    on<E extends PanelEventName<P>>(event: E, fn: (...args: PanelEventArgs<P, E>) => void): Disposer
    on(event: "close", fn: () => void): Disposer
    close(): void
}
```

```ts
const panel = player.ui.open("kilns:kiln", { heat: 1180, fuel: 6, firing: true })

const stop = game.time.every({ seconds: 0.5 }, () => panel.update(kiln(world, pos)))
panel.on("stoke", () => stoke(world, pos))
panel.on("close", stop)
```

Props and events come from the panel's `defineProps` and `defineEmits`. Events arrive from
someone else's machine, so they're [checked](/docs/mods/structure/config#checked-on-arrival)
before your handler sees them. Throwing `Refused` in one shows the player why.

*Not yet:* `open` and a mod's own `.vue` panels and HUD pieces, run in a sandboxed frame. Until
then, the game's own pieces below are what a mod shows.

Pieces under `ui:` come with the game, for when you'd rather not write a `.vue` file:

| Piece | Props | |
|---|---|---|
| `ui:counter` | `{ label, value, unit? }` | HUD: a number |
| `ui:bar` | `{ label, value }` (0–1) | HUD: how full |
| `ui:text` | `{ text }` | HUD: a line |
| `ui:list` | `{ title?, rows: [string, string][] }` | HUD or panel |
| `ui:summary` | `{ title, rows: [string, string][] }` | An end screen (its `button` is not yet) |

```ts check
// Holdout's score and round, top left
player.ui.hud("ui:counter", { label: "Points", value: 500 }, { at: "top-left" })
player.ui.hud("ui:counter", { label: "Round", value: 3 }, { at: "top-left", as: "round" })
player.ui.toast("Round 3")
```

A piece never takes input, and the game lays each anchor's pieces out in mod load order, so two
mods' pieces never overlap.

Each mod's panels run in a sandboxed frame of their own, and the game decides where they sit:
see [client/](/docs/mods/structure/client#each-mod-in-its-own-frame). To ask a player to hold a
key at a place ("Hold F: open door, 750"), use a [prompt](/docs/mods/api/game/worlds#prompts).
