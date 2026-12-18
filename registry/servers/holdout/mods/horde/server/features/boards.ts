// Boarding up (sprint 186): hold F at a window to put a board back, paid up to the round's cap.
import type { MatchT } from "../match"
import type { PointsT } from "../shop/points"

export function Boards(opts: { match: MatchT; points: PointsT }) {
    opts.match.onBegin(yard => {
        for (const win of yard.windows)
            opts.match.offer({ min: win.boards[0]!, max: win.boards[win.boards.length - 1]! }, { text: "Hold F: board up", hold: 0.6 }, player => {
                if (!yard.board(win)) throw new Refused("It's boarded up.")
                opts.points.boarded(player)
            })
    })
}
