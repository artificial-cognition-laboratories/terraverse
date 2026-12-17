// Horde: Holdout's rules. Rounds of undead against whoever holds the arena. Nothing here yet
// but the greeting: what it needs from the API is planned in the server's README.md.
// What's available here: https://terraverse.arclabs.it/docs/mods/server

game.players.on("join", player => player.tell(`Hold out, ${player.name}.`))
