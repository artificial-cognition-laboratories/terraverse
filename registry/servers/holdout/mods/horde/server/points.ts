// Points (sprint 186): each player's own, for this match. Earned by hurting and killing, and by putting boards
// back; spent on the door, the shotgun and its shells. Shown on their HUD as they change.

export const PAY = { hit: 10, kill: 50, headshot: 80, board: 10 } as const
const BOARDS_A_ROUND = 8 // boards a player is paid for each round; more are free

export function Points() {
    const held = new Map<string, number>()
    const boarded = new Map<string, number>()
    const shown = (player: Player) => player.ui.hud("ui:counter", { label: "Points", value: of(player) }, { at: "top-left", as: "points" })
    function of(player: Player): number {
        return held.get(player.name) ?? 0
    }
    function add(player: Player, n: number): void {
        held.set(player.name, of(player) + n)
        shown(player)
    }

    return {
        of: of,
        add: add,
        /** Paid for, or refused saying how many more they need. */
        spend: (player: Player, n: number): void => {
            if (of(player) < n) throw new Refused(`${n - of(player)} more points.`)
            add(player, -n)
        },
        /** A board put back: paid up to the round's cap. */
        boarded: (player: Player): void => {
            const n = boarded.get(player.name) ?? 0
            boarded.set(player.name, n + 1)
            if (n < BOARDS_A_ROUND) add(player, PAY.board)
        },
        round: () => boarded.clear(),
        /** A new match: everyone back to nothing. */
        reset: (players: readonly Player[]) => {
            held.clear()
            boarded.clear()
            for (const p of players) shown(p)
        },
        show: shown,
    }
}

export type PointsT = ReturnType<typeof Points>
