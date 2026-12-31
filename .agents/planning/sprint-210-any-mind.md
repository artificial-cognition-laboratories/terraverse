# Sprint 210: a body for any mind

The second of the agents arc (`arc-agents.md`), agreed with Cody 31 December 2026. One body that a robotics mind runs on
raw signals and a language model runs on skills, with every mix between.

**The test.** Terry, on Haiku 5.5, gathers wood, makes a tool, lives through a night with zombies about and brings what it
was asked for. And a mind given only signals and muscles can dig, fight and craft with the same body.

## Decisions

- **Everything the world does to a body is a sense,** and so a stimulus: being hurt, a sound, a thing gained, night
  falling, a skill's end. Nothing has to be polled for.
- **One happening, two levels.** A *signal* is numbers (or sound, or a picture); a *described* sense is JSON a model reads.
  Both come from the one happening, so they can't disagree. A fit has either, both or neither.
- **Skills do nothing a muscle can't.** A skill presses the same controls, so a learned one can take its place, and what
  it did is recorded as muscles.
- **Every help is a switch, and off.** Reflexes (fight back, run, come up for air, get out of fire) are off in every
  preset. A fit says which a mind may use; the mind turns them on and off as it goes. The same for the body's memory.
- **A route that changes the world is allowed, a journey at a time:** `goTo { may: ["dig", "build"] }`. It counts what it
  costs, and what someone built is left alone unless it's told otherwise.
- **What doesn't exist isn't declared.** No hunger sense till there's hunger. `consume` is there, for when there's food.
- **Model calls are mocked** in every test (axon's mock engine). Haiku 5.5 only for the runs at the end, their cost told.

## Senses

| Sense | Signal | Described |
|---|---|---|
| Sight | `/vision` | `look`, `/blocks` |
| Motion | `/imu` | `/position`, and `is` in `self` |
| Hearing | `/hearing`, stereo sound | `/sounds`: what, which way, how far |
| Touch | `/touch`, by part of the body | `/contact` |
| Skeleton | `/joints` (there already: every bone), with speeds | |
| Pain | `/pain`: how hard, from where, which part | `/hurt`: what did it |
| Hands | `/hands` as a sense: what's held, by weight and wear | `/things`: gained, lost, broken |
| Surroundings | | `/around`: threats, night, weather |

## Phases

1. **Senses and switches.** The table above; a skill's end a stimulus; the fit's switches.
2. **Muscles.** What's held, strike, guard, aim; things moved between slots, and a grid's result taken.
3. **Hands.** `dig` `place` `use` `equip` `pickUp` `drop` `take` `put` `recipes` `craft` `smelt` `consume`.
4. **Staying alive.** `attack` `flee` `guard`, and the reflexes.
5. **Terry.** A language model where the keywords were, woken by stimuli, with a goal it keeps and can change.
6. **Getting there.** Routes that dig and build, that keep from threats; `explore`; gullies and far.
7. **Memory.** Named places, what was in a chest, where it died.
8. **Scenes.** A world, a place, a kit and an hour to start from; reset, score, record.

If the night runs short it's cut from the end: 8 to a reset and a score, 6 without gullies and far. 1 to 5 are the platform.

## Checks

- Each sense and skill against a real headless world (`check:body`), a mind's own way in: the pipe.
- One happening played at both levels, and the two agree.
- The site's `docs/agents` with each phase.

## Not in it

Hunger, depth, stepped time (nothing here may block it), vehicles.
