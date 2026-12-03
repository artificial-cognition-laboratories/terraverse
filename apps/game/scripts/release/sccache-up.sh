#!/usr/bin/env bash
# Has sccache's server running before the build asks for it. Starting it reads GitHub's
# cache, which is sometimes busy (503, 2026-12-03: one file failed, and the build with it):
# tried again for two minutes, then it fails here, saying so.
set -euo pipefail
for _ in $(seq 12); do
	if sccache --show-stats > /dev/null; then exit 0; fi # (starts it if it isn't running)
	sleep 10
done
echo "sccache-up: its server wouldn't start in 12 tries" >&2
exit 1
