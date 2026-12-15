# Today

_Written by axon from `.agents/control` after every run, 15 Dec 11:22. Don't edit; it's rewritten._

| | Control | Status | Report | When |
|---|---|---|---|---|
| ✗ | ci | needs-person | Sprint 170 checked on all platforms: windows green; linux red on 2 far tests its plan settles at the FAR_FORMAT bump; mods red only on tools/vehicles bumps (registry 500s gone, 0/80); macOS got no GitHub runner twice; release control stuck 5 days | 14 Dec 21:39 |
| … | release | running | terraverse v0.1.32 (the far land, kept: sprint 151 phases 1-3) shipped; 1 fix: a kept-land sweep race that aborted processes starting together after a rebuild | 15 Dec 11:17 |

## Needs you

- **ci**: Sprint 170 checked on all platforms: windows green; linux red on 2 far tests its plan settles at the FAR_FORMAT bump; mods red only on tools/vehicles bumps (registry 500s gone, 0/80); macOS got no GitHub runner twice; release control stuck 5 days

## Vitals

| Vital | Now | Change | Worst | Measured |
|---|---|---|---|---|
| Test coverage | 85.6% | ▲ 0.4% better | apps/game/src/client 63.4% | 28 Nov 09:00 |
| Errors | 15 | ▼ 3 better | apps/game/library/matter 4 | 28 Nov 09:00 |
| Failing checks | 50 | ▲ 50 worse | .github/workflows 50 | 14 Dec 21:39 |
| Debt markers | 5 | ▼ 100 better | apps/game/src/client/app/shell/interface/src/game/inventory/CreativePanel.vue 1 | 28 Nov 14:16 |
| Duration | 126s | ▼ 384s better | .github/workflows 126s | 14 Dec 21:39 |

## State

**ci**

- greenRate: 50
- signalMinutes: 2.1
- runnerMinutes: 43
- red: release: linux Unit tests (TestFarFormat, TestFarLevels: sprint 170 red by plan until its FAR_FORMAT/TF bump), release: mods Publish the official mods (tools, vehicles unbumped), release: macos no runner (GitHub arm64 capacity, cancelled twice)

**release**

- shipped: terraverse@0.1.32
- held: none
- fixes: 1
- decisions: Committed the developer's uncommitted sprint 151 phases 1-3 (far tiles, plant shapes, river regions and lattice kept across releases; last edited 8 Dec 20:56, plan logs it measured and green) after build, test:hot, TestFar* and check:terragen 43/43 (410133860), Fixed a race in that work: processes starting together after a rebuild each remove_all the same stale kept folders and abort; sweep() tolerates entries vanishing (f87bad103)
