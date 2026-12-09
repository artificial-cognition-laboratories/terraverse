# Today

_Written by axon from `.agents/control` after every run, 8 Dec 21:39. Don't edit; it's rewritten._

| | Control | Status | Report | When |
|---|---|---|---|---|
| … | ci | running | Master green, 7/8 = 88% (the red: v0.1.31's Windows compile, fixed upstream); launcher.yml and release.yml off Node 20 (d48fca939), branch-proven warm, packages within 8 KB; msvc-dev-cmd is the last Node 20 annotation; signal 1.9 min | 8 Dec 21:00 |
| ✓ | release | holds | terraverse v0.1.31 (the far land, surveyed: sprint 149) and launcher v0.1.13 shipped; 2 fixes: TestFarCost on Windows, a terragen streams use-after-free behind intermittent slow-test segfaults | 8 Dec 04:22 |

## Vitals

| Vital | Now | Change | Worst | Measured |
|---|---|---|---|---|
| Test coverage | 85.6% | ▲ 0.4% better | apps/game/src/client 63.4% | 28 Nov 09:00 |
| Errors | 15 | ▼ 3 better | apps/game/library/matter 4 | 28 Nov 09:00 |
| Failing checks | 12.5 | ▼ 20.5 better | .github/workflows 12.5 | 8 Dec 21:39 |
| Debt markers | 5 | ▼ 100 better | apps/game/src/client/app/shell/interface/src/game/inventory/CreativePanel.vue 1 | 28 Nov 14:16 |
| Duration | 114s | ▼ 954s better | .github/workflows 114s | 8 Dec 21:39 |

## State

**ci**

- greenRate: 88
- signalMinutes: 1.9
- runnerMinutes: 168
- red: none

**release**

- shipped: terraverse@0.1.31, launcher@0.1.13
- held: none
- fixes: 2
- decisions: Committed the developer's uncommitted sprint 149 (far land surveyed) and sprint 150 phase 0 work, last edited 7 Dec 15:52, sprint 149 logged closed and seen in game (68676f1ed), Fixed a pre-existing heap use-after-free in terragen streams (makeChoice/joinOf branch pointers outliving their regions) that segfaulted the slow gate; land byte-identical (5aa30ca61), Shipped launcher 0.1.13 with no app change, only its new CI release scripts, to prove the scripted path (8810dbb14)
