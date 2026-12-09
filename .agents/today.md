# Today

_Written by axon from `.agents/control` after every run, 9 Dec 21:31. Don't edit; it's rewritten._

| | Control | Status | Report | When |
|---|---|---|---|---|
| ✓ | ci | holds | Master 3/3 green, signal 1.8 min; last Node 20 action gone (msvc-dev-cmd → msvc-env.sh, proven twice: Windows 10.4 min, sccache 100%, packages within 1 KB) | 9 Dec 21:31 |
| … | release | running | terraverse v0.1.32 (the far land, kept: sprint 151 phases 1-3) shipped; 1 fix: a kept-land sweep race that aborted processes starting together after a rebuild | 9 Dec 03:00 |

## Vitals

| Vital | Now | Change | Worst | Measured |
|---|---|---|---|---|
| Test coverage | 85.6% | ▲ 0.4% better | apps/game/src/client 63.4% | 28 Nov 09:00 |
| Errors | 15 | ▼ 3 better | apps/game/library/matter 4 | 28 Nov 09:00 |
| Failing checks | 0 | ▼ 37 better | .github/workflows 0 | 9 Dec 21:31 |
| Debt markers | 5 | ▼ 100 better | apps/game/src/client/app/shell/interface/src/game/inventory/CreativePanel.vue 1 | 28 Nov 14:16 |
| Duration | 108s | ▼ 792s better | .github/workflows 108s | 9 Dec 21:31 |

## State

**ci**

- greenRate: 100
- signalMinutes: 1.8
- runnerMinutes: 104
- red: none

**release**

- shipped: terraverse@0.1.32
- held: none
- fixes: 1
- decisions: Committed the developer's uncommitted sprint 151 phases 1-3 (far tiles, plant shapes, river regions and lattice kept across releases; last edited 8 Dec 20:56, plan logs it measured and green) after build, test:hot, TestFar* and check:terragen 43/43 (410133860), Fixed a race in that work: processes starting together after a rebuild each remove_all the same stale kept folders and abort; sweep() tolerates entries vanishing (f87bad103)
