# Today

_Written by axon from `.agents/control` after every run, 1 Dec 13:45. Don't edit; it's rewritten._

| | Control | Status | Report | When |
|---|---|---|---|---|
| ⚠ | ci | drifted | Master red: Windows compile fixed (08f522ec, green), Linux TestMoves head-shake 3.9>1.5 from motion WIP still red, movement's; 0/2 green, 18.7 min signal | 30 Nov 21:27 |
| ⚠ | release | drifted | Nothing shipped: release skill restored (cfd04c96d); 300 s timeout too short to gate and deploy 16 commits | 1 Dec 03:01 |

## Needs you

- **ci**: Master red: Windows compile fixed (08f522ec, green), Linux TestMoves head-shake 3.9>1.5 from motion WIP still red, movement's; 0/2 green, 18.7 min signal
- **release**: Nothing shipped: release skill restored (cfd04c96d); 300 s timeout too short to gate and deploy 16 commits

## Vitals

| Vital | Now | Change | Worst | Measured |
|---|---|---|---|---|
| Test coverage | 85.6% | ▲ 0.4% better | apps/game/src/client 63.4% | 28 Nov 09:00 |
| Errors | 15 | ▼ 3 better | apps/game/library/matter 4 | 28 Nov 09:00 |
| Failing checks | 1 | · | .github/workflows 1 | 30 Nov 21:27 |
| Debt markers | 5 | ▼ 100 better | apps/game/src/client/app/shell/interface/src/game/inventory/CreativePanel.vue 1 | 28 Nov 14:16 |
| Duration | 1122s | ▼ 73.3s better | .github/workflows 1122s | 30 Nov 21:27 |

## State

**ci**

- greenRate: 0
- signalMinutes: 18.7
- runnerMinutes: 83
- red: release/linux: Unit tests (TestMoves.testBonesStayOut)

**release**

- shipped: none
- held: terraverse: skill restored tonight (cfd04c96d, unpushed); 16 commits since v0.1.21 need the gate, which does not fit the 300 s control timeout, site/launcher: changed since v0.1.21, same timeout
- fixes: 1
