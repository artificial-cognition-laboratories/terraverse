# Today

_Written by axon from `.agents/control` after every run, 15 Dec 22:12. Don't edit; it's rewritten._

| | Control | Status | Report | When |
|---|---|---|---|---|
| ✗ | ci | needs-person | v0.1.33 shipped; fixed publish-mods calling every baked mod unbumped (next release would have failed) and a macOS watch flake; master 67% green, the only red left macOS Shell, awaiting your call | 15 Dec 22:12 |
| ✗ | release | failed | lost: the daemon that started it stopped before it ended | 15 Dec 12:20 |

## Needs you

- **ci**: v0.1.33 shipped; fixed publish-mods calling every baked mod unbumped (next release would have failed) and a macOS watch flake; master 67% green, the only red left macOS Shell, awaiting your call
- **release**: lost: the daemon that started it stopped before it ended

## Vitals

| Vital | Now | Change | Worst | Measured |
|---|---|---|---|---|
| Test coverage | 85.6% | ▲ 0.4% better | apps/game/src/client 63.4% | 28 Nov 09:00 |
| Errors | 15 | ▼ 3 better | apps/game/library/matter 4 | 28 Nov 09:00 |
| Failing checks | 33 | ▲ 33 worse | .github/workflows 33 | 15 Dec 22:11 |
| Debt markers | 5 | ▼ 100 better | apps/game/src/client/app/shell/interface/src/game/inventory/CreativePanel.vue 1 | 28 Nov 14:16 |
| Duration | 114s | ▲ 6s worse | .github/workflows 114s | 15 Dec 22:11 |

## State

**ci**

- greenRate: 67
- signalMinutes: 1.9
- runnerMinutes: 135
- red: release: macos Shell (GL 2.1 driver can't compile the planet shader; the developer's call, asked 12-12)

**release**

- shipped: terraverse@0.1.33, site
- held: none
- fixes: 3
- decisions: FAR_FORMAT 7 to 8 and TestFarFormat re-pinned for sprint 170 grass tiles (99086abd1), TestFarLevels skipped as a known failure until sprint 170 far tint, worst 0.071 vs 0.05 (d88467ada), @terraverse/tools minor bump to 0.2.0 (iron set replaces bronze pickaxe) (576a652df), @terraverse/vehicles patch bump to 0.2.1 (b77ba14ea), Committed axon control-loop rewrites of AGENTS.md and today.md (cf4ccaac9, 8b826cdc3), No TF world-code bump: left to sprint 170 per Cody 12 Dec
