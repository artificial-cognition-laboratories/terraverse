# Today

_Written by axon from `.agents/control` after every run, 3 Dec 21:01. Don't edit; it's rewritten._

| | Control | Status | Report | When |
|---|---|---|---|---|
| ⚠ | ci | drifted | Master green, but green rate 67% → 63% (3 reds, all fixed upstream); signal 17.8 → 15.0 min; no CI step of mine landed tonight | 3 Dec 21:01 |
| ✓ | release | holds | terraverse v0.1.25, launcher v0.1.11 and site shipped; v0.1.24 failed Linux CI, fixed in 0.1.25 | 3 Dec 13:50 |

## Needs you

- **ci**: Master green, but green rate 67% → 63% (3 reds, all fixed upstream); signal 17.8 → 15.0 min; no CI step of mine landed tonight

## Vitals

| Vital | Now | Change | Worst | Measured |
|---|---|---|---|---|
| Test coverage | 85.6% | ▲ 0.4% better | apps/game/src/client 63.4% | 28 Nov 09:00 |
| Errors | 15 | ▼ 3 better | apps/game/library/matter 4 | 28 Nov 09:00 |
| Failing checks | 37 | ▲ 32 worse | .github/workflows 37 | 3 Dec 21:01 |
| Debt markers | 5 | ▼ 100 better | apps/game/src/client/app/shell/interface/src/game/inventory/CreativePanel.vue 1 | 28 Nov 14:16 |
| Duration | 900s | ▼ 326.4s better | .github/workflows 900s | 3 Dec 21:01 |

## State

**ci**

- greenRate: 63
- signalMinutes: 15
- runnerMinutes: 325
- red: none

**release**

- shipped: terraverse@0.1.25, launcher@0.1.11, site
- held: none
- fixes: 1
- decisions: v0.1.24 failed Linux CI (size_t in powertrain.h); fixed in 981f853ff and shipped as v0.1.25 (c4caa2fe8), vehicles mod left at its new unpublished 0.1.0 for CI to publish
