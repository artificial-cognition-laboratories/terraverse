// Holdout's music (sprint 187): Shredder (assets/music, credited in the game's CREDITS.md), round and round for
// everyone who comes, in place of the game's own playlist.
export function Music() {
    game.players.on("join", player => player.ui.music("horde:shredder"))
}
