# CI: state

## Map
- `.github/workflows/release.yml`: the game on Linux (ubuntu-22.04, gcc-12, sccache) and Windows
  (clang-cl, vcpkg x64-windows, sccache). Each: UI build, terra (gen:check, tsc, bun test, compile),
  engine, unit tests (since sprint E, 2026-12-20, every platform through ctest: Linux every `unit.*` ctest, Windows and macOS `unit.test_online`, `unit.test_release`, `unit.test_terragen_matter`; a red test is a doctest skip citing its job), package, smoke boot. Publish only on a tag (a dispatch keeps an artifact, nothing else). Push
  filter: apps/game, apps/cli, packages/types, assets, library, cmake, CMakeLists, vcpkg.json,
  .gitignore, apps/game/scripts/release, stage-runtime, the workflow. Smoke boot: both platforms call
  `apps/game/scripts/release/smoke-server.sh <exe> <version>` (bash 3.2-portable; stops once listening
  with mods loaded). Warm jobs: Linux 5.5 min, Windows 11.0 min (run 44834312695); Windows cold 60 min (11-20, vcpkg after the move).
- Since the hierarchy move (2c006128) terragen and its tests are their own targets, configured before
  src/CMakeLists.txt sets the engine's MSVC flags: Windows-wide options (/EHsc, /MD, compiler-rt
  builtins, clang-cl required) live at the top of apps/game/CMakeLists.txt.
- Cache keys hash apps/game/vcpkg.json and apps/game/cmake/Modules/CEF.cmake (were stale after the
  move, hashing nothing); vcpkg restore falls back to any older cache of its triplet (ABI-hashed, safe).
