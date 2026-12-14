# Today

_Written by axon from `.agents/control` after every run, 13 Dec 21:15. Don't edit; it's rewritten._

| | Control | Status | Report | When |
|---|---|---|---|---|
| ✗ | ci | needs-person | Master's release proven: linux 13.9 min and windows 12.5 green, the 4 fixes hold; still red on macOS Shell (GL 2.1, asked) and mods: tools/vehicles unbumped with the release control stuck since 9 Dec, and the ArcLabs registry giving 500 on ~1 in 4 reads | 13 Dec 21:15 |
| … | release | running | terraverse v0.1.32 (the far land, kept: sprint 151 phases 1-3) shipped; 1 fix: a kept-land sweep race that aborted processes starting together after a rebuild | 9 Dec 03:00 |

## Needs you

- **ci**: Master's release proven: linux 13.9 min and windows 12.5 green, the 4 fixes hold; still red on macOS Shell (GL 2.1, asked) and mods: tools/vehicles unbumped with the release control stuck since 9 Dec, and the ArcLabs registry giving 500 on ~1 in 4 reads

## Vitals

| Vital | Now | Change | Worst | Measured |
|---|---|---|---|---|
| Test coverage | 85.6% | ▲ 0.4% better | apps/game/src/client 63.4% | 28 Nov 09:00 |
| Errors | 15 | ▼ 3 better | apps/game/library/matter 4 | 28 Nov 09:00 |
| Failing checks | 50 | ▲ 50 worse | .github/workflows 50 | 13 Dec 21:15 |
| Debt markers | 5 | ▼ 100 better | apps/game/src/client/app/shell/interface/src/game/inventory/CreativePanel.vue 1 | 28 Nov 14:16 |
| Duration | 114s | ▲ 12s worse | .github/workflows 114s | 13 Dec 21:15 |

## State

**ci**

- greenRate: 50
- signalMinutes: 1.9
- runnerMinutes: 90
- red: release: macos Shell (GL 2.1 vs uint, asked the developer), release: mods Publish the official mods (tools, vehicles unbumped; registry 500s on arms, commands)

**release**

- shipped: terraverse@0.1.32
- held: none
- fixes: 1
- decisions: Committed the developer's uncommitted sprint 151 phases 1-3 (far tiles, plant shapes, river regions and lattice kept across releases; last edited 8 Dec 20:56, plan logs it measured and green) after build, test:hot, TestFar* and check:terragen 43/43 (410133860), Fixed a race in that work: processes starting together after a rebuild each remove_all the same stale kept folders and abort; sweep() tolerates entries vanishing (f87bad103)
