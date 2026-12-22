# Today

_Written by axon from `.agents/control` after every run, 22 Dec 21:01. Don't edit; it's rewritten._

| | Control | Status | Report | When |
|---|---|---|---|---|
| ✗ | ci | needs-person | Master 58% (release-day churn; Windows reds already fixed), signal 4.8 min, 298 runner min; only red left is macOS Shell, awaiting your call since 12-12 | 22 Dec 21:01 |
| ✓ | release | holds | terraverse v0.1.35 (creatures, magic, holdout) shipped on Linux and Windows after 4 Windows fixes; site deployed; macOS Shell still red on GL 2.1 | 22 Dec 11:59 |

## Needs you

- **ci**: Master 58% (release-day churn; Windows reds already fixed), signal 4.8 min, 298 runner min; only red left is macOS Shell, awaiting your call since 12-12

## Vitals

| Vital | Now | Change | Worst | Measured |
|---|---|---|---|---|
| Test coverage | 85.6% | ▲ 0.4% better | apps/game/src/client 63.4% | 28 Nov 09:00 |
| Errors | 15 | ▼ 3 better | apps/game/library/matter 4 | 28 Nov 09:00 |
| Failing checks | 42 | ▲ 9 worse | .github/workflows 42 | 22 Dec 21:01 |
| Debt markers | 5 | ▼ 100 better | apps/game/src/client/app/shell/interface/src/game/inventory/CreativePanel.vue 1 | 28 Nov 14:16 |
| Duration | 288s | ▲ 174s worse | .github/workflows 288s | 22 Dec 21:01 |

## State

**ci**

- greenRate: 58
- signalMinutes: 4.8
- runnerMinutes: 298
- red: release: macos (GL 2.1; cancelled at 15 min; the developer's call)

**release**

- shipped: terraverse@0.1.35, site
- held: none
- fixes: 7
- decisions: Committed the developer's staged creature calls/punches work and its faunagen fix (081c7b93c), Updated stale planetarium floor (40) and lab knob-order tests (e83bfe064), Bumped tools 0.2.1 and vehicles 0.2.2 for re-baked art (cf8a32e79), Shipped from a worktree of HEAD via release:tag since the checkout was being edited live
