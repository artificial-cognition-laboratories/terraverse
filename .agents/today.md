# Today

_Written by axon from `.agents/control` after every run, 29 Dec 07:42. Don't edit; it's rewritten._

| | Control | Status | Report | When |
|---|---|---|---|---|
| ✗ | ci | failed | lost: the daemon that started it stopped before it ended | 29 Dec 07:42 |
| ✓ | release | holds | terraverse v0.1.39 (tools in every material, graded rock, meadows) on Linux and Windows, 5 official mods published, site deployed; macOS Shell still red on GL 2.1 | 29 Dec 04:06 |

## Needs you

- **ci**: lost: the daemon that started it stopped before it ended

## Vitals

| Vital | Now | Change | Worst | Measured |
|---|---|---|---|---|
| Test coverage | 85.6% | ▲ 0.4% better | apps/game/src/client 63.4% | 28 Nov 09:00 |
| Errors | 15 | ▼ 3 better | apps/game/library/matter 4 | 28 Nov 09:00 |
| Failing checks | 0 | ▼ 25 better | .github/workflows 0 | 28 Dec 21:40 |
| Debt markers | 5 | ▼ 100 better | apps/game/src/client/app/shell/interface/src/game/inventory/CreativePanel.vue 1 | 28 Nov 14:16 |
| Duration | 330s | ▲ 144s worse | .github/workflows 330s | 28 Dec 21:40 |

## State

**ci**

- greenRate: 100
- signalMinutes: 5.5
- runnerMinutes: 63
- red: release: macos Shell (GL 2.1 driver vs the planet shader; developer question since 12-12)

**release**

- shipped: terraverse@0.1.39, site
- held: none
- fixes: 0
- decisions: Committed the checkout's finished but uncommitted work and shipped it: meadows 893f7888a, sprints 203-204 35cbaecf6, Protocol bumped to 133 in 35cbaecf6: no bytes changed, but level/maxlevel mean grades now and an old client would refuse digs; 0.1.38 and 0.1.39 can't play together, Mods bumped together in 23401c1e1: materials 0.3.0, fauna 0.2.0, tools 0.3.0, furniture and stations 0.1.1 for their new pins; game, survival and poe servers override tools' pins to the checkout
