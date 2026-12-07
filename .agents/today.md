# Today

_Written by axon from `.agents/control` after every run, 6 Dec 22:12. Don't edit; it's rewritten._

| | Control | Status | Report | When |
|---|---|---|---|---|
| ✓ | ci | holds | Master 3/3 green, signal 1.7 min; the release's steps are now scripts anyone runs (158 YAML lines out), proven warm on all 3 platforms, packages within 4 KB | 6 Dec 22:12 |
| ✓ | release | holds | terraverse v0.1.29 (the far land, stood up: sprint 146 committed and shipped) and site shipped; no fixes needed | 6 Dec 03:25 |

## Vitals

| Vital | Now | Change | Worst | Measured |
|---|---|---|---|---|
| Test coverage | 85.6% | ▲ 0.4% better | apps/game/src/client 63.4% | 28 Nov 09:00 |
| Errors | 15 | ▼ 3 better | apps/game/library/matter 4 | 28 Nov 09:00 |
| Failing checks | 0 | ▼ 1 better | .github/workflows 0 | 6 Dec 22:12 |
| Debt markers | 5 | ▼ 100 better | apps/game/src/client/app/shell/interface/src/game/inventory/CreativePanel.vue 1 | 28 Nov 14:16 |
| Duration | 102s | ▼ 1020s better | .github/workflows 102s | 6 Dec 22:12 |

## State

**ci**

- greenRate: 100
- signalMinutes: 1.7
- runnerMinutes: 140
- red: none

**release**

- shipped: terraverse@0.1.29, site
- held: none
- fixes: 0
- decisions: Committed the developer's uncommitted sprint 146 far-view work (idle since 4 Dec, plan logged all phases done; built, TestFar/FarPass/FarRelief/FarPalette/Planetarium green) and shipped it (cd18a6907), Site redeployed: 4e2681a5b's docs change was after the last site run in arc history
