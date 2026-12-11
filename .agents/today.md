# Today

_Written by axon from `.agents/control` after every run, 10 Dec 21:39. Don't edit; it's rewritten._

| | Control | Status | Report | When |
|---|---|---|---|---|
| ✗ | ci | needs-person | Master green (no runs since 12-09); Windows release stuck at ~10.5-13 min: zstd -19 is 2 min of it, but lowering it adds 6-17 MB to every player download, so it's the developer's call (asked in ci.md); parallel ctest tried, slower on Windows (207 vs 152 s), reverted | 10 Dec 21:30 |
| … | release | running | terraverse v0.1.32 (the far land, kept: sprint 151 phases 1-3) shipped; 1 fix: a kept-land sweep race that aborted processes starting together after a rebuild | 9 Dec 03:00 |

## Needs you

- **ci**: Master green (no runs since 12-09); Windows release stuck at ~10.5-13 min: zstd -19 is 2 min of it, but lowering it adds 6-17 MB to every player download, so it's the developer's call (asked in ci.md); parallel ctest tried, slower on Windows (207 vs 152 s), reverted

## Vitals

| Vital | Now | Change | Worst | Measured |
|---|---|---|---|---|
| Test coverage | 85.6% | ▲ 0.4% better | apps/game/src/client 63.4% | 28 Nov 09:00 |
| Errors | 15 | ▼ 3 better | apps/game/library/matter 4 | 28 Nov 09:00 |
| Failing checks | 0 | · | .github/workflows 0 | 10 Dec 21:30 |
| Debt markers | 5 | ▼ 100 better | apps/game/src/client/app/shell/interface/src/game/inventory/CreativePanel.vue 1 | 28 Nov 14:16 |
| Duration | 108s | ▼ 24s better | .github/workflows 108s | 10 Dec 21:30 |

## State

**ci**

- greenRate: 100
- signalMinutes: 1.8
- runnerMinutes: 31
- red: none

**release**

- shipped: terraverse@0.1.32
- held: none
- fixes: 1
- decisions: Committed the developer's uncommitted sprint 151 phases 1-3 (far tiles, plant shapes, river regions and lattice kept across releases; last edited 8 Dec 20:56, plan logs it measured and green) after build, test:hot, TestFar* and check:terragen 43/43 (410133860), Fixed a race in that work: processes starting together after a rebuild each remove_all the same stale kept folders and abort; sweep() tolerates entries vanishing (f87bad103)
