# Today

_Written by axon from `.agents/control` after every run, 30 Dec 21:07. Don't edit; it's rewritten._

| | Control | Status | Report | When |
|---|---|---|---|---|
| … | ci | running | Master 86% (6/7), signal 5.5 → 3.6 min; a warm release's engine step 15.0 → 9.7 min on Linux, 15.5 → 10.6 on Windows, and apt's 14-min stalls cached away; only red is macOS Shell (GL 2.1), your call since 12-12 | 30 Dec 21:00 |
| ✓ | release | holds | terraverse v0.1.40 (weapons, armour, films, agents that find their way) on Linux and Windows, 3 official mods published, site deployed; one Windows compile fix; macOS still red, not published | 30 Dec 04:36 |

## Vitals

| Vital | Now | Change | Worst | Measured |
|---|---|---|---|---|
| Test coverage | 85.6% | ▲ 0.4% better | apps/game/src/client 63.4% | 28 Nov 09:00 |
| Errors | 15 | ▼ 3 better | apps/game/library/matter 4 | 28 Nov 09:00 |
| Failing checks | 14 | ▼ 66 better | .github/workflows 14 | 29 Dec 23:21 |
| Debt markers | 5 | ▼ 100 better | apps/game/src/client/app/shell/interface/src/game/inventory/CreativePanel.vue 1 | 28 Nov 14:16 |
| Duration | 216s | · | .github/workflows 216s | 29 Dec 23:21 |

## State

**ci**

- greenRate: 86
- signalMinutes: 3.6
- runnerMinutes: 353
- red: release: macos Shell (GL 2.1 driver vs the planet shader; developer question since 12-12)

**release**

- shipped: terraverse@0.1.40, site
- held: none
- fixes: 1
- decisions: Committed the checkout's finished but uncommitted work and shipped it: armour, films and weapons (sprints 205, 207, 208) a28fc2b2b; agents' fit, skills and paths (sprint 209) 29ce7df10, though its 2 km and ten-body goals are not met, Mods bumped in 9c7f1f850: armour 0.1.0 (new), arms 0.2.0, tools 0.4.0; armour pins tools 0.4.0 and Holdout now overrides fauna and materials to the checkout's, atlas_window's 50 ms budget missed once at 50.28 ms with 32 tests side by side, 3 of 3 alone; left as it is
