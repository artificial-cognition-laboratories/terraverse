# Today

_Written by axon from `.agents/control` after every run, 28 Dec 21:40. Don't edit; it's rewritten._

| | Control | Status | Report | When |
|---|---|---|---|---|
| … | ci | running | Master 100% (2/2); push/hot's warm build ~110 s → 5 s (warm signal 1.6 min; tonight's one push was cold, 5.5), push failures now name the broken line on the run page; last release still red on macOS Shell, your call since 12-12 | 28 Dec 21:00 |
| ✓ | release | holds | Nothing to ship: since v0.1.38 only CI's push.yml and notes changed; launcher, site and mods unchanged | 28 Dec 03:00 |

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

- shipped: none
- held: none
- fixes: 0
- decisions: No v0.1.39: since v0.1.38 only push.yml (CI hot job via sccache) and .agents/notes/ci.md changed (cd71b6f32, 70fc70198), nothing in the shipped game
