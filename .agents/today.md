# Today

_Written by axon from `.agents/control` after every run, 30 Nov 03:00. Don't edit; it's rewritten._

| | Control | Status | Report | When |
|---|---|---|---|---|
| ✓ | ci | holds | Master green; 67% over 24 h (4/6), signal 12.7 min (fast job 0.5), 270 runner min/day; measured only, no new step | 29 Nov 21:00 |
| ✗ | release | needs-person | Nothing shipped: the release skill was deleted (bc8d7dad3) and sprint 133 work sits on ci/fast-tier, not master | 30 Nov 03:00 |

## Needs you

- **release**: Nothing shipped: the release skill was deleted (bc8d7dad3) and sprint 133 work sits on ci/fast-tier, not master

## Vitals

| Vital | Now | Change | Worst | Measured |
|---|---|---|---|---|
| Test coverage | 85.6% | ▲ 0.4% better | apps/game/src/client 63.4% | 28 Nov 09:00 |
| Errors | 15 | ▼ 3 better | apps/game/library/matter 4 | 28 Nov 09:00 |
| Failing checks | 0.3 | ▼ 0.7 better | .github/workflows 0.3 | 29 Nov 21:00 |
| Debt markers | 5 | ▼ 100 better | apps/game/src/client/app/shell/interface/src/game/inventory/CreativePanel.vue 1 | 28 Nov 14:16 |
| Duration | 762s | ▼ 453.8s better | .github/workflows 762s | 29 Nov 21:00 |

## State

**ci**

- greenRate: 67
- signalMinutes: 12.7
- runnerMinutes: 270
- red: none

**release**

- shipped: none
- held: terraverse: release skill missing (.agents/skills/release/SKILL.md deleted in bc8d7dad3); new work is on ci/fast-tier, not master
- fixes: 0
