#!/usr/bin/env bash
# Configures the engine as a release builds it, in .output/build, for the platform it runs on.
# CI runs this; so can anyone on that platform:
#   apps/game/scripts/release/configure.sh [version]
#   linux    g++-12 and Make: the release's compiler, on the oldest Ubuntu we support
#   windows  clang-cl and lld (terragen's fixed point needs __int128), Ninja, vcpkg x64-windows;
#            from bash inside Visual Studio's environment (msvc-env.sh)
#   macos    Apple's clang, Ninja, every dependency static from vcpkg (arm64-osx), so the app
#            carries no dylibs but Chromium's framework
# Windows and macOS need VCPKG_ROOT (the runners' VCPKG_INSTALLATION_ROOT wins when set). Uses sccache when
# it's on PATH. Each platform's flags are the ones its compiled objects were cached under: a
# change here makes the next release build that platform from nothing.
set -euo pipefail
root="$(git -C "$(dirname "$0")" rev-parse --show-toplevel)"
version="${1:-dev}"

common=(
	-DCMAKE_BUILD_TYPE=Release
	-DRUN_IN_PLACE=TRUE
	-DTERRAVERSE_RELEASE=TRUE
	-DENABLE_POSTGRESQL=OFF -DENABLE_LEVELDB=OFF
	-DENABLE_UPDATE_CHECKER=OFF
	-DBUILD_BENCHMARKS=OFF # (nothing in a release runs them, and linking them with LTO was a minute of Linux's)
	-DTERRAVERSE_VERSION="$version"
	-DPRECOMPILE_HEADERS=OFF # (built without, a missing include fails here and not on a player's compiler)
)
if command -v sccache >/dev/null; then
	common+=(-DCMAKE_C_COMPILER_LAUNCHER=sccache -DCMAKE_CXX_COMPILER_LAUNCHER=sccache)
fi
# What the desktop platforms build from vcpkg leaves out
lean=(
	-DENABLE_CURSES=OFF -DENABLE_REDIS=OFF -DENABLE_SPATIAL=OFF -DENABLE_PROMETHEUS=OFF
	-DENABLE_LTO=OFF
)

vcpkg() { # the toolchain file, from a vcpkg checkout
	# The runners' own checkout first: on Windows, Visual Studio's environment sets VCPKG_ROOT
	# to the vcpkg bundled with it, whose packages hash differently, so preferring it rebuilt
	# every dependency (38 min, 2026-12-06) and missed the cache.
	local at="${VCPKG_INSTALLATION_ROOT:-${VCPKG_ROOT:-}}"
	[[ -n "$at" ]] || { echo "configure: set VCPKG_ROOT to a vcpkg checkout" >&2; exit 1; }
	# vcpkg refuses a binary cache folder that doesn't exist
	[[ -z "${VCPKG_DEFAULT_BINARY_CACHE:-}" ]] || mkdir -p "$VCPKG_DEFAULT_BINARY_CACHE"
	echo "$at/scripts/buildsystems/vcpkg.cmake"
}

case "$(uname -s)" in
Linux)
	platform=(-DCMAKE_C_COMPILER=gcc-12 -DCMAKE_CXX_COMPILER=g++-12)
	;;
MINGW* | MSYS*)
	# The newest clang-cl, the runner's own LLVM. The Windows SDK's mt.exe embeds the
	# manifest: llvm-mt's merge is one Windows refuses to start.
	llvm="C:/Program Files/LLVM/bin"
	"$llvm/clang-cl.exe" --version
	toolchain="$(vcpkg)"
	mt="$(cygpath -m "$(command -v mt.exe)")"
	platform=(-G Ninja
		-DCMAKE_C_COMPILER="$llvm/clang-cl.exe" -DCMAKE_CXX_COMPILER="$llvm/clang-cl.exe"
		-DCMAKE_LINKER="$llvm/lld-link.exe"
		-DCMAKE_MT="$mt"
		-DCMAKE_TOOLCHAIN_FILE="$toolchain" -DVCPKG_TARGET_TRIPLET=x64-windows
		"${lean[@]}")
	;;
Darwin)
	# OpenAL: the system framework, which the engine's <OpenAL/al.h> includes on Apple (vcpkg's
	# static openal-soft would need its own fmt and frameworks).
	# 13.0: the oldest macOS this CEF supports (its CEF_TARGET_SDK).
	toolchain="$(vcpkg)"
	openal="$(xcrun --show-sdk-path)/System/Library/Frameworks/OpenAL.framework"
	platform=(-G Ninja
		-DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_OSX_DEPLOYMENT_TARGET=13.0
		-DCMAKE_TOOLCHAIN_FILE="$toolchain" -DVCPKG_TARGET_TRIPLET=arm64-osx
		-DOPENAL_LIBRARY="$openal" -DOPENAL_INCLUDE_DIR="$openal/Headers"
		"${lean[@]}")
	;;
*)
	echo "configure: no release is built on $(uname -s)" >&2
	exit 1
	;;
esac

cmake -S "$root/apps/game" -B "$root/.output/build" "${platform[@]}" "${common[@]}"
