# Today

_Written by axon from `.agents/control` after every run, 22 Dec 09:45. Don't edit; it's rewritten._

| | Control | Status | Report | When |
|---|---|---|---|---|
| ✗ | ci | needs-person | push/hot red 2 days (libzip missing server-only after sprint C) fixed, green in 2.3 min; master 75%, signal 3.1 min, 15 runner min/day; macOS Shell still awaits your call since 12-12 | 22 Dec 09:45 |
| … | release | running | terraverse v0.1.34 shipped (plants you can work: sprints 171-172) on Linux and Windows; macOS Shell still red on GL 2.1, as before | 22 Dec 09:40 |

## Needs you

- **ci**: push/hot red 2 days (libzip missing server-only after sprint C) fixed, green in 2.3 min; master 75%, signal 3.1 min, 15 runner min/day; macOS Shell still awaits your call since 12-12

## Vitals

| Vital | Now | Change | Worst | Measured |
|---|---|---|---|---|
| Test coverage | 85.6% | ▲ 0.4% better | apps/game/src/client 63.4% | 28 Nov 09:00 |
| Errors | 15 | ▼ 3 better | apps/game/library/matter 4 | 28 Nov 09:00 |
| Failing checks | 25 | ▼ 8 better | .github/workflows 25 | 22 Dec 09:45 |
| Debt markers | 5 | ▼ 100 better | apps/game/src/client/app/shell/interface/src/game/inventory/CreativePanel.vue 1 | 28 Nov 14:16 |
| Duration | 186s | ▲ 72s worse | .github/workflows 186s | 22 Dec 09:45 |

## State

**ci**

- greenRate: 75
- signalMinutes: 3.1
- runnerMinutes: 15
- red: release: macos Shell (GL 2.1 can't compile the planet shader; the developer's call)

**release**

- shipped: terraverse@0.1.34
- held: none
- fixes: 0
- decisions: Committed the developer's uncommitted sprints 171 (plants worked) and 172 (terragen lab) as one commit, built, gate green (e4002422d), No TF world-code bump: terragen goldens unmoved; new ground plants only in unvisited land of old worlds, as noted in the release notes (a283155e9)
