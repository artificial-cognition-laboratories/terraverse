# Holdout

*Draft. Names, numbers and anything marked **open** are still being decided.*

A round-based siege for one to four players. You hold an abandoned quarry town against a horde
that comes back every round stronger, and **different**: it breeds from whatever did best against
you last round. Earn points by fighting, spend them to open the town, arm yourself and upgrade what
you carry. Survive as many rounds as you can.

The genre is the classic undead-rounds mode. What makes this game ours is the universe underneath it:
- the creatures are bodies with genes
- the walls are real blocks
- the bullets can carry real matter
- the sky turns as the night goes on

## Why it exists

Holdout is the first game made on Terraverse beyond survival. It's small enough to test alone in
a few minutes, yet it needs almost every system a real game needs: creatures with minds, damage,
weapons, an economy, a HUD, buyable things in the world, and a map that ships with the game.

It's built **only on the public mod API**, the same API any modder gets. Whatever this README asks
for that the API can't do yet is the API's next job. The server is `@terraverse/holdout`, and its
rules are the local mod `mods/horde`.

## At a glance

| | |
|---|---|
| Players | 1–4, co-op; solo is a first-class way to play |
| A match | Until everyone is down at once. A good run is 30–60 minutes |
| Map | One to start: **Deepcut**, a quarry town under a cliff |
| You fight | Five kinds of creature, each evolving round by round |
| You spend | Points, earned by hurting, killing and repairing |
| You chase | The round number, an upgraded loadout, and the town's secret |

## Pillars

1. **The horde adapts.** Every creature carries genes. Each round's survivors and best attackers
   breed the next round. If you camp a corridor with a slow gun, you'll get fast ones. Players work
   this out by watching, and the round summary confirms it.
2. **Damage is visible.** Bodies are built from cubes. Shots knock them off: a creature that loses
   its legs crawls, and one that loses its head is dead. You read a wound by looking at the body,
   not at a health bar.
3. **The walls are real.** Barricades are blocks. Creatures break them a voxel at a time, and you
   rebuild them for points. What a wall is made of decides how long it holds.
4. **Every upgrade has a price.** Upgrades are chosen, and each one's cost comes from the world.
   Fire spreads to your own barricades. Explosives open the walls you were hiding behind.
5. **The world is the rulebook.** Power comes from a generator that needs fuel. Night falls as the
   rounds pass. The secret is solved by knowing how matter behaves. Nothing is a special rule
   that the universe wouldn't already do.

## A match

You spawn in **the Yard** at dusk with a pistol and a knife, and boarded windows on every side.
The first creatures come slowly over the rubble. The first rounds teach the loop: shoot, earn,
repair the boards between rounds, and buy the shotgun off the wall by the gate.

By round 5 you've opened the company store and the rail cut. You've found **the Crate**, which
hands out a random weapon for a price, and you've noticed the runners getting quicker. By round 8
you've reached the generator shed, fuelled the generator and pulled it into life. Lights come on,
the perk machines wake, and the **Forge** in the furnace house starts to glow.

From then on the game is about routes, upgrades and pressure:
- keeping the generator fed
- choosing which way to upgrade your favourite gun
- deciding whether to wall off the mine or keep it open as an escape

The horde keeps changing shape around whatever you're doing. The night gets darker. Eventually
something gets through, and the summary tells you how far you made it and what the horde became
to beat you.

## Rounds and the horde

A round ends when its last creature dies. Then there's a short breather to repair, buy and move.

**Pressure** rises on a designed curve: more creatures per round, more of them on the map at once,
more health, more of the rare kinds. That curve sets *how much* is coming.

**Evolution** decides *what shape* it comes in:
- **Each creature has a genome.** It's drawn from its kind's range by faunagen: leg length and
  gait, size, mass, toughness, how far it senses, how it attacks.
- **Each creature is scored.** At death or round end, fitness counts damage dealt to players,
  boards broken, how close it got and how long it lived.
- **The best breed the next round.** The next round's creatures come from the fittest, with
  crossover and a little mutation. A fixed share of fresh, wild-type creatures stays in every
  round, so the pool never collapses into one trick.
- **The round summary says it plainly.** For example: *"Round 12: runners faster, longer-legged;
  shamblers heavier."* Players can read the evolution and play against it on purpose.
- **Genes stay in their kind's range.** A shambler never becomes a runner, and evolution never
  makes a creature unbeatable, only better against how *you* play.

**Special rounds** come every few rounds: a swarm of one kind, often the one you've been weakest
against.