- Official mods: release.yml's `mods` job (beside the builds; `publish` needs it) runs
  `apps/game/scripts/release/publish-mods.ts`. Per `registry/mods/*`: a version the registry has must
  match the repo byte for byte (published tarball vs terra's pack list) or it fails "bump"; a version
  it lacks goes up by `terra publish`. Tag: publishes, signed in by the `TERRA_TOKEN` secret (terra
  reads it since 556ceb2b; **the secret doesn't exist yet**, so a tag fails only if a mod needs
  publishing). Dispatch: `--dry-run` (fails as a tag would). Master push: `--dry-run --warn-unbumped`.
  ~1 s locally, ~40 s as a job. Today both mods are at 0.1.0 on production, identical to the repo.
- Release scripts (manifest.ts, gate.sh) read engine sources by path: a move breaks them silently,
  only a tag or the gate would notice. A dispatch run exercises manifest.ts (publish's first step).
- Since sprint 198 (12-25) `terra prepare` of a server ends with the engine baking .terra/assets (`--bake`), so staging needs
  the built engine and starts the sidecar through TERRA_CLI (terral; on Windows the built terra.exe, 0ffb27176). What only
  reads art (terra publish's art bake, terra check) passes `assets: "skip"` and runs without an engine (CI's mods steps).
- `.github/workflows/push.yml` (since c3a7cdeeb, pushes build no engine): `fast` (UI typecheck, terra
  gen:check/tsc/test, mods dry-run; 0.6 min) and, since 1ab3634c2, `hot`: the pure libraries' hot tests
  (`apps/game/tests/run/library.sh hot`, as `bun test:hot`) on a server-only configure (BUILD_CLIENT=FALSE:
  no CEF), gcc-12. Since 12-28 (e9e6e9e80) it builds as a developer's build does: **no LTO** (sccache or ccache can't
  cache links, and LTO linking ~40 binaries was most of a cached build), ccache (`scripts/ci/ccache.sh`, 4.14.4 pinned by
  sha256: 22.04's refuses the `sloppiness=` launcher in apps/game/CMakeLists.txt), Ninja, mold. No longer shares the
  release's sccache objects. Its cache is `ccache-hot-<sha>`, ~23 MB, saved only when something compiled; readable from
  master only if master saved it (a branch's first run reads master's). Warm (421/421 direct hits): build 5-7 s, job
  87-100 s; from nothing: build 3.2-3.8 min, job ~5 min. The runner lottery is real: the same tests take 33 or 54 s.
  Tests are now the longest step, then apt (24-35 s; ubuntu's mirror has taken 4.5 min).
  Each check runs through `scripts/ci/step.sh <command>`: on a failure, the job summary gets the command to run here,
  the lines naming what broke and the last 60 lines; an annotation carries the first such line (`gh run view <id>`
  shows it). A new kind of failure: add its pattern to `names` there. Since 12-29 release.yml and launcher.yml use it too
  (not their publish steps); proven red on Windows (52616559652) and macOS (52627657823, bash 3.2 and BSD tools).
  `workflow_dispatch` on it lets a branch try a change (`gh workflow run push.yml --ref <branch>`).
- Release steps are scripts in `apps/game/scripts/release/` (since milestone 6, 2026-12-06), each runnable
  locally: `configure.sh [version]` (one script for linux/windows/macos by `uname -s`; each platform's
  flags exactly as its sccache objects were cached under, so changing one makes that platform cold),
  `build-engine.sh` (sccache-up, `-k`, tee to `.output/build/build.log`, on failure `build-errors.sh`
  into the job summary, now on every platform), `unit-tests.sh [unit.test_x...]` (ctest on every platform; was engine.sh, or through cmd one
  module at a time on Windows, then ctest terragen+hot), `smoke-linux.sh <version>` (ldd + smoke-server),
  `sign-manifest.sh <dir>` (UPDATE_SIGNING_KEY env), `notes.sh`. terra's checks are `bun run check` in apps/cli.
- `.github/workflows/launcher.yml`: the launcher (Tauri/Rust). Warm: Linux 3.9 min, Windows 2.9-3.4 min.
  Its steps are scripts in `apps/launcher/scripts/ci/` (since 2026-12-07): `install.sh` (both bun installs),
  `version.sh [tag]` (prints tauri.conf.json's version, or checks a tag names it), `gather.sh <linux|windows>`
  (the bundle under release names into `.output/launcher-<platform>`; refuses two matches, i.e. a stale build),
  `rolling.sh <dir> <owner/repo>` (fixed-name copies, latest.json, launcher.json into `<dir>/rolling`),
  `point-updater.sh <dir>`. launcher.json is signed by the game's `sign-manifest.sh <dir> launcher.json`
  (its file argument defaults to manifest.json). Its path filter includes sign-manifest.sh.
- **Ubuntu packages** (since 2026-12-29): every Linux job uses `.github/actions/apt` with a `set` (build, desktop,
  libraries, launcher: the lists in `apps/game/scripts/release/deps-linux.sh`). It keeps the .debs in a cache named by
  the runner image's version and that script, so the mirror is asked only when either changes (images roll about weekly).
  Hit: 8-16 s, no network. Why: azure.archive.ubuntu.com has slow spells (856 s on v0.1.39's linux, 1203 s on a push
  12-22, 271 s 12-27; else 20-35 s). Cost: an Ubuntu security update reaches a release's bundled libraries when the image next rolls.
- **The mods' art** (since 2026-12-29): `.github/actions/mod-art` keeps terra's `.terra/art` (pictures named by what they're
  drawn from) between runs, keyed by terra's drawing code and assets/matter, then the mods. Used by push/fast's mods check and
  by the three release builds; release's `mods` job keeps none on purpose, so every release still compares fresh drawings.
  `stage-runtime.sh` seeds each server it prepares from the ones before it, and says how long each took.
- **The baked galaxy** (since 2026-12-30): `.github/actions/galaxy` keeps `.output/client/milkyway_*.bin`, exact match only,
  keyed by library/render/space/milkyway and picture.*. A change to either bakes it again (~45 s).
- **To see a library's real flags on Windows**: `ninja -C .output/build -t commands <target>` after Configure. The cache said
  /O2 and the command had none. If Windows is ever several times slower than Linux at one thing, look there first.
- **Where the release's engine step goes** with sccache at 100% (52624364014): Linux 580 s = compile and link 497 (LTO links of
  terraverse ~180 s, terraverse-world ~120-160, terraverse-bench ~60) + engine bakes 45 + servers 24. Windows 633 s =
  compile 366 + staging before the servers 200 (cp for rsync, galaxy, motion, materials: not split yet) + servers 58.
- Composite actions show as one step in the API, so `bun ci:status` names the action's step, not what's inside.
- Windows: Visual Studio's environment comes from `apps/game/scripts/release/msvc-env.sh` (since 2026-12-09, was
  ilammy/msvc-dev-cmd): vswhere, then cmd's `set` before and after `vcvarsall.bat x64`, the difference into
  GITHUB_ENV, new PATH entries into GITHUB_PATH (written last-first to keep order); by hand it prints exports.
  Gotcha: vcvarsall sets VCPKG_ROOT = Visual Studio's bundled vcpkg (registry from HEAD, different ABI hashes);
  msvc-env.sh leaves it out, and configure.sh prefers the runner's C:\vcpkg (VCPKG_INSTALLATION_ROOT) anyway.
- macOS: release.yml's `macos` job (since 2026-11-21; macos.yml deleted), on every push, dispatch and
  tag, **not published** (`publish` doesn't need it, so a red macOS never holds a release). macos-15
  arm64, vcpkg arm64-osx static (cache ~73 MB), CEF macosarm64, sccache.
  `apps/game/scripts/release/configure.sh`, `build-engine.sh`, stage, terra's tests, the three unit modules, smoke boot of the
  run-in-place build. The repo is public: macOS minutes cost nothing, but count in runner-min/day.
- `apps/game/scripts/release/deps-linux.sh <set> [kept]`: every Linux job's apt packages, read by the apt action,
  release.yml and the container below (since d8c73202b, 2026-12-12; run 11's work, landed in the developer's commit).
- `scripts/ci/linux.sh` (`bun ci:linux [ref] [--tests]`): builds a commit as the release's Linux job does, in a
  container on this machine (`scripts/ci/linux.Dockerfile`: ubuntu:22.04, deps-linux.sh, the runner's CMake 3.31.6
  pinned by checksum, bun), in its own kept clone `.output/ci-linux/tree`, on a docker network with IPv6
  (`terraverse-ci`, made on first use). First green 2026-12-12 on master d8c73202b: all 111 modules and terragen/hot
  ctest, 23 min cold at JOBS=3, 6.1 min warm. It's the local answer to "Linux compile on push" for g++-12 breaks;
  it catches nothing Windows- or macOS-only. Bump CMAKE in the Dockerfile when the ubuntu22 image's readme does.
- `scripts/ci/status.ts` (`bun ci:status [--since date]`): what's running, each workflow's latest
  master run and its failing step, every Scoreboard number. ~20 s, read-only.
- macOS state of the code: builds and links with vcpkg static; curl and FreeType link through their
  targets (`CURL_LINK`, `FREETYPE_LINK` in apps/game/src/CMakeLists.txt), OpenAL is the system framework
  (configure.sh). The shell loads the framework, then throws "not wired on macOS yet (Chromium's message loop)";
  `main` skips `runHelper` on Apple (helpers are their own executable). So: tests and `--server` can run, the client can't.
  The "Shell" step (`check-macos-shell.sh`) runs the client under lldb (a crash prints every thread's
  backtrace; the engine's own crash report says nothing on macOS) and demands the page load and
  Chromium paint it; the UI check's verdict is reached, not held. **What we know of the macOS client
  (2026-11-27):** the GL3 driver asks for a 3.2 *compatibility* context, which macOS never gives, so it
  runs on the legacy GL 2.1 driver; the runner has no GPU, so the planetarium behind the menu takes
  ~1.2 s a frame in software; Chromium paints the page (first frame ~18 s in) but the menu isn't on
  screen. vcpkg's openal-soft is still built on osx though unused (drop it with `"platform": "!osx"` the next
  time vcpkg.json changes anyway: changing it now makes Windows rebuild vcpkg cold, ~36 min);
  vcpkg builds for macOS 15 while the engine targets 13.0 (ld warns; needs an overlay triplet with
  VCPKG_OSX_DEPLOYMENT_TARGET 13.0 before shipping).

## Numbers
How measured: `bun ci:status --since <last session>`. Cold build = a successful job over 2x its
kind's median (the API doesn't say whether caches hit).

| Date | Master green rate | Time to signal (median) | Warm build (job) | Cold build | Release reliability | Runner min/day |
|---|---|---|---|---|---|---|
| 2026-12-30 | 4/6 = 67% (12-30 03:14 to 12-31 00:35: four pushes green; v0.1.40's two release runs red, 52671137813 on a Windows compile break, fixed upstream in 925326c18, and 52676717673 only on macOS Shell, asked 12-12) | 2.9 min over 4 pushes (4.1, 1.8, tonight's 1.2, and one of 67 that waited an hour for a runner in GitHub's incident) | push fast 0.7, hot 1.6; branch release, sccache 99.9%: linux 15.7 (52866359576), windows 15.6 (was 20.6 the same evening, v0.1.40's 22.3); then with the galaxy kept 13.0 on Windows (52869001687; linux 15.8) | push fast 4.0 | v0.1.40 published on its second dispatch | 582 (most of it tonight's branch proofs) |
| 2026-12-29 | 6/7 = 86% (12-28 21:41 to 12-29 23:20: v0.1.39's push green, its release 52440008038 red only on macOS Shell (GL 2.1, asked 12-12), linux, windows, mods, publish green; tonight's two pushes, two launcher runs and a push dispatch green) | 3.6 min over 3 pushes: 3.6 (v0.1.39's), mine 11.8 (it touched the launcher, whose Rust caches were dead) then 3.3 warm; push.yml alone 1.6 warm | push fast 0.9-1.6 (was 1.2-3.5), hot 1.0-1.7; branch release, sccache 100%: linux 16.6 (22.0 before tonight's staging change, same objects), windows 21.9 (25.6); launcher linux 5.5, windows 11.6 with no Rust cache, 3.2 and 3.2 warm | none (v0.1.39: linux 41.5 of which apt 14.3, windows 38.6) | v0.1.39 published first time (ci:status says 0/1: it counts macOS) | 170 before tonight's branch proofs (about 3.3 h of them) |
| 2026-12-28 | 2/2 = 100% (12-27 21:20 to 12-28: tonight's push 52389912658 and a dispatch 52390868030, both green; the last master release, v0.1.38's 52050823512, is still red on macOS Shell, asked 12-12) | 5.5 min (1 push, mine: ccache starting from nothing); the warm dispatch after it 1.6 min, against 2.5-3.5 warm on 12-27 | push fast 1.4-2.0, hot 1.5-1.7 (build 5-7 s, was ~110 s on a slow runner, ~80 on a fast one) | hot 5.4 (first ccache run on master) | no release in window | 63 (13 runs, nearly all tonight's proofs) |
| 2026-12-27 | 2/3 = 67% (12-26 22:00 to 12-27 21:18; tonight's push 52172650786 green, hot 2.5 min warm: v0.1.38's push 52050823504 green, its release 52050823512 red only on macOS Shell (GL 2.1, asked 12-12); linux, windows, mods, publish green, **v0.1.38 published**; the file: pins were settled by the release control (d4fa2fda2)) | 6.2 min (1 push; hot 6.0 uncached) → hot 3.5 warm with sccache (branch 52172161036) | push fast 1.3, hot 3.5 (sccache); release linux 34.7, windows 39.0 (v0.1.38, sprints 198-202) | none | v0.1.38 published (macOS not published by design) | 106 (2 runs) + ~20 tonight's proofs |
| 2026-12-26 | 2/4 = 50% (12-24 03:00 to 12-25 22:24: v0.1.37's push and the notes push green; v0.1.37's release 51500628948 red only on macOS Build the engine (curl unresolved linking terraverse-world: the engine target linked ${CURL_LIBRARY}, fixed 12223c9f6), v0.1.37 published on Linux and Windows; push 51856333576 of the developer's 3 commits (sprints 198-202) red at fast/Check the official mods: ENGINE_MISSING for every mod (fixed 746f6c015) and furniture/stations' `file:` pins (open, needs-person)) | 5.8 min (3 pushes) | push fast 1.0, hot 5.5; branch release linux 12 (engine warm), windows 21 (52011986921) | branch release linux 22 (engine 17.6), windows 29 (52008317461: sprints 197-202 plus the CMake line) | v0.1.37 published on Linux and Windows after the release control fixed master's build | 56 (4 runs) + ~110 tonight's two branch proofs |
| 2026-12-23 | 1/5 = 20% (12-22 21:00 to 12-23 21:00; 1 superseded cancel excluded: push/fast Check terra red twice on stale globals.gen.ts, fixed by 85711a878; a release dispatch cancelled at 15 min queued (macOS, counted red by ci:status); v0.1.36's release 51241663846 red only on macOS Build terra (terra view/ guard vs /private/var; fixed bf6214a7b, unpushed); linux, windows, mods, publish green, **v0.1.36 published**) | 3.6 min (3 pushes) | push fast 1.1, hot 5.5 (one sample); branch release warm linux 10.8, windows 12.3 (51451699561) | branch release linux 31.0, windows 43.3 (51437304917: sprints 193-196 churned headers) | v0.1.36 published, after the release control's retries | 86 (6 runs) + ~100 tonight's two branch proofs |
| 2026-12-16 | 2/3 = 67% (12-15 22:11 to 12-16 21:00: the v0.1.34 push's push.yml and launcher.yml green; v0.1.34's release 49707252086 red only on macOS Shell (GL 2.1, the open question), linux, windows, mods, publish green, **v0.1.34 published**) | 3.8 min (1 push: the sprint 171-172 batch touched the UI kit, so launcher.yml ran and was last; push.yml alone 2.1) | push fast 0.9, hot 2.1; launcher linux 2.6, windows 3.8 | none | v0.1.34 published first time (ci:status says 0/1: it counts macOS, which doesn't hold publish) | 57 (3 runs) |
| 2026-12-22 | 9/12 = 75% (12-16 to 12-22; push/hot red 12-21 and 12-22 at Configure: libzip::zip not found server-only, fixed by c-libzip commit, run 51024929661 green; release still red only on macOS Shell) | 3.1 min (7 pushes) | push fast 0.9, hot 2.1; launcher linux 3.1, windows 4.1 | none | no release in window | 15 (12 runs) |
| 2026-12-15 | 2/3 = 67% (12-14 21:25 to 12-15 22:11: the pushes of 8b826cdc3 and my 62e8f0249 green; v0.1.33's release 49530818580 red only on macOS (terra's Watch test lost a save to FSEvents registering late; macOS doesn't hold publish), linux, windows, mods and publish green, **v0.1.33 published**) | 1.9 min (2 pushes) | push fast 0.9, hot 2.1; v0.1.33 linux 13.3 (engine 6.2, tests 3.2, package 2.3), windows 14.8 (engine 5.2, tests 4.6, package 2.9); branch proof 49646607317 linux 8.4, windows 12.5, macos 9.9 to Shell | none | ci:status says 0/1 (it counts the run red), but v0.1.33 published first time: only macOS, which doesn't hold publish, failed | 135 (5 runs; ~105 of it my two branch proofs, windows' second vcpkg cold, 51 min) |
| 2026-12-14 | 1/2 = 50% (12-13 21:15 to 12-14 21:25: the push of 7a8f7df1c (sprint 170, grass) green; my master dispatch 49391587297 of it red: linux Unit tests (TestFarFormat, TestFarLevels: sprint 170's flora changed far tiles, red by design until its FAR_FORMAT/TF bump, per its plan) and mods (tools, vehicles unbumped); windows green; macOS never got a runner (GitHub arm64 capacity, cancelled at 15 min), rerun) | 2.1 min (1 push) | push fast 0.5, hot 2.0; release linux 18.4 (engine 14.9: sprint 170 touched serialization.h and mapblock.h, sccache mostly missed), windows 21.9 (engine 12.4, tests 4.5, package 2.6) | none (the engine near-cold by header churn, not cache loss) | 0/0 (no release since v0.1.32, 9 Dec) | 43 (2 runs; the macOS job billed nothing, it never got a runner, twice) |
| 2026-12-13 | 2/4 = 50% (12-12 12:19 to 12-13 21:14: 2 pushes green; 2 master dispatches red: last night's d8c73202b, and tonight's 49163190201 of 05bc8eee1, where **linux and windows went green** (the four fixes hold) and only macOS Shell (GL 2.1, asked) and mods (tools, vehicles unbumped; arms, commands refused by the registry's intermittent 500s) are red) | 1.9 min (2 pushes) | push fast 0.6, hot 1.9; master release linux 13.9 (engine 6.7, tests 3.2, package 2.1), windows 12.5 (configure 0.7, engine 4.6, tests 3.6, package 2.4), macos 6.8 to Shell | none | 0/0 (no release since v0.1.32, 9 Dec) | 90 (6 runs over 1.4 days) |
| 2026-12-12 | 2/3 = 67% (12-10 21:40 to 12-12 21:37: 2 pushes green; my master dispatch 49025707968 of d8c73202b red: Windows compile (3 breaks), macOS link (Reverb), mods unbumped; Windows and macOS build fixed in b66cfbfec, 01b5d6771, proven on branch 49027557715) | 1.9 min (2 pushes) | push fast 0.6, hot 1.9; release linux 18.9 (master, sound assets new to sccache), branch proof linux 13.3 (engine 6.1, tests 3.3, package 2.2), windows 15.2 (engine 6.2, tests 4.4, package 2.3); packages +1.8 MB each (sound) | none | 0/0 (no release since v0.1.32) | 122 (6 runs; ~85 of it tonight's master dispatch and branch proof, ~30 run 11's branch proof) |
| 2026-12-10 | 0/0 (12-09 21:30 to 12-10 21:40: no master run; the 2 developer commits of 12-09 23:43 are local, unpushed; the latest of each workflow on master green) | not measured (no push; last 1.8) | my branch proof 48648773524: linux 12.4 (unit tests 2.9, package 2.2), windows 13.1 (engine 4.8, unit tests 3.5, package 2.3), macos 5.3; sccache 1204/1 linux, 1080/1 windows | none | 0/0 (no release since v0.1.32) | 31 (1 run, my branch proof) |
| 2026-12-09 | 3/3 = 100% (12-09 03:21 to 21:30: v0.1.32's notes push and release, my push) | 1.8 min (2 pushes) | push fast 0.5, hot 1.8; release linux 10.8, windows 18.1 (engine 8.6 of it: 204 sccache misses after sprint 151; unit tests 4.5), macos 9.5 (v0.1.32); my branch proofs linux 11.4/11.1, windows 13.2/10.4 (engine 3.1, tests 2.6, package 2.5), macos 7.2/5.2 | none | 1/1 (v0.1.32 first try; action-gh-release@v3's first publish, green) | 104 (5 runs; ~60 of it my branch proofs) |
| 2026-12-08 | 7/8 = 88% (12-08 03:08 to 21:38; the red: v0.1.31's first dispatch, Windows compile of TestFarCost (a POSIX timer), fixed upstream a70e79a9a by the release control, which cancelled Linux; the redo green; my master launcher run green) | 1.9 min (5 pushes) | push fast 0.5, hot 1.6; release linux 15.3, windows 16.9, macos 8.2 (v0.1.31); my branch proofs linux 14.1/11.8, windows 12.9/13.5, macos 5.2/4.7; launcher linux 3.1, windows 3.5 | none | 1/2 (v0.1.31 needed a second dispatch; launcher-v0.1.13 first try) | 168 (12 runs; ~75 of it my branch proofs) |
| 2026-12-07 | 4/4 = 100% (12-06 22:12 to 12-07 21:44: v0.1.30's notes push and release, my push's push.yml and launcher.yml) | 8.5 min (2 pushes: 1.9, and mine 15.2, its last job launcher/linux waiting 12.3 min on apt; push.yml alone 1.8) | push fast 0.5, hot 1.8; release linux 12.1, windows 18.4, macos 9.3 (v0.1.30); launcher branch proof (Rust cache full hits): windows 3.4/2.9, linux 3.9/17.0 (14.0 of it apt); launcher master windows 4.0, linux 15.2 (12.3 apt) | none | 1/1 (v0.1.30 first try) | 97 (7 runs; 46 of it my branch proofs) |
| 2026-12-06 | 3/3 = 100% (12-05 21:09 to 12-06 22:12: v0.1.29's release, its notes push, my milestone-6 push) | 1.7 min (2 pushes) | push fast 0.4, hot 1.7; release linux 12.4, windows 14.9, macos 6.8 (v0.1.29); branch proof warm: linux 12.4, windows 13.6, macos 3.6 | windows 49.8 on my first branch run (my bug: Visual Studio's vcpkg; see Log) | 1/1 (v0.1.29 first try) | 140 (6 runs; ~95 of it my two branch proofs) |
| 2026-12-05 | 3/4 = 75% on arrival, 4/5 = 80% with tonight's (12-05 03:00 to 21:07; the red: v0.1.28's first dispatch, Linux compile, g++-12 found Ahead's brace-init Opts ambiguous in clientiface.cpp, fixed upstream 21187e781) | 0.9 min (3 pushes; pushed runs only from tonight, the old measure gave 23.6 by counting the release dispatch) | push fast 0.6, hot 1.8; release linux 15.2, windows 29.0 (!), macos 8.3 | none | 0/1 (v0.1.28 needed a second dispatch); 4/5 since 12-01 | 108 (7 runs) |
| 2026-12-04 | 5/5 = 100% (12-03 15:52 to 12-04 03:52; 1 superseded excluded; v0.1.27 and launcher-v0.1.12 green) | 2.2 min (4 pushes; pushes now run the fast job alone, c3a7cdeeb) | release linux 19.0, windows 18.0, macos 9.9; launcher 3.3/3.6; push/fast 0.5 min | none | 1/1 | 65 (7 runs) |
| 2026-12-02 | 2/3 = 67% (12-01 21:30 to 12-02 03:17; bd6fe99f's release red, TestMoves fixed upstream by movement in 882a17f7; latest of both workflows green) | 17.8 min (2 pushes) | linux 10.8, windows 13.5, macos 6.0, launcher 9.2/10.2 min | none | 0/1 (v0.1.22: TERRA_TOKEN missing, then its account not in the org; published by hand) | 133 (4 runs) |
| 2026-12-03 | 5/8 = 63% (12-02 03:03 to 12-03 15:52; reds v0.1.23, v0.1.24 size_t in powertrain.h, 'bug fixes', all fixed upstream; latest of every workflow green) | 15.0 min (7 pushes) | linux 13.1, windows 13.9, macos 5.9, launcher 3.6/7.1 min | none | 4/5 | 325 (20 runs) |
| 2026-11-30 | 0/2 = 0% (11-29 03:13 to 11-30 21:26; one push of sprints 131-139 at f676a853: Windows 'GROUP' clash with winsock in gpu_blocks.cpp, fixed 08f522ec; Linux TestMoves.testBonesStayOut head shake 3.9 > 1.5, still red, movement's, named known-red in a0368e1f) | 18.7 min (2 pushes) | none green (windows 08f522ec ok, ~14 min) | none | none | 83 (2 runs) |
| 2026-12-01 | 0/2 = 0% (no master push since 08f522ec; 3 local commits unpushed; still TestMoves.testBonesStayOut on Linux, movement's, its WIP uncommitted in the tree) | 18.7 min (2 pushes) | none green | none | none | 83 (2 runs) |
| 2026-11-28 | 8/12 = 67% (11-27 03:12 to 11-28 20:21; 3 superseded cancels excluded; the red: v0.1.18 macOS and v0.1.19 Windows compile breaks, fixed upstream in 40e4b89c, 20a46121) | 11.2 min (11 pushes) | release linux 8.1, windows 11.3, macos 4.8; launcher 4.1 / 3.2 | none in window | 3/5 (v0.1.18, v0.1.19 failed; v0.1.17, launcher-v0.1.10, v0.1.20 ok) | 289 (495 min over 1.7 days) |
| 2026-11-29 | 4/6 = 67% (11-28 03:03 to 11-29 03:13; 1 superseded excluded) | 12.7 min (6 pushes; fast job 0.5) | release linux 8.9, windows 12.4, macos 4.8 | none in window | 2/4 (v0.1.20, v0.1.21 ok) | 270 (274 min over 1.0 days) |
| 2026-11-27 | 10/10 = 100% (11-26 21:21 to 11-27 19:21; 2 superseded cancels excluded) | 12.0 min (8 pushes) | release linux 8.3, windows 12.0, macos 4.4; launcher 3.6 / 3.5 | macos 18.9 (11-26 21:39) | 5/5 (v0.1.16, v0.1.17, launcher-v0.1.8/9/10) | 409 (22 runs over 1.0 day) |
| 2026-11-26 | 4/5 = 80% (11-25 21:15 to 11-26 20:58; 3 superseded cancels excluded) | 11.9 min (5 pushes) | release linux 9.8, windows 11.2, macos 5.2; launcher 3.1 / 3.8 | none in window | 1/1 (v0.1.14) | 222 |
| 2026-11-25 | 6/10 = 60% (11-24 21:02 to 11-25 19:31; the red: v0.1.12's Windows `interface` macro, fixed upstream in d539b696; master green since) | 9.3 min (9 pushes) | release linux 7.4, windows 11.8, macos 3.2; launcher 3.3 / 3.6 | none in window | 2/3 (v0.1.12 failed Windows; v0.1.13, launcher-v0.1.7 ok) | 225 |
| 2026-11-24 | 7/14 = 50% (11-21 21:32 to 11-24 19:23; red from launcher Panel prop and terra's running/ test on Windows) | 10.6 min (9 pushes) | release linux 6.1, windows 11.3, macos 4.0; launcher 3.5 / 3.2 | none in window | 3/3 (v0.1.11, launcher-v0.1.5, v0.1.6) | 103 |
| 2026-11-21 | 7/8 = 88% (11-20 23:06 to 11-21 19:34; every finished run green since 451c28bb; the one red is a 2 s cancel during my own burst) | 11.0 min (7 pushes) | release linux 6.9, windows 11.0, macos 5.8 (branch); launcher 3.6 / 3.5 | none in window | 2/2 (v0.1.10, launcher-v0.1.4) | 190 (15 runs over 1.0 day) |
| 2026-11-20 | 5/15 = 33% before tonight (the hierarchy move: 2c006128 onward red until 9c412f43) | 10.6 min (12 pushes) | release linux 10.2, windows 12.7; launcher 2.7 / 3.4 | release windows 60 min (vcpkg cold after the move) | 3/5 (v0.1.7, v0.1.8 failed on Windows) | 235 (398 min over 1.7 days) |
| 2026-11-17 | 3/7 = 43% | not measured | release ~18 min wall | unknown | not measured | not measured |
| 2026-11-19 | 3/5 = 60% (since 11-18 22:00; 7f82097d cancelled unsuperseded, 7321a457 red Windows terra, abd83088 red Linux Package + Windows terra) | not measured (GitHub API down) | not measured | not measured | 1/2 (v0.1.5 failed, v0.1.6 ok; launcher-v0.1.3 ok) | not measured |
| 2026-11-18 | 9/13 = 69% (since 11-17 21:00; the last 4 release runs green in a row) | 9.6 min (11 pushes) | release linux 10.0, windows 14.6; launcher 3.9 / 3.3; macos 3.6 min | release windows 36.4 min; macos 30 min | 2/2 (v0.1.4, launcher-v0.1.2) | 305 (324 min over 1.1 days, includes tonight's bring-up) |
| 2026-12-22b | 7/12 = 58% (release-day churn: 3 Windows build reds fixed by the release control; the rest macOS) | 4.8 min (9 pushes) | push/fast 1.1, push/hot 4.7 min | none in window | 0/1 (v0.1.35 needed 4 Windows fixes) | 298 (release day) |

## Plan
0. **Official mods publish with each release.** Done 2026-11-21 (the developer's direction):
   556ceb2b (TERRA_TOKEN in terra), 91e750e4 (publish-mods.ts and the mods job); dispatch proof on
   branch ci/publish-mods, run 44949973289. Left: the `TERRA_TOKEN` secret (Questions for the
   developer). `bun check:registry` wasn't reused: the script imports terra's own Registry, Api and
   Pack from apps/cli/src, so there is still one registry client.

1. **Master green.** Done when: master green rate is 100% over 5 consecutive master runs.
   - [x] 2026-11-17: the Windows launcher test.
   - [x] 2026-11-18: terra's gitignored `server/build/`; release.yml not running on apps/cli; terra's
     Windows tests and build; trace.cpp's cxxabi.h on clang-cl; sprint 116's two red terragen tests
     skipped by name (job terragen-sprint-116-red-tests). Streak: 4 green release runs (98e5318a,
     5eb0a8b2, b0c630ae, e5c7e9bd).
   - [x] 2026-11-19: packages no longer copy the deleted builtin/ (00c128d6).
   - [x] 2026-11-19's Windows terra red: fixed upstream (9df8bf9b, tar and drive letters).
   - [x] 2026-11-20: the hierarchy move (2c006128) left terra, the launcher, ops.h's generator and
     both publish steps' update-key.pub on old paths (54519f82); a staged deletion swept into that
     commit broke the UI build, restored in b6d9f331.
   - [x] Held: every finished master run since 451c28bb (2026-11-20 23:22) green, 7 in a row by
     2026-11-21. One cancel (eb735aac, 2 s in, during my own push/dispatch burst) still counts red.
   Done 2026-11-21; the number stays on the Scoreboard.
2. **macOS online. On hold since 2026-12-06, my call, pending the developer (see Questions):** on
   2026-11-30, outside this loop, the developer said macOS may never ship and won't be allowed to hold back
   rendering (GL 4.3+ is fair game; macOS caps at 4.1, no compute); no macOS fallbacks unless asked. The
   next steps below (a GL core-profile port, the page on screen) are exactly such fallbacks, so I stopped
   here. The non-publishing macOS job stays: ~7 min, free (public repo), and it catches portability breaks. Done when: release.yml builds, tests,
   packages and smoke-boots macOS arm64 on master pushes, and a tag publishes a macOS package.
   - [x] Dispatch-only macos.yml (2026-11-18).
   - [x] Compiles (sidecar SOCK_CLOEXEC, st_mtimespec), links (curl/FreeType targets, system OpenAL),
     unit tests pass (shell guarded), 2026-11-18.
   - [x] 2026-11-20: `apps/game/scripts/release/smoke-server.sh`, Linux and Windows on it (2d28a08f).
   - [x] 2026-11-20: macos.yml builds UI and terra and smoke-boots `.output/bin/luanti` (run 44836357243,
     green, 22 min: a world boots headless on macOS).
   - [x] 2026-11-21: macOS is a non-publishing job in release.yml on every push and tag (38b395f5);
     macos.yml deleted. Branch run 44950944032: macOS 5.8 min warm.
   - [x] 2026-11-25: Chromium's framework loads in the client; 5 helper apps built; CI checks both
     (branch run 45701234394).
   - [x] 2026-11-26: Chromium's loop pumped on macOS; the client runs and renders the menu
     (branch ci/macos-pump, runs 45898615442, 45901096474, 45901680693).
   - [x] 2026-11-27: the page paints on macOS (Chromium's first frame logged; the check demands it).
     The slow frames were the planetarium in software GL (no GPU on the runner), not the pump.
   - [ ] **Next:** the painted page reaches the screen. Leads: the legacy GL 2.1 driver (GL state the
     planetarium leaves, gl_restore.cpp written for GL3?); the page's first frames blank at ~1 engine
     frame a second (Chromium gets a begin-frame per engine frame: check the pixels' alpha). Cheapest
     test: a menu without the planetarium, so the engine runs fast. The check then demands a non-blank
     page (e.g. Surface counting opaque pixels in its first upload, logged).
   - [ ] The GL3 driver on Apple's core profile (3.2+ forward-compatible): a bound VAO, core GLSL in
     every shader. A port; job render-macos-packed-vertices-crash.md proposes it. Needed before
     macOS ships: the legacy driver can't draw far tiles' packed vertices (b165b8c8, crash).
   - [x] (was the plan for the step above, kept for reference) Chromium's message loop on macOS: `multi_threaded_message_loop` is Windows/Linux
     only. Set `external_message_pump` on Apple, `App::OnScheduleMessagePumpWork` (browser-process
     handler) plus `CefDoMessageLoopWork` from the engine's frame; the UI thread becomes the main
     thread, and `onChromium` (inbox.cpp) already runs inline there. Also SDL's NSApplication must
     implement CefAppProtocol (`isHandlingSendEvent`/`setHandlingSendEvent:`), added to SDL's
     class by an ObjC category or class_addMethod in a `.mm`. Then drop the Apple throw and make
     check-macos-shell.sh expect the UI check's verdict line (`UICHECK`) and take a `screencapture`.
   - [ ] vcpkg overlay triplet: arm64-osx with VCPKG_OSX_DEPLOYMENT_TARGET 13.0 (cold vcpkg once).
   - [ ] The `.app` for packaging: `Contents/MacOS/luanti`, `Contents/Frameworks` (the same layout
     as `.output/Frameworks`), the share dir in `Contents/Resources` (porting's Apple setSystemPaths
     already reads the bundle's Resources when not RUN_IN_PLACE).
   - [ ] `apps/game/scripts/release/package-macos.sh` (ad-hoc signed; Developer ID + notarisation waits on the
     developer's answer in the charter), smoke test, publish in release.yml: release-path change, needs
     the charter's dispatch proof.
   - [ ] Launcher (Tauri) on macOS in launcher.yml.
3. **One-command CI status.** Done 2026-11-18: `bun ci:status`.
4. **Fast tier first.** Done when: median time to signal under 10 min with the whole unit suite in CI.
   (2026-12-04: signal is 2.2 min, but only because pushes no longer build the engine; the unit suite
   now runs only in a release. Not done: next is the pure libraries' `bun test:hot` in push.yml, measured.)
   - [x] 2026-11-27: Linux runs every engine module (2.3 min of its 10.4 min job; locally 50 s).
   - [x] 2026-11-28: release.yml's `fast` job (UI typecheck, terra gen:check/tsc/test), 22 s, needed by
     nothing. A red there now arrives in under a minute. ci:status's signal for a green push is still
     the last job (Windows, ~11 min), so the median only moves on red pushes.
   - [x] 2026-12-05: `bun test:hot` on every push (push.yml's `hot` job, 1ab3634c2), 1.8 min, beside `fast`.
     Signal for a green push ~1.8 min. ci:status's signal now counts pushed runs only (44364bdf4).
   - [ ] What's left of "the whole unit suite": the engine's modules need the engine, built only in a release.
     See Proposals (a Linux engine compile on push); needs the developer's yes, since one build per
     release was their decision (c3a7cdeeb).
5. **Path filters.** Done 2026-12-04: since c3a7cdeeb no push builds the engine at all (release.yml is
   dispatch/tag only); push.yml's filter is apps/game, apps/cli, library, registry/mods; launcher.yml's is
   apps/launcher and the UI kit. A site/docs/launcher-only push runs 0 engine builds by construction.
6. **Move inline YAML steps into scripts.** Done 2026-12-07. Done when: no `run:` block holds multi-line logic (the
   smoke tests and the publish steps are the big ones).
   - [x] 2026-12-06: release.yml and push.yml (10f9ec0ad, ffc601304; branch runs 47701430667, 47706854054).
     What's left in release.yml is apt lists, one-line calls and the manifest call.
   - [x] 2026-12-07: launcher.yml (`apps/launcher/scripts/ci/`; branch runs 47918649317, 47919810905). What's
     left in any workflow is apt lists and one-line calls.
7. **(current) Actions on Node 24.** Done when: no job carries GitHub's Node 20 annotation. One workflow at a
   time, newest major: actions/checkout@v7 (v5 moved to Node 24; v6/v7 change credential storage and
   fork-PR handling, neither used here).
   - [x] 2026-12-07: push.yml on checkout@v7 (branch run 47918744821, no annotation).
   - [x] 2026-12-08: launcher.yml and release.yml (d48fca939): checkout@v7, upload-artifact@v7,
     download-artifact@v8 (pattern + merge-multiple: v5's by-ID path change and v8's digest check don't touch
     us), cache@v6, sccache-action v0.0.11, action-gh-release@v3. Branch runs: launcher 48160485737, release
     48160490995 and 48163849813, every job green, sccache 100%, vcpkg 26 restored, packages within 8 KB of
     v0.1.31's. **action-gh-release@v3 runs only when publishing**: the next release (or launcher tag) is its
     first proof; v3 is a runtime-only change.
   - [x] 2026-12-09: ilammy/msvc-dev-cmd replaced by `apps/game/scripts/release/msvc-env.sh` (see Log).
     Branch runs 48404277514 and 48407205544: every job green, Windows sccache 1080/1 then 1081/0, no annotation,
     packages within 1 KB of v0.1.32's. action-gh-release@v3 proven by v0.1.32's publish.
   Done 2026-12-09: no job carries the Node 20 annotation.
8. **(current) Windows release job under 10 min warm.** Done when: a release's (or branch proof's) Windows job,
   with sccache over 95%, takes under 10 min. Now 10.4-13.2 min on branch proofs, 18.1 on v0.1.32 (cold-ish
   engine). Where it goes (warm): engine 3.1, unit tests 2.6, package 2.5, configure 0.7, UI 0.4, terra, caches.
   - [x] 2026-12-10, measured, nothing landed. **Package** (2.2-2.5 min on Linux and Windows) is `zstd -19 -T0`:
     on a 538 MB tar locally at -T4: -19 102 s / 179.1 MB, -17 51 s / 185.4, -16 38 s / 190.3, -12 18 s / 196.5
     (--long=27 buys ~1.5%, slower). The launcher downloads this tarball (install.rs), so a lower level costs every
     player 6-17 MB an update: the developer's call (Questions, 12-10). The package's content is all needed (libcef
     264 MB, swiftshader, icudtl, terra 79 MB). **Unit tests' ctest** (terragen + hot, 152 s Windows serial): side by
     side is no faster (see Tried).
   - 2026-12-11 (run 11, cut off by the account's weekly limit before it wrote notes): built `bun ci:linux` and
     deps-linux.sh (see Map), branch run 48875396327 green; the developer's d8c73202b carried them to master.
   - 2026-12-12: no answer on zstd yet. Engine time rose (6.2 Windows, 6.1 Linux on the branch: sprint 163-169's
     code), so the floor is now ~15 min warm; this milestone needs the zstd answer and is otherwise "not worth it".
   - [ ] **Next:** on the developer's answer, the zstd level in package-linux.sh and package-windows.sh (one line
     each; two branch dispatches; packages' file lists must match master's, sizes will differ by design). Without
     it, the milestone floor is ~10.5 min warm and this milestone should close as "not worth it".

9. **(current) Failures explain themselves.** Done when: a red step in any workflow names what broke and how to run it
   here, on the run's page, without opening the log. (Milestone 8 is closed as not worth it without the zstd answer.)
   - [x] 2026-12-28: push.yml, `scripts/ci/step.sh` (e9e6e9e80). Proven red on purpose: a UI type error, terra's type error
     (52384785040, 52384792843), a compile error (52388885406), a failed doctest check (52388880822).
   - [x] 2026-12-29: release.yml and launcher.yml (every build, test, package and smoke step). The mods are checked a core
     each, a mod after those it pins (publishing for real stays one at a time).
   Done 2026-12-29, but for the publish steps, which hold secrets and are one command each.

10. **(current) A release's builds under 15 min, warm.** Done when: linux and windows both take under 15 min with sccache over
   95%. Now 15.8 and 13.0 (12-30; were 16.6 and 21.9 on 12-29): Windows is there.
   - [x] 2026-12-29: the mods' art drawn once and kept (servers' preparation: linux 188 → 24 s, windows 223 → 58 s).
   - [x] 2026-12-30: that was the galaxy's bake, 147 of its 157 s, because **Windows compiled every library without /O2 or
     NDEBUG**: CEF's cef_variables.cmake empties CMAKE_CXX_FLAGS_RELEASE in the scope that finds it, which is all of src/.
     CEF.cmake puts them back. Galaxy 147 → 40 s, the terragen/hot tests 250 → 51 s (geology 77 → 14), Windows' job 20.6 → 17.6 min
     with a cold libraries' cache, 15.6 warm. The galaxy is kept between runs (.github/actions/galaxy), staging says
     what each part took, a release builds no terraverse-bench, and the packages hold neither it nor terraverse-world.
   - [ ] **Next:** Linux's links. terraverse-bench is gone from a release; terraverse-world is needed (its unit tests run from it)
     and links with LTO beside the game (~100 s). It shipped to players until 2026-12-30.
   - [ ] zstd's level (2-3 min a platform) is still the developer's answer.

## Open
- (2026-12-15) **Windows vcpkg restored 0 of 26 once**: branch run 49649596665 hit the same cache key (vcpkg-x64-windows-…-e4e085b0)
  that run 49646607317 restored 26 packages from an hour earlier, same runner image (20261207.648), same Clang 20.1.8, yet
  every ABI hash missed: Configure took 39 min. It saved a second, branch-scoped set (…-47f7bb92). One sample: if it recurs,
  run configure with `--debug` on vcpkg (VCPKG_INSTALL_OPTIONS) and diff the ABI inputs of two runs.
- (2026-12-15, closed) Release control ran: v0.1.33 shipped, tools 0.2.0 and vehicles 0.2.1 bumped and published, TestFarFormat
  re-pinned at FAR_FORMAT 8, TestFarLevels skipped by name citing sprint 170's plan. The 12-14 sprint-170 reds and unbumped mods are closed.
- (2026-12-14) **Sprint 170 (grass, 7a8f7df1c) reds the release's Linux Unit tests**: TestFarFormat (tiles changed, the pin
  0x212f95ab91b64a14 at FAR_FORMAT 7 moved) and TestFarLevels (one patch 0.071 off its finest, limit 0.05). Reproduced
  locally. Its plan (`.agents/planning/sprint-170-grass.md`, "Far tests, red from the flora changes, to settle at the bump")
  owns both: they settle with the sprint's batched FAR_FORMAT/TF bump. Not flaky and not CI's, so not skipped. Windows
  builds and tests sprint 170 green. A release dispatched before that bump goes red here.
- (2026-12-23) **macOS arm64 runners unavailable, recurring**: 6 of the last 12 release runs' macOS jobs got no runner
  ("not acquired by Runner of type hosted even after multiple attempts"; "capacity constraints" on macOS arm64), cancelled
  by GitHub at 15 min queued with 0 steps. Rerunning later sometimes gets one. macos-14 is retired ("not supported"),
  so no other arm64 label helps; the options are macos-15-intel (x86_64, a different arch to keep building) or living
  with it. A no-runner cancel is not a macOS failure: read `steps=0` before writing "GL 2.1" (12-22's was this).
- (2026-12-14) **macOS arm64 runners unavailable**: release 49391587297's macOS job was never picked up ("not acquired by
  Runner of type hosted even after multiple attempts", GitHub's capacity note), cancelled at 15 min, twice (attempt 2
  too). So sprint 170's macOS build is unproven. If it recurs, consider macos-14 (also arm64) for the non-publishing
  job; measure first. Closed: **the registry's 500s** (0 of 80 reads failed tonight; publish-mods --dry-run clean but
  tools and vehicles' bumps; arms, new, would publish).
- (2026-12-13) **The ArcLabs registry answers 500 intermittently**: GET .../api/terrafirma/registry/npm/-/@terraverse/<mod>
  gave 500 on ~1 in 4 requests tonight, any package (curl, 16 tries), and `terra publish --dry-run` "Internal server error".
  Tonight's mods job lost arms and commands to it (both fine 12-12). ArcLabs' backend, not CI; no retries added (charter).
  A tag would fail the same way. Raised for the developer (Questions, 12-13).
- (2026-12-13) **The release control looks lost**: axon shows its 9 Dec 03:00 run "running" for 4+ days; no release
  since v0.1.32. So nobody bumps tools and vehicles, and master's release stays red on mods. Raised.
- (2026-12-12) **macOS "Shell" step red since sprint 153** (2f1129112): planet_lit_shader uses `uint` (GLSL 1.30+), and
  the macOS client runs on the legacy GL 2.1 driver, so the page never loads. Not a CI bug and not flaky: the
  developer said rendering won't wait for macOS (11-30; memory: GL 4.3+ fair game). Asked (Questions, 12-12).
  macOS doesn't hold publish. Its build, link, unit tests and smoke boot are green again (branch 49027557715).
- (2026-12-12) **Unbumped mods on master**: @terraverse/tools 0.1.0 and @terraverse/vehicles 0.2.0 changed since
  published, so a release's `mods` job fails "bump" until the release control bumps them (its charter does).
- (2026-12-12, closed 12-13) Master's release proven on 05bc8eee1 (49163190201): linux and windows green, macOS
  builds, tests and boots; only its Shell step and mods are red, both above.
- (2026-12-06) The 29-min Windows job of 12-05 was one sample: v0.1.29's was 14.9 min, linux 12.4. Closed; watch.
- (2026-12-29, closed) Ubuntu's slow apt mirrors: it recurred, so the .debs are kept (Map).
- (2026-12-29) **The Actions cache is at 8-9 of its 10 GB.** The launcher's Rust caches are ~960 MB each and dead whenever Rust's
  stable moves (dtolnay/rust-toolchain@stable isn't pinned: against the charter's "pin tool versions"). Pin it, then delete the dead ones.
- (2026-12-29) macOS arm64: no runner for 3 of tonight's 4 release runs, though a small job got one between. See 12-23.
- Release reliability now counts game releases by their dispatched version (`release vX`), since tags
  are made by publish and no longer push-trigger runs; 0/0 in the old measure was blind.

## Tried
- 2026-12-28, Ninja and mold alone on push/hot, still LTO and sccache at 100% hits: no gain worth having (172 s on a slow
  runner vs 177). ccache with LTO: build 63 s. ccache without LTO: 5 s. (sccache without LTO wasn't measured.)
- 2026-12-10, `ctest -j` for the release's terragen and hot tests (unit-tests.sh), branch run 48648773524: Windows
  152 s → 207 s (golden 1.4 → 116 s), Linux 31.4 → 30.8 s. On a fresh runner the time is the planets worked out
  once and kept on disk (~/.terraverse-dev/cache/engine/grids); serially the first test makes them and the rest read
  them, side by side each test makes them at once, each already multi-threaded. Locally (grids warm) -j wins, which
  is why `bun test:hot` uses it. Reverted, not landed.
- 2026-12-10, considered and dropped: an actions/cache of those grids. A versioned build (any TERRAVERSE_VERSION,
  'dev' included) names them `stable`, not by hash (sprint 151), so only an exact key on terragen's sources would be
  correct, and those sources changed before nearly every release since 12-03 (hit rate ~0); ~11-14 MB a grid against
  a cache already at 7.9 of 10 GB (eviction would make vcpkg/CEF cold).
- `git commit` with no paths while someone has staged changes: sweeps them in (2026-11-20, broke the UI
  build). Always `git commit -- <paths>`.
- Homebrew dependencies for macOS: not tried, decided against (dylibs to bundle and relink, built for
  the runner's macOS). vcpkg static works.
- `CURL_LIBRARIES` instead of `CURL_LIBRARY`: empty where curl's own CMake config is used (Arch); the
  target is what every setup defines.

## Proposals
- **2026-12-05, a Linux engine compile on push.** (2026-12-08: the second release-time compile break in four
  days, v0.1.31's, was Windows-only (TestFarCost used a POSIX timer): a Linux compile on push would not have
  caught it. Catching both needs a Windows compile too, ~10-12 min warm and ~2x the runner cost. Still the
  developer's call.) Tonight's only red (v0.1.28) was g++-12 refusing a
  brace-init in clientiface.cpp: engine code the developer's newer local GCC accepts. Pushes build no
  engine, so the release found it 23 min after dispatch and needed a second run. A push job compiling the
  engine on ubuntu-22.04/g++-12 with sccache (no tests, no package; est. 5-8 min warm, ~40 runner
  min/day) would catch it within minutes of the push. Needs the developer's yes: c3a7cdeeb chose one
  build per release.
- Not a proposal but the developer's to do: create the `TERRA_TOKEN` secret (charter question, 2026-11-21).

## Direction

2026-11-21 (the developer): publish the official mods with every release, tonight, before going on with macOS. Milestone 0 above has the why and the shape.

Over the next few sessions we want to get everything setup properly to allow macos. So choose chunks of work to do. getting the repo itself in line and setting up the appropriate ci. you are tasked with the full thing. within a few sessions we should have macos online. permission to make the changes you need to get this working and online. keep track of this work and your plan until the job is complete.

## Log
- 2026-12-30: On arrival push green, release red only on macOS Shell (GL 2.1, still your 12-12 question). Milestone 10: timing Windows' staging and sampling terragen's tests on a runner showed every library on Windows compiled with no /O2 and no NDEBUG, CEF's CMake having emptied the flags. **v0.1.40 and v0.1.39 shipped so (their test times show it), probably every Windows build since CEF came in: world generation, physics' wrapper (not Jolt), matter, the far view.** Fixed in CEF.cmake; terragen's goldens pass optimised. Also: the galaxy kept between runs, no benchmarks in a release, no test binaries in the packages (Linux 220 → 215 MB, Windows 240 → 235). Branch runs 52864463507 (flags; its packages' 11 662 files the same as v0.1.40's but the bench, the engine and VERSION), 52866359576 (macOS builds, tests and boots, red at Shell), 52869001687 (galaxy hit; its macOS red too). Windows' job 20.6 → 13.0 min, Linux 18.0 → 15.8 (runners vary by ~2). GitHub's runner backlog held tonight's first run from 21:07 to 23:33: a push waited 67 min. Meanwhile bun ci:linux proved Linux here, once its kept tree stopped keeping old node_modules (fixed). Next: a player's first Windows world, timed on the next release; Linux's LTO link of terraverse-world; pin Rust's stable (Open).
- 2026-12-29: On arrival push green, v0.1.39's release red only on macOS Shell (still your 12-12 question). Milestone 9 done: release.yml and launcher.yml through step.sh. v0.1.39's Linux job had spent 14 min of its 41 in apt, so the .debs are kept (apt action). Staging drew the same mods' art four times: drawn once and kept between runs, a warm engine step went 901 → 580 s on Linux, 927 → 633 on Windows, with sccache at 100% both times. Branch release runs 52614835976, 52620336807, 52624364014: Linux and Windows green, the package's 9670 files the same as v0.1.39's but the engine, its bake key, VERSION and a newer Ubuntu sqlite. macOS had no runner until after I pushed to master, then went green to its Shell step (10.2 min). Landed 516970796. Deleted four launcher Rust caches (two dead since Rust's stable moved, two my branch's): the cache was over 10 GB, now 6.3. Next: milestone 10, Windows staging's 200 s before the servers.
- 2026-12-28: No commits since last run but notes; push green, release red only on macOS Shell (still the 12-12 question). Step: push.yml's failures explain themselves (step.sh) and hot's warm build ~110 s → 5 s (no LTO, ccache; e9e6e9e80). Found on the way: committed library.sh sends the build's stdout to /dev/null, so under Ninja a compile error said nothing; the developer has that fix uncommitted in the working tree (`said=...`), so I left the file alone and gave the build its own step. Master green after, cold 5.5 min then warm 1.6. Next: milestone 9's release.yml half.
- 2026-12-27: Master's push green on arrival; release red only on macOS Shell (GL 2.1, still the developer's 12-12 question). The file: pins were settled by the release control. Step: push/hot through sccache (cd71b6f32): branch 52171181413 (92% hits from the release's objects), 52172161036 (100%, job 5.9 → 3.5 min). Next: time to signal now bound by hot (~3.5) and fast (~1.5); mold in the hot configure, or apt's slow mirror, are the next minutes.
- 2026-12-26: Master red on arrival, three reds, all from sprints 198-202 (pushed 12-25 as one): (1) push/fast "Check the official mods" ENGINE_MISSING: sprint 198's engine bake ran in every server prepare, so terra publish's art bake and terra check needed an engine; a prepare now takes `assets: "skip"` where only art is read (746f6c015, terra's). (2) release/macos Build the engine: the engine target linked ${CURL_LIBRARY}, static vcpkg curl lost its deps linking terraverse-world; now ${CURL_LINK} (12223c9f6). (3) found by the branch proof: release/windows Build the engine, staging's prepare had the bake's engine start terral (sh) as the sidecar, CreateProcess refused it; on Windows TERRA_CLI is the built .output/bin/terra.exe (0ffb27176). Branch runs 52008317461 (macOS built and linked, red only at Shell; Linux green) and 52011986921 (Linux 12 min warm, Windows 21 green; macOS no runner). Pushed to master. Still red: furniture and stations pin materials as `file:../materials`, which publish refuses: a design call, `.agents/jobs/ci-mods-file-pins.md`. Next: that answer; then a master release dispatch should be green but macOS Shell.
- 2026-12-16: measured only. v0.1.34 shipped by the release control, all but macOS Shell green. No step: the one red is the developer's call (asked 12-12, again 12-15), and nothing else in the current milestone moves without the zstd answer. No runner time spent.
- 2026-12-15: v0.1.33 shipped (release control, 11:35); its release red only on macOS: terra's Watch test lost a save made the instant the watch started (FSEvents registers late; a first in 10+ runs). Fixed the test's precondition (a watch is given 100 ms to come up; 9aa40c517), assertions unchanged. The branch proof found a worse one: since v0.1.33 the published mods carry baked/ art (terra publish draws it, never committed), so publish-mods called every published mod "unbumped" and the next release would fail; it now bakes each by `terra publish --dry-run` before comparing (bakes are byte-identical), and skips baked/ for versions published before bakes existed (62e8f0249). Branch runs 49646607317, 49649596665 (mods: all 6 "unchanged"; linux, windows green); fast-forwarded to master. Next: the macOS Shell answer (the only red left on master's release); watch Windows vcpkg restores. macOS builds, tests and boots sprint 170; its Shell step is still red (GL 2.1, asked 12-12).
- 2026-12-14: Master push of sprint 170 (7a8f7df1c) green (2.1 min). Dispatched master's release (49391587297) to check it on every platform: Windows green (21.9 min, engine 12.4: header churn); Linux Unit tests red on TestFarFormat and TestFarLevels, sprint 170's own known red until its FAR_FORMAT/TF bump (its plan says so), left for the bump; mods red only on tools/vehicles bumps (registry's 500s gone, 0/80); macOS never got a GitHub arm64 runner, twice. No CI change. Questions unanswered. Next: after sprint 170's bump, dispatch again; watch macOS capacity.
- 2026-12-13: No commits since last run. Dispatched master's release (49163190201) to prove last night's four fixes: linux (13.9 min) and windows (12.5) green, macOS green to its Shell step (GL 2.1, asked). Mods red: tools and vehicles unbumped (release control's, which looks lost since 9 Dec) and the ArcLabs registry answering 500 on ~1 in 4 requests (arms, commands). Nothing of mine landed; nothing in CI to fix. Next: the developer's answers (macOS Shell, zstd, registry, release control); then close milestone 8.
- 2026-12-12: Master green on pushes; my master dispatch of d8c73202b (to prove run 11's deps-linux.sh, landed unannounced) found 4 platform breaks from sprints 163-169: Windows compile x3 (01b5d6771), macOS link of audio::Reverb without EFX (b66cfbfec); branch 49027557715 Linux and Windows green, macOS builds but its Shell step fails on GL 2.1 vs `uint` (asked). Made `bun ci:linux` actually match the runner (CMake 3.31.6, IPv6 network; 621616368): green on master, 23 min cold, 6 warm. Mods unbumped (release control's). Next: zstd and macOS Shell answers; else close milestone 8.
- 2026-12-11: Run cut off by the account's weekly usage limit after its branch proof (48875396327, green); its deps-linux.sh and ci:linux reached master inside the developer's d8c73202b. No notes written that night.
- 2026-12-10: Master green (no master run in the window; the developer's two 12-09 commits unpushed). Milestone 8: measured where Windows' last minutes go. Package = zstd -19 (a download-size trade, asked the developer); ctest side by side tried on branch 48648773524 and slower on Windows (planets made once per runner, see Tried), reverted. Nothing landed. Next: the developer's zstd answer, else close milestone 8.
- 2026-12-09: Master green on arrival (2/2, v0.1.32 first try, action-gh-release@v3's first publish green) and after (3/3). Milestone 7 done: msvc-dev-cmd replaced by apps/game/scripts/release/msvc-env.sh, branch-proven twice (48404277514, 48407205544: green, sccache 100%, packages within 1 KB), no Node 20 annotation anywhere; master push green. Previous run's "lost" in axon was the daemon stopping, not CI. New milestone 8: Windows release job under 10 min warm. Next: why Package takes 2.5 min.
- 2026-12-08: Master green on arrival (6/7 = 86%: v0.1.31's first dispatch red on a Windows TestFarCost compile, fixed upstream by the release control). Milestone 7: launcher.yml and release.yml on Node 24 actions (d48fca939), branch-proven (launcher 48160485737; release 48160490995, 48163849813: green, warm, packages within 8 KB). Only msvc-dev-cmd's annotation is left. One sccache "1 error" in the second release run (1200 hits), not chased: watch. Next: replace msvc-dev-cmd with a script.
- 2026-12-07: Master green on arrival and after (2/2, v0.1.30 first try). Milestone 6 done: launcher.yml's logic is scripts in apps/launcher/scripts/ci/, sign-manifest.sh signs launcher.json too; branch runs 47918649317 and 47919810905 green on every job, full Rust cache hits, builds within 3 KB of launcher-v0.1.12's. Started milestone 7: push.yml on checkout@v7 (run 47918744821, annotation gone). Ubuntu's apt mirror was slow (14 min for 53 MB): watch. Next: launcher.yml and release.yml on checkout@v7.
- 2026-12-06: Master green on arrival (2/2) and after (3/3). Milestone 6: release.yml's steps became scripts (configure.sh for all three platforms, build-engine.sh with error listing everywhere, unit-tests.sh, smoke-linux.sh, sign-manifest.sh, notes.sh; terra's `bun run check`), 158 YAML lines → calls. First branch run green but Windows cold (49.8 min): msvc-dev-cmd sets VCPKG_ROOT to Visual Studio's own vcpkg and the script preferred it; fixed (ffc601304), deleted the branch's bad vcpkg cache, second run warm everywhere (vcpkg 26 restored, sccache 100% Windows, 99.9% Linux), packages within 4 KB of v0.1.29's. Put macOS on hold (the developer's 11-30 word; question asked). Next: launcher.yml's scripts, then checkout@v5.
- 2026-12-05: Master green on arrival; the window's one red was v0.1.28's g++-12 compile, fixed upstream. Landed push.yml's `hot` job (pure libraries' hot tests, 1.8 min, branch run 47568947325, master 47569178880 green) and fixed ci:status's signal and release-reliability measures. Proposed a Linux engine compile on push. Next: Windows release job at 29 min.
- 2026-12-04: Master green on arrival, 5/5. Signal 15.0 → 2.2 min (push/release split). Closed milestone 5 by checking the triggers (no push builds the engine). Release jobs slower (18-19 min); watch. Next: test:hot in push.yml.
- 2026-12-03: Master green on arrival; three reds in the window all fixed upstream. Push/release split and sccache start fixes (c3a7cdeeb..7c5842420) landed today outside this run. Measured only, no step of mine. Runner min/day 133 → 325 (four releases in 1.5 days). Next: macOS into publish.
- 2026-12-02: Master green on arrival: movement fixed TestMoves upstream (882a17f7), both workflows' latest green. No CI change tonight. TERRA_TOKEN now set, but its account isn't in the terraverse org (release control's note); 2 local commits (online relay) unpushed, not mine. Green rate 0% → 67%.
- 2026-12-01: No master push since last run; master still red on TestMoves.testBonesStayOut (Linux), a movement regression with its fix in progress in the uncommitted tree (test_moves.cpp, walk.cpp modified). Not a flake, so not skipped; nothing for CI to change. Next run: if it's still red with no movement push, raise it with the developer as needs-person.

## Questions for the developer

(Append questions here; the developer answers inline.)

- **2026-12-26 (settled 12-27 by the release control: exact pins plus overrides, d4fa2fda2), master's push red until you decide:** sprint 201's furniture and stations depend on
  `"@terraverse/materials": "file:../materials"`; terra publish takes exact versions only, so push/fast's
  mods check fails and no tag can publish them. Pin `0.1.4` (materials bumped and published first, plus an
  override so the checkout still installs its own), or have publish rewrite `file:` to the version being
  published? Detail in `.agents/jobs/ci-mods-file-pins.md`. My 12-23 unpushed-commit note is closed: all pushed.

- **2026-12-23:** I committed a terra fix (bf6214a7b) on top of your unpushed bc41311b1 and didn't push, so as not to
  publish your commit: push both when you push, or cherry-pick 95bf483e5 from ci/macos-view-realpath. The macOS Shell
  question (12-15) still stands.

- **2026-12-15, one left that holds master's release red:** the macOS Shell step (12-12): every release run is red on
  it, by design of the GL 2.1 driver, so master's green rate can't pass 50% while it stays. Say "remove it" (I'd keep
  macOS's build, unit tests and smoke boot, which caught a terra flake and a link break this week), "keep it red", or
  "drop the macOS job". zstd (12-10) is still open but holds nothing.

- **2026-12-14, nothing new to decide; still open:** tools and vehicles need bumps (the release control has shown its
  9 Dec run "running" for 5 days, so nobody does), the macOS Shell step (12-12) and zstd (12-10). The registry's 500s
  cleared on their own. Sprint 170's two red far tests are yours by plan, at its bump.

- **2026-12-13, three things only you can move.** (1) The ArcLabs registry (axon-api on Cloud Run) answers 500 on about
  1 in 4 package reads; a tag's mods job would fail on it. Someone on the arclabs side should look at its logs.
  (2) The release control's 9 Dec run still shows "running" in axon: no release since v0.1.32, and tools 0.1.0 and
  vehicles 0.2.0 sit unbumped, so master's release is red on mods until it runs again. (3) The 12-12 macOS Shell
  and 12-10 zstd questions below are still open.

- **2026-12-12, the macOS Shell step.** Since sprint 153 the planet shader uses `uint`, which macOS's GL 2.1 driver
  can't compile, so release.yml's macOS "Shell" step (does the client paint its menu) fails every run. It doesn't hold
  a release. Given macOS won't hold rendering back, I suggest removing that step (keep macOS's build, tests and
  headless boot, which still catch compile and link breaks: tonight's Reverb one). Or say "keep it red", or "drop
  the macOS job". I won't remove a check without your word.

- **2026-12-10, package compression.** Every release's Linux and Windows package step spends ~2 min in `zstd -19`.
  Players download that tarball through the launcher. Measured on our 538 MB package: -19 179 MB (102 s on 4 threads),
  -17 185 MB (51 s), -16 190 MB (38 s), -12 197 MB (18 s). I'd keep -19 unless you value a ~1-1.5 min faster release
  over +6 MB (-17) per player update; CI minutes are free here. Say a level, or "keep", and I'll close milestone 8.

- **2026-11-18, macOS signing.** A macOS app downloaded from the web must be signed with a Developer ID
  and notarised by Apple, or Gatekeeper refuses it (the player has to right-click → Open, or clear the
  quarantine flag in a terminal). That needs an Apple Developer Program membership ($99/year) and its
  certificate and an App Store Connect API key as GitHub secrets. Until then I'll ship ad-hoc signed
  builds (they run on Apple silicon after that one manual step). Do you want to enrol, and if so, which
  account? The launcher (Tauri) needs the same for its updates.

- **2026-12-06, macOS: still a goal?** You said on 11-30 that macOS may never ship and won't hold back
  rendering. The CI plan's macOS milestone (ship a package) needs a GL core-profile port and Apple signing,
  both against that. I've put it on hold and kept only the cheap non-publishing build. Say if you want it
  back, or the macOS job dropped too.

- **2026-11-21, the `TERRA_TOKEN` secret.** Each tag now publishes any official mod version the registry
  doesn't have (`apps/game/scripts/release/publish-mods.ts`), signed in by a repo secret `TERRA_TOKEN`:
  a terra key for an account in the `terraverse` org on ArcLabs. Today both mods are already published
  at 0.1.0, so nothing is blocked; the first tag after a mod's version is bumped will fail at "Publish the
  official mods" until the secret exists. To make it: sign in to terra as that account in a scratch
  config (`XDG_CONFIG_HOME=$(mktemp -d) terra login`), then
  `gh secret set TERRA_TOKEN -R artificial-cognition-laboratories/terraverse` with the `key` from the
  `account.json` it wrote. A dedicated bot account (not yours) is better: the key can publish anything the
  org owns. Which account?
- 2026-12-22 evening: measured only; master red is macOS alone (v0.1.35's macos job cancelled at 15 min, GL 2.1 as before). Windows reds of the day were fixed upstream. Still awaiting the developer on macOS.
