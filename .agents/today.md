# Today

_Written by axon from `.agents/control` after every run, 26 Dec 22:02. Don't edit; it's rewritten._

| | Control | Status | Report | When |
|---|---|---|---|---|
| ✗ | ci | needs-person | Master 50% (2/4): fixed 3 reds from sprints 198-202 (terra publish needing an engine, macOS curl link, Windows staging's sidecar), Linux/Windows release green on branch (12/21 min); push stays red on furniture/stations' file: pins, your call | 26 Dec 22:02 |
| ✗ | release | failed | claude exited 1; log: /home/cody/.axon-dev/cache/daemon/controls/control-release/91e33d37-02e9-4de5-8cb7-39d99dee98dc.log | 26 Dec 03:00 |

## Needs you

- **ci**: Master 50% (2/4): fixed 3 reds from sprints 198-202 (terra publish needing an engine, macOS curl link, Windows staging's sidecar), Linux/Windows release green on branch (12/21 min); push stays red on furniture/stations' file: pins, your call
- **release**: claude exited 1; log: /home/cody/.axon-dev/cache/daemon/controls/control-release/91e33d37-02e9-4de5-8cb7-39d99dee98dc.log

## Vitals

| Vital | Now | Change | Worst | Measured |
|---|---|---|---|---|
| Test coverage | 85.6% | ▲ 0.4% better | apps/game/src/client 63.4% | 28 Nov 09:00 |
| Errors | 15 | ▼ 3 better | apps/game/library/matter 4 | 28 Nov 09:00 |
| Failing checks | 0.5 | ▼ 24.5 better | .github/workflows 0.5 | 26 Dec 22:02 |
| Debt markers | 5 | ▼ 100 better | apps/game/src/client/app/shell/interface/src/game/inventory/CreativePanel.vue 1 | 28 Nov 14:16 |
| Duration | 348s | ▲ 162s worse | .github/workflows 348s | 26 Dec 22:02 |

## State

**ci**

- greenRate: 50
- signalMinutes: 5.8
- runnerMinutes: 56
- red: push: fast Check the official mods (furniture, stations pin materials by file:), release: macos Build the engine (curl link; fixed 12223c9f6, branch-proven, no master release since)

**release**

- shipped: terraverse@0.1.37
- held: none
- fixes: 1
- decisions: Shipped from a worktree of HEAD via release:tag; the checkout holds live uncommitted work (Delve, making, sprint 201), not touched, and its master is 3 commits behind origin, Committed the staged NearArena stride change bc41311b1 left out, unaltered: master did not compile without it (7d6169291), game.magic (matter step < 12 ms) and game.aircraft (load in 120 s) failed under a parallel agent build at load 12; both pass alone, no change made, macOS red at Build the engine: curl symbols unresolved linking httpfetch.cpp and colorize.cpp; shipped Linux and Windows without it