## The creatures

All of them are bodies made in faunagen, so every one in a round looks a little different.

| Creature | Body | What it does | What beats it |
|---|---|---|---|
| **Shambler** | Biped | The base horde. Slow, persistent, tears at barricades | Headshots, choke points |
| **Runner** | Quadruped | Fast and low. Sprints the open ground, leaps gaps | Open sightlines, spread fire |
| **Brute** | Heavy biped | Rare and huge. Smashes stone, throws debris | Focused fire, kiting |
| **Burrower** | Low, broad | Digs through the ground and comes up behind your walls | Hearing it coming, stone floors |
| **Spitter** | Biped, swollen | Spits a corrosive substance that eats blocks and burns players | Killing it at range, cover it can't melt |

**Crawlers aren't a kind.** A crawler is any creature that lost its legs and keeps coming.

## Bodies and damage

A creature is drawn in cubes at the world's grain, and those cubes are its health:

- **Bone and flesh.** Each cube is one or the other. Hits remove cubes; bone takes more.
- **The head.** Lose it and the creature dies. Headshots pay extra.
- **Limbs.** A creature without legs crawls, and one without arms can't break boards.
- **The core.** The torso's remaining mass is the body's last reserve. When it's gone, the
  creature is gone.

So there's no floating number. A badly hurt runner limps because it's missing half a leg.

## Weapons

**Open:** the setting and feel. Modern firearms, or the universe's industrial flavour (riveted,
improvised, steam and powder)? The classes stay the same either way:

| Class | Role |
|---|---|
| Sidearm | The starting gun. Reliable, weak, never useless |
| Shotgun | Close, wide, knocks cubes off by the handful |
| Rifle | Precise, pierces, rewards headshots |
| Carbine | All-rounder, fast fire |
| Heavy | A big magazine, slow to reload, holds a doorway |
| Launcher | Explosive. Breaks blocks, including yours |
| Melee | Free, quiet, lifesaving in early rounds |

You carry **two guns and a melee weapon**. Ammo comes from wall buys, drops and the Crate.

**Getting weapons:**
- **Wall buys.** A weapon outlined on a wall, at a fixed price. Buying again refills its ammo.
- **The Crate.** Pay to draw a random weapon from a wider, better pool. It moves around the map
  after a few draws, so you have to find it again.
- **The made weapon.** One weapon can only be built, by working through the town's secret.

## Upgrades: the Forge

The Forge in the furnace house runs on the generator. Bring it a gun and points, and choose a
**path** for it. Each path has tiers, and a gun follows one path.

| Path | What it adds | What it costs you |
|---|---|---|
| **Fire** | Rounds that light real fire. Burning creatures panic and spread it | Fire spreads to wood, including your barricades |
| **Frost** | Rounds that chill and slow | Less damage per hit |
| **Pierce** | Rounds go through bodies, and through thin walls | Less ammo per magazine |
| **Blast** | Rounds burst, breaking cubes and blocks | Opens walls, yours too; you can hurt yourself |

Every tier also improves damage, magazine and reload, and gives the gun a new look. Because the
choice is the upgrade, two players with the same gun play differently.

## Economy

Points are the only currency and every player has their own. They're earned by playing well, not
by grinding.

| You earn | |
|---|---|
| A hit | 10 |
| A kill | 50 |
| A headshot kill | 80 |
| A melee kill | 100 |
| A board rebuilt | 10, up to a cap each round |
| A revive | 100 |

| You spend | |
|---|---|
| A door or a pile of debris | 750–1500 |
| A wall weapon | 500–1500; ammo half that |
| A Crate draw | 950 |
| A perk | 1500–3000 |
| A Forge tier | 3000, then 5000, then 7500 |

All of these are starting numbers, to be tuned by play.

## Deepcut

An abandoned quarry town in the dark at the foot of a cliff, on a real planet: the generator's
land all round it, the real sky above. Its zones open outward from where you start:

| Zone | Holds |
|---|---|
| **The Yard** | The start. Boarded windows, a sidearm, a knife |
| **Company Store** | Wall buys, and the first spot the Crate can appear |
| **Rail Cut** | A long sightline in a trench. Runner country |
| **Crusher House** | Close quarters on two floors, with machinery to hide behind |
| **Generator Shed** | The power. You start it and keep it fuelled |
| **Furnace House** | The Forge. Only works with power |
| **The Mine** | Tunnels, burrower ground. A shortcut and a death trap |

