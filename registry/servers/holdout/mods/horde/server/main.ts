// Horde: Holdout's rules (sprint 186, a first playable; the whole game is the server's README.md). One match at a
// time: the yard built new, the players in it with a pistol, round after round of the undead. Dead, you're out
// till the next round; everyone dead at once is the end, a summary, then a new match.
//
// This file is the game's parts and how they're wired, nothing else: each feature registers its own prompts,
// events and commands. The numbers it's balanced by are rules.ts.
import { Admin } from "./features/admin"
import { Boards } from "./features/boards"
import { Joining } from "./features/joining"
import { Music } from "./features/music"
import { Scoring } from "./features/scoring"
import { Store } from "./features/store"
import { Match } from "./match"
import { Points } from "./shop/points"
import { Wall } from "./shop/wall"

// the game's creatures are its own, and the dead wait for the round
game.worlds.wild(false)
game.players.respawning(false, "Out until the next round.")

const points = Points({ changed: player => wall.refresh(player) })
const wall = Wall({ points: points })
const match = Match({ points: points, wall: wall })
const scoring = Scoring({ match: match, points: points })

Boards({ match: match, points: points })
Store({ match: match, points: points, wall: wall })
Joining({ match: match, scoring: scoring })
Admin({ match: match, wall: wall })
Music()
