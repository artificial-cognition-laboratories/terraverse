# Today

_Written by axon from `.agents/control` after every run, 3 Dec 03:42. Don't edit; it's rewritten._

| | Control | Status | Report | When |
|---|---|---|---|---|
| ✓ | ci | holds | Master green again (0% → 67%, latest of both workflows green) after movement's TestMoves fix; 17.8 min signal, 133 runner min/day | 2 Dec 21:00 |
| ✓ | release | holds | terraverse v0.1.23 shipped (relay and hole-punching fix); staged terragen restructure left in checkout, unshipped | 3 Dec 03:34 |

## Vitals

| Vital | Now | Change | Worst | Measured |
|---|---|---|---|---|
| Test coverage | 85.6% | ▲ 0.4% better | apps/game/src/client 63.4% | 28 Nov 09:00 |
| Errors | 15 | ▼ 3 better | apps/game/library/matter 4 | 28 Nov 09:00 |
| Failing checks | 33 | ▲ 32 worse | .github/workflows 33 | 2 Dec 21:00 |
| Debt markers | 5 | ▼ 100 better | apps/game/src/client/app/shell/interface/src/game/inventory/CreativePanel.vue 1 | 28 Nov 14:16 |
| Duration | 1068s | ▼ 168.5s better | .github/workflows 1068s | 2 Dec 21:00 |

## State

**ci**

- greenRate: 67
- signalMinutes: 17.8
- runnerMinutes: 133
- red: none

**release**

- shipped: terraverse@0.1.23
- held: none
- fixes: 0
- decisions: gated and tagged v0.1.23 from a clean worktree of bdec63e9e, leaving the staged terragen restructure in the checkout uncommitted and unshipped (5f153e724)