Creatures come only into zones that are open, through the windows and holes at those zones'
edges. Every door you buy is a new front.

**Open:** how a map is stored. A map saved as a world would break every time the generator's
version moves (TF28 is coming). Deepcut has to survive those changes: either its blocks are kept
whole inside its bounds, or the land under it is pinned. This decides how the map is built, so it
gets settled first.

## Power: the generator

Nothing in the back half of the map works until the generator runs: lights, perks, the Forge.
Starting it takes fuel, which you carry from the store and the mine. Once running, it burns fuel
over time, real combustion with real heat.

Keeping it fed is a job that has to keep being done, mid-round. In co-op, someone has to break off
from the fight. Solo, you have to choose when it's safe. If it runs dry, the lights go out, the
perks stop and the Forge goes cold until you refuel it.

## Perks

Bought from machines that need power, and kept until you go down. You lose them all when you do.

| Perk | Gives |
|---|---|
| **Thick Skin** | Take more hits before going down |
| **Quick Hands** | Faster reload and weapon swap |
| **Second Wind** | Solo: get back up once on your own. Co-op: revive others faster |
| **Long Legs** | Sprint longer, climb faster |
| **Steady** | Aim steadier, and headshots hit harder |
| **Iron Back** | Carry a third gun |

## Drops

A kill sometimes leaves a drop that glows for a few seconds. It works for the whole team.

| Drop | Effect |
|---|---|
| **Resupply** | Full ammo for everyone |
| **Cull** | Every creature on the map dies |
| **Double Pay** | Points doubled for 30 s |
| **Fortify** | Every barricade rebuilt |
| **Cold Snap** | Every creature frozen for a few seconds |

## Barricades

Every window and gap where creatures enter is boarded with planks. Creatures pull the planks
off, and you hold use to put them back, for points.

You can also **build your own**, from blocks the map provides (crates, stone, scrap), using
ordinary placing. What a wall is made of decides how long it lasts:
- wood goes fast, and burns
- stone holds, until a brute or a blast
- nothing stops a burrower coming up from underneath

The horde adapts to what you build. **Open:** whether building your own walls is in from the
first version, or only repairing the existing boards.

## Downs, revives and the end

When you lose your last hit you go **down**: on the ground, pistol only, bleeding out over
30 seconds. A teammate holding use on you brings you back. Solo, Second Wind gets you up once.
Everyone down at once ends the match.

The end screen shows:
- the round you reached
- kills and headshots
- points earned
- **what the horde evolved into**: the traits that beat you, round by round

## The secret

Deepcut hides a quest, unannounced and unmarked. Its steps are solved with what the universe
already does: heat something until it changes, mix what reacts, carry something somewhere it
matters. It ends in the made weapon, and in a reason for the town being the way it is.

Nothing in it needs a wiki: each step is a question that the world, looked at closely, answers.

## Solo and co-op

Solo is the main way it's played and tested. The creature count scales with players, so the
pressure feels the same alone or with four. Co-op adds roles: someone feeds the generator, someone
holds the window, someone revives. Points stay per player, so you each build your own loadout.

## What it asks of the universe

The broad areas this game needs from the public API, to be designed from this README:

- **Creatures with minds:** spawn a faunagen body, steer it toward a target, and let it break
  blocks. Native code does the pathing and the moving, the mod decides what to chase.
- **Bodies that take damage:** hits that remove cubes, and limbs that change how a body moves.
- **Health, downs and revives** for players.
- **Weapons:** hitscan and projectiles, ammo, aiming, and effects such as muzzle flashes and hits.
- **Buyable things in the world:** "hold to buy, 1500" on a door, a wall or a machine.
- **Zones:** which part of the map a player is in, and which parts are open.
- **A HUD from the mod:** points, the round, ammo, perks, prompts, and the end screen.
- **Matter from mods:** start a fire, place a substance, fuel and run a generator.
- **Sound.**
- **Maps:** a map that ships with the game, and a reset that returns to it.

## Not in the first version

- A second map. The first candidate is on a moon: low gravity, and air that sealed rooms must
  keep.
- Weapon attachments and cosmetics.
- Ranked play, leaderboards and anything online beyond playing with friends.
- Creatures beyond the five.

## Open questions

1. **Setting and gun feel:** modern firearms, or the universe's industrial flavour?
2. **Building your own walls:** in from the first version, or repairing the boards only?
3. **How a map is stored,** so Deepcut survives generator changes.
4. **The names:** Holdout, Horde and Deepcut are working titles.
