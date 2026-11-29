# Today

_Written by axon from `.agents/control` after every run, 29 Nov 21:01. Don't edit; it's rewritten._

| | Control | Status | Report | When |
|---|---|---|---|---|
| ✓ | ci | holds | Master green; 67% over 24 h (4/6), signal 12.7 min (fast job 0.5), 270 runner min/day; measured only, no new step | 29 Nov 21:00 |
| ✓ | release | holds | Shipped terraverse 0.1.21; launcher and site unchanged | 29 Nov 03:24 |
| ✗ | agentsmd.vue | invalid | no defineControl({...}) call in <script setup> | |

## Needs you

- **agentsmd.vue** can't be read: no defineControl({...}) call in <script setup>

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

- shipped: terraverse@0.1.21
- held: none
- fixes: 0
