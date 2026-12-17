# Sprint 179: the first enemies

**Built (16 Dec 2026), as Cody narrowed it:** "just add zombies and skeletons to our faunagen... theyre just another
creature kind... we dont need player death... able to attack the player, enemies follow the player when near."
A third plan, `biped` (genes: height, build, gaunt, legs, hunch, arms, arms held, head, neck, lurch; its
carriage `carry::Biped`: an upright trunk, arms swinging or held out, a blow); presets zombie, skeleton and ghoul,
the first two in `@terraverse/fauna`. A species' `temper` (`server/game/creatures/temper.h`: calm, shy, hostile)
is the mod's, and the lab's "In game" list sets it. A hostile one looks about every 0.3 s for a player in sight
within 16 m, chases at 0.9 of its top speed, remembers them 5 s, and in reach strikes every 1.4 s: the blow
reaches its client as the object's animation (its length), and lands as a knock (`SendPlayerSpeed`), no harm.
The lab's Strike button plays the blow. Not done from the plan below: player health and death, hurt flashes,
falling dead.

Asked for by Cody, 16 Dec 2026: "lets see if we can get our first enemy creatures in. zombies, skeletons, things
like that. they can serve as the first enemies. well want to program in health for our creatures, being able to
hit and kill them."

**The measure:** in survival, Cody hatches a walker of the dead from its egg. It turns, shambles at them on two legs
and swings; each hit they take shows on the HUD, and enough of them kill them and they wake at spawn. They fight back,
each hit flashing it and knocking it back, and enough of those kill it: it falls and stays a moment, then it's gone.
A skeleton is the same creature with other genes: taller, gaunt, quicker, weaker.

## Decisions

- **A third body plan: two legs** (`library/life/fauna`, beside the four-legged plan and the bird). Its genes are
  height, build, hunch, arm length, a lurch (one leg dragging: the shamble), and gauntness (flesh over the bones,
  down to none). Its rig has arms that swing against the legs and reach forward to strike. Walker's footfalls and
  IK serve two feet as they serve four. Zombies and skeletons are **presets of that plan, not code**; the lab finds
  them and keeps them in `@terraverse/fauna` as it keeps the deer. Their look is ours (grey and hunched; bone-white
  and thin), and nothing resembling another game's.
- **A creature's temper is data** (`CreatureDef.temper`, a table native reads): `calm` (wanders, never runs), `shy`
  (runs when hurt: today's creatures) and `hostile` (sees a player within its range with nothing in the way, goes
  after them at its chase share of top speed, and strikes within reach). Each row says how far it sees, how fast it
  chases, how long it remembers and how often it strikes. A mod picks the temper, and native runs the behaviour
  (it's per tick and across many creatures).
- **A strike's damage comes from the body**: mass and arm, so a big one hits harder and a gaunt one less. It knocks
  the player back. Nothing per species is authored beyond the genes.
- **The player's health is native**, using the engine's HP that's already there (`player_sao`): hurt by strikes
  (and later by falls and heat), shown on the HUD in the Vue kit, death as a screen with Respawn, waking at
  spawn. Creative takes no damage.
- **Hitting creatures**: the hand's punch, as now, plus a hurt flash on the client, knockback by the hit and an
  armour group from the body (gaunt: hard to hurt by a blow? kept simple: fleshy 100 for now). A tool's damage is
  `tool × material`, later, with breaking; until then a held item hits as a hand (TEMP).
- **Death**: it falls (its rig slumps), lies there 2 s, then it's gone. No drops yet (TEMP until items are form ×
  material).
- **Spawning stays by egg** this sprint. Spawning in the dark at night is the next step once enemies feel right,
  and where and when is a mod's rule over a native verb.

## Stages

1. The two-legged plan in the library and the lab: genes, rig, walk, swing; zombie and skeleton presets found by eye.
2. Tempers: the table, `hostile`'s sight, chase and strike, on the server; the creatures check grows a hostile case.
3. The player's health: damage, the HUD, death and respawn.
4. Hitting back: flash, knockback, the fall on death.

## Not doing

Ranged attacks (a skeleton's bow waits for items), burning in daylight, natural spawning, drops, armour, and AI
beyond see, chase and strike.
