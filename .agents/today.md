# Today

_Written by axon from `.agents/control` after every run, 31 Dec 04:53. Don't edit; it's rewritten._

| | Control | Status | Report | When |
|---|---|---|---|---|
| ✗ | ci | needs-person | Windows release 20.6 → 13.0 min: every library there was compiled unoptimised (terragen 5x slow for players too), fixed on master for the next release; Master 67% (4/6), signal 2.9 min; only standing red is macOS Shell (GL 2.1), your call since 12-12 | 31 Dec 00:35 |
| ✓ | release | holds | terraverse v0.1.41 (Windows libraries optimised, running worlds joined from the Play list) on Linux and Windows, site deployed; no mods changed; sprint 210 left uncommitted, still being built; macOS still red, not published | 31 Dec 04:52 |

## Needs you

- **ci**: Windows release 20.6 → 13.0 min: every library there was compiled unoptimised (terragen 5x slow for players too), fixed on master for the next release; Master 67% (4/6), signal 2.9 min; only standing red is macOS Shell (GL 2.1), your call since 12-12

## Vitals

| Vital | Now | Change | Worst | Measured |
|---|---|---|---|---|
| Test coverage | 85.6% | ▲ 0.4% better | apps/game/src/client 63.4% | 28 Nov 09:00 |
| Errors | 15 | ▼ 3 better | apps/game/library/matter 4 | 28 Nov 09:00 |
| Failing checks | 33 | ▲ 32.5 worse | .github/workflows 33 | 31 Dec 00:35 |
| Debt markers | 5 | ▼ 100 better | apps/game/src/client/app/shell/interface/src/game/inventory/CreativePanel.vue 1 | 28 Nov 14:16 |
| Duration | 174s | ▼ 174s better | .github/workflows 174s | 31 Dec 00:35 |

## State

**ci**

- greenRate: 67
- signalMinutes: 2.9
- runnerMinutes: 582
- red: release: macos Shell (GL 2.1 driver vs the planet shader; developer question since 12-12)

**release**

- shipped: terraverse@0.1.41, site
- held: none
- fixes: 1
- decisions: Left the uncommitted sprint 210 (a body for any mind) out: another session is still building it and Cody said nothing is committed until they say so; shipped committed master from a clean clone, ~/.cache/terraverse-release/terraverse, Cancelled the first v0.1.41 build (run 52895362747): Windows sat 15 min in the smoke test; the same code then booted 25 of 25 on a fresh runner, so judged a dead runner and retried, The release smoke test now has a limit on every wait and prints the server log (e8e56e482)
