#!/usr/bin/env bash
# Installs the Ubuntu packages a Linux release needs (22.04, the oldest system we support). The
# release (release.yml) and its stand-in on your own machine (scripts/ci/linux.sh) both read this.
#   apps/game/scripts/release/deps-linux.sh build     what the engine is compiled against
#   apps/game/scripts/release/deps-linux.sh desktop   what a desktop has and the package doesn't
#                                                     bundle (Chromium's own needs)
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
*)
	echo "deps-linux: say build or desktop" >&2
	exit 1
	;;
esac
as_root=()
[[ "$(id -u)" == 0 ]] || as_root=(sudo)
"${as_root[@]}" apt-get update
"${as_root[@]}" apt-get install -y --no-install-recommends "${packages[@]}"
