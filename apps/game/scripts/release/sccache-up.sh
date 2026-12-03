#!/usr/bin/env bash
# Has sccache's server running before the build asks for it. Starting it reads GitHub's
# cache, which is sometimes busy (503, 2026-12-03: one file failed, and the build with it):
# tried again for two minutes, then started on this machine's disk alone, which is a build
# from nothing (slow) rather than none. (--show-stats doesn't start it: --start-server does.)
set -euo pipefail
up() { # started now, or already running
	local said
	said="$("$@" sccache --start-server 2>&1)" && return 0
	grep -qiE "address (already )?in use|os error (98|48|10048)" <<< "$said" && return 0
	echo "$said" | head -3 >&2
	return 1
}
for _ in $(seq 12); do
	if up env; then exit 0; fi
	sleep 10
done
echo "::warning::GitHub's cache wouldn't answer in 12 tries: building without it, from nothing"
up env -u SCCACHE_GHA_ENABLED
