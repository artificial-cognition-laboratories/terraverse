# Today

_Written by axon from `.agents/control` after every run, 5 Dec 21:10. Don't edit; it's rewritten._

| | Control | Status | Report | When |
|---|---|---|---|---|
| ✓ | ci | holds | Master green (latest push and release); 4/5 = 80% (the red was v0.1.28's g++-12 compile, fixed upstream); libraries' hot tests now on every push in 1.8 min; signal 0.9 min, 108 runner min/day | 5 Dec 21:09 |
| ✓ | release | holds | terraverse v0.1.28 (ground at speed) shipped; one Linux compile fix; launcher and site unchanged | 5 Dec 04:22 |

## Vitals

| Vital | Now | Change | Worst | Measured |
|---|---|---|---|---|
| Test coverage | 85.6% | ▲ 0.4% better | apps/game/src/client 63.4% | 28 Nov 09:00 |
| Errors | 15 | ▼ 3 better | apps/game/library/matter 4 | 28 Nov 09:00 |
| Failing checks | 20 | ▲ 19.7 worse | .github/workflows 20 | 5 Dec 21:09 |
| Debt markers | 5 | ▼ 100 better | apps/game/src/client/app/shell/interface/src/game/inventory/CreativePanel.vue 1 | 28 Nov 14:16 |
| Duration | 54s | ▼ 618s better | .github/workflows 54s | 5 Dec 21:09 |

## State

**ci**

- greenRate: 80
- signalMinutes: 0.9
- runnerMinutes: 108
- red: none

**release**

- shipped: terraverse@0.1.28
- held: none
- fixes: 1
- decisions: Linux CI build fixed: Ahead Opts named explicitly in clientiface.cpp, CI GCC found the brace init ambiguous (21187e781), Gate boot failed once with the sidecar killed at the 60 s timeout shutdown; passed 3/3 alone, treated as flaky and re-gated, Released from a worktree on master (--ignore-other-worktrees) since the developer has uncommitted sprint 146 far-view work; main checkout synced for package.json and clientiface.cpp only
