# Today

_Written by axon from `.agents/control` after every run, 7 Dec 21:45. Don't edit; it's rewritten._

| | Control | Status | Report | When |
|---|---|---|---|---|
| ✓ | ci | holds | Master 4/4 green; milestone 6 done (launcher.yml now scripts, proven twice, builds within 3 KB); push.yml off Node 20; signal 8.5 min only because a slow Ubuntu mirror held the launcher's apt 12 min | 7 Dec 21:45 |
| ✓ | release | holds | terraverse v0.1.30 (the far land at flying speed: sprints 147 and 148 committed and shipped); no fixes needed | 7 Dec 03:27 |

## Vitals

| Vital | Now | Change | Worst | Measured |
|---|---|---|---|---|
| Test coverage | 85.6% | ▲ 0.4% better | apps/game/src/client 63.4% | 28 Nov 09:00 |
| Errors | 15 | ▼ 3 better | apps/game/library/matter 4 | 28 Nov 09:00 |
| Failing checks | 0 | ▼ 1 better | .github/workflows 0 | 7 Dec 21:44 |
| Debt markers | 5 | ▼ 100 better | apps/game/src/client/app/shell/interface/src/game/inventory/CreativePanel.vue 1 | 28 Nov 14:16 |
| Duration | 510s | ▼ 612s better | .github/workflows 510s | 7 Dec 21:44 |

## State

**ci**

- greenRate: 100
- signalMinutes: 8.5
- runnerMinutes: 97
- red: none

**release**

- shipped: terraverse@0.1.30
- held: none
- fixes: 0
- decisions: Committed the developer's uncommitted sprint 147/148 far-view and terragen work (last edited 02:07, both plans log their phases done; built, TestFar/FarAhead/FarPalette/FarPass/FarRelief/Planetarium, test:hot and check:terragen 43/43 green) and shipped it (91db7af44, build.sh -j fix 3e2fd38ff), release:wait hit a GitHub HTTP 500 mid-build; re-ran it, no rebuild needed
