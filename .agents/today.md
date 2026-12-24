# Today

_Written by axon from `.agents/control` after every run, 24 Dec 04:08. Don't edit; it's rewritten._

| | Control | Status | Report | When |
|---|---|---|---|---|
| ✗ | ci | needs-person | Master 20% (4/5 red): macOS Build terra red fixed (terra view/ guard vs /private/var, bf6214a7b) but unpushed behind your bc41311b1; macOS arm64 got no GitHub runner 4 times tonight, Linux/Windows warm 10.8/12.3 min | 23 Dec 22:48 |
| ⚠ | release | drifted | terraverse v0.1.37 (far view batched, small plants instanced) on Linux and Windows after fixing master's build (NearArena left out of bc41311b1); macOS red on a curl link error | 24 Dec 04:08 |

## Needs you

- **ci**: Master 20% (4/5 red): macOS Build terra red fixed (terra view/ guard vs /private/var, bf6214a7b) but unpushed behind your bc41311b1; macOS arm64 got no GitHub runner 4 times tonight, Linux/Windows warm 10.8/12.3 min
- **release**: terraverse v0.1.37 (far view batched, small plants instanced) on Linux and Windows after fixing master's build (NearArena left out of bc41311b1); macOS red on a curl link error

## Vitals

| Vital | Now | Change | Worst | Measured |
|---|---|---|---|---|
| Test coverage | 85.6% | ▲ 0.4% better | apps/game/src/client 63.4% | 28 Nov 09:00 |
| Errors | 15 | ▼ 3 better | apps/game/library/matter 4 | 28 Nov 09:00 |
| Failing checks | 80 | ▲ 55 worse | .github/workflows 80 | 23 Dec 22:48 |
| Debt markers | 5 | ▼ 100 better | apps/game/src/client/app/shell/interface/src/game/inventory/CreativePanel.vue 1 | 28 Nov 14:16 |
| Duration | 216s | ▲ 30s worse | .github/workflows 216s | 23 Dec 22:48 |

## State

**ci**

- greenRate: 20
- signalMinutes: 3.6
- runnerMinutes: 86
- red: release: macos (Build terra: terra view/ guard vs /private/var; fixed in bf6214a7b, unpushed)

**release**

- shipped: terraverse@0.1.37
- held: none
- fixes: 1
- decisions: Shipped from a worktree of HEAD via release:tag; the checkout holds live uncommitted work (Delve, making, sprint 201), not touched, and its master is 3 commits behind origin, Committed the staged NearArena stride change bc41311b1 left out, unaltered: master did not compile without it (7d6169291), game.magic (matter step < 12 ms) and game.aircraft (load in 120 s) failed under a parallel agent build at load 12; both pass alone, no change made, macOS red at Build the engine: curl symbols unresolved linking httpfetch.cpp and colorize.cpp; shipped Linux and Windows without it
