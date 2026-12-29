#!/usr/bin/env bash
# Installs the Ubuntu packages (22.04, the oldest system we support) a Linux job needs, one list each. CI
# calls it through .github/actions/apt; scripts/ci/linux.sh, the release's stand-in on your own machine, by hand.
#   apps/game/scripts/release/deps-linux.sh <set> [kept]
#     build      what the engine is compiled against
#     desktop    what a desktop has and the package doesn't bundle (Chromium's own needs)
#     libraries  what the pure libraries' tests are built with (server-only: no client's libraries)
#     launcher   what the launcher (Tauri) is built against
# With `kept`, a folder: the .deb files it holds are installed without asking Ubuntu's mirrors for anything
# (they're slow now and then: 14 minutes for 60 MB); empty, what's downloaded is kept there. They only fit
# the system image they were downloaded on, so whoever keeps the folder names it by that image.
set -euo pipefail
case "${1:-}" in
build)
	packages=(
		cmake g++-12 gettext zstd
		libpng-dev libjpeg-dev libgl1-mesa-dev libsdl2-dev libfreetype-dev
		libsqlite3-dev libcurl4-openssl-dev libzstd-dev libssl-dev libgmp-dev
		libogg-dev libvorbis-dev libopenal-dev libzip-dev
		libjsoncpp-dev libminiupnpc-dev
	)
	;;
desktop)
	packages=(
		libnss3 libatk1.0-0 libatk-bridge2.0-0 libcups2 libxcomposite1 libxdamage1
		libxrandr2 libgbm1 libasound2 libpango-1.0-0 libcairo2 libxkbcommon0
	)
	;;
libraries)
	packages=(
		cmake ninja-build mold g++-12
		libgmp-dev libjsoncpp-dev libsqlite3-dev libssl-dev zlib1g-dev libzstd-dev libzip-dev
	)
	;;
launcher)
	packages=(libwebkit2gtk-4.1-dev libayatana-appindicator3-dev librsvg2-dev patchelf)
	;;
*)
	echo "deps-linux: say build, desktop, libraries or launcher" >&2
	exit 1
	;;
esac
kept="${2:-}"
as_root=()
[[ "$(id -u)" == 0 ]] || as_root=(sudo)
install=("${as_root[@]}" apt-get install -y --no-install-recommends)

if [[ -n "$kept" ]] && compgen -G "$kept/*.deb" >/dev/null; then
	"${install[@]}" "$(realpath "$kept")"/*.deb
	exit
fi
if [[ -n "$kept" ]]; then
	mkdir -p "$kept/partial" # apt's own, for what it's part way through
	install+=(-o "Dir::Cache::archives=$(realpath "$kept")" -o APT::Keep-Downloaded-Packages=true)
fi
"${as_root[@]}" apt-get update
"${install[@]}" "${packages[@]}"
if [[ -n "$kept" ]]; then "${as_root[@]}" rm -rf "$kept/partial" "$kept/lock"; fi
