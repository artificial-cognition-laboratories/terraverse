# Today

_Written by axon from `.agents/control` after every run, 29 Dec 23:21. Don't edit; it's rewritten._

| | Control | Status | Report | When |
|---|---|---|---|---|
| … | ci | running | Master 86% (6/7), signal 5.5 → 3.6 min; a warm release's engine step 15.0 → 9.7 min on Linux, 15.5 → 10.6 on Windows, and apt's 14-min stalls cached away; only red is macOS Shell (GL 2.1), your call since 12-12 | 29 Dec 21:00 |
| ✓ | release | holds | terraverse v0.1.39 (tools in every material, graded rock, meadows) on Linux and Windows, 5 official mods published, site deployed; macOS Shell still red on GL 2.1 | 29 Dec 04:06 |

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

- shipped: terraverse@0.1.39, site
- held: none
- fixes: 0
- decisions: Committed the checkout's finished but uncommitted work and shipped it: meadows 893f7888a, sprints 203-204 35cbaecf6, Protocol bumped to 133 in 35cbaecf6: no bytes changed, but level/maxlevel mean grades now and an old client would refuse digs; 0.1.38 and 0.1.39 can't play together, Mods bumped together in 23401c1e1: materials 0.3.0, fauna 0.2.0, tools 0.3.0, furniture and stations 0.1.1 for their new pins; game, survival and poe servers override tools' pins to the checkout
