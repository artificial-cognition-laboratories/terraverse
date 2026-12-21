# The game's tests

| Folder | What | Run by |
|---|---|---|
| `unit/` | the engine's unit tests, laid out as `src/` is (`engine/`, `server/`, `client/`, by phase): doctest, a ctest a file (`unit.<stem>`); `engine/`'s in `terraverse-world`, the rest in the game binary | `run/unit.sh` |
| `library/` | the kit every pure library's tests share (doctest, `library_test()`) | `run/library.sh` |
| `../library/<area>/<lib>/tests/` | a pure library's own tests, its own small binary | `run/library.sh` |
| `game/` | doctest against a TestWorld (the engine alone, `terraverse-world`) or a TestGame (a real server, `terraverse --run-game-tests`) | `bun run test:game`, `run/game.sh` |
| `checks/` | `check:*` harnesses: terra and the sidecar, the engine sandbox, a display; a few run cases of `game/` skipped unless asked (mods, pass, flight) | `bun check:<name>` |
| `run/` | the runners, the skip list, and `select/`: which suites a change reaches | |

**Tiers.** `bun check` before a commit (hot library tests, every engine module, the UI's
types); `bun check --changed` the same for only what you changed; `bun run test` (from
`apps/game`) the full tier, which the release gate runs; `bun test:slow` the slow cases alone.
The full tier builds once, then runs the libraries and the engine's modules side by side (the
libraries' report prints after the engine's). It's CPU-bound: about half its core time is
`terragen.soil.slow` reading an Earth-sized planet.

**What a change runs.** `run/select` reads the last build's depfiles: a changed file runs every
suite compiled against its unit (its library, or its folder). A data file (`assets/`, shaders,
textures) runs the suites built against the code naming it in a string (`"palette.json"`), else
naming its folder; nothing naming it runs every engine module. Build files and the runners run wide. `bun run/select/main.ts --changed` says what would run and why, and lists changed code
that no suite is built against. It also names the `check:*` harnesses the change reaches
("worth running: bun check:far"), from the table in `run/select/checks.ts`; it doesn't
run them, since some need a display, the network or minutes.

**Adding a test.**
- A pure library: a `.cpp` in its `tests/`, listed in its `library_test(… SOURCES …)`. Cases in
  `* doctest::test_suite("slow")` run in the slow tier only.
- The engine: `unit/<tier>/<phase>/test_<thing>.cpp` where its code is in `src/` (copy
  `unit/engine/build/test_mapnode.cpp`), a file of TEST_CASEs including `unit/unit.h`. CMake finds it by name: `engine/`'s
  go into `terraverse-world` (and may include nothing of the server or client: the configure fails), the rest into the
  game binary. A pure library's own tests go in its `tests/`, never here.
- The game: a `.cpp` in `game/` with doctest cases on a TestWorld (`world.h`; listed in `game/CMakeLists.txt`'s
  `world_test_STEMS`, copy `game/interact.cpp`) or a TestGame (`game.h`; in `game_test_FILES`, copy
  `game/fell.cpp`); each file is a ctest. A measure, or one needing what a test can't make (terra's preparing),
  is `* doctest::skip()` and run by its script in `checks/` with `--no-skip` (copy `checks/pass.sh`).
- A test that fails because the code is wrong is `* doctest::skip()`, a comment beside it citing a job in
  `.agents/jobs/`, never left red or deleted.
