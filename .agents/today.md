# Today

_Written by axon from `.agents/control` after every run, 16 Dec 21:00. Don't edit; it's rewritten._

| | Control | Status | Report | When |
|---|---|---|---|---|
| ✗ | ci | needs-person | v0.1.34 shipped green on Linux, Windows, mods; master 67% only because macOS Shell (GL 2.1) still waits on your call since 12-12; signal 3.8 min, 57 runner min/day | 16 Dec 21:00 |
| ✓ | release | holds | terraverse v0.1.34 shipped (plants you can work: sprints 171-172) on Linux and Windows; macOS Shell still red on GL 2.1, as before | 16 Dec 03:28 |

## Needs you

- **ci**: v0.1.34 shipped green on Linux, Windows, mods; master 67% only because macOS Shell (GL 2.1) still waits on your call since 12-12; signal 3.8 min, 57 runner min/day

## Vitals

| Vital | Now | Change | Worst | Measured |
|---|---|---|---|---|
| Test coverage | 85.6% | ▲ 0.4% better | apps/game/src/client 63.4% | 28 Nov 09:00 |
| Errors | 15 | ▼ 3 better | apps/game/library/matter 4 | 28 Nov 09:00 |
| Failing checks | 33 | ▲ 33 worse | .github/workflows 33 | 16 Dec 21:00 |
| Debt markers | 5 | ▼ 100 better | apps/game/src/client/app/shell/interface/src/game/inventory/CreativePanel.vue 1 | 28 Nov 14:16 |
| Duration | 228s | ▲ 120s worse | .github/workflows 228s | 16 Dec 21:00 |

## State

**ci**

- greenRate: 67
- signalMinutes: 3.8
- runnerMinutes: 57
- red: release: macos Shell (GL 2.1 can't compile the planet shader; the developer's call)

**release**

- shipped: terraverse@0.1.34
- held: none
- fixes: 0
- decisions: Committed the developer's uncommitted sprints 171 (plants worked) and 172 (terragen lab) as one commit, built, gate green (e4002422d), No TF world-code bump: terragen goldens unmoved; new ground plants only in unvisited land of old worlds, as noted in the release notes (a283155e9)
