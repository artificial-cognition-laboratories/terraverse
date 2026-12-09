#!/usr/bin/env bash
# Visual Studio's x64 developer environment (vcvarsall.bat x64), carried into bash: clang-cl,
# lld-link, mt.exe and the packaged C++ runtime need its INCLUDE, LIB and PATH.
#   CI:     apps/game/scripts/release/msvc-env.sh   (writes $GITHUB_ENV and $GITHUB_PATH for later steps)
#   by hand: eval "$(apps/game/scripts/release/msvc-env.sh)"   (from Git Bash)
# What vcvarsall changes is found by asking cmd for its environment before and after.
# VCPKG_ROOT is left out: vcvarsall points it at Visual Studio's own vcpkg, whose packages hash
# differently from the runner's and rebuilt every dependency (2026-12-06; configure.sh).
# Replaces ilammy/msvc-dev-cmd, which runs on Node 20 and has no newer release (2026-12-09).
set -euo pipefail

vswhere="${ProgramFiles:-C:/Program Files}"
vswhere="$(cygpath -u "${vswhere} (x86)")/Microsoft Visual Studio/Installer/vswhere.exe"
[[ -x "$vswhere" ]] || { echo "msvc-env: no vswhere at $vswhere: is Visual Studio installed?" >&2; exit 1; }
vs="$("$vswhere" -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath | tr -d '\r')"
[[ -n "$vs" ]] || { echo "msvc-env: no Visual Studio with the x64 C++ tools" >&2; exit 1; }
vcvars="$vs\\VC\\Auxiliary\\Build\\vcvarsall.bat"

work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
printf '@set\r\n' > "$work/before.bat"
printf '@call "%s" x64 >nul || exit /b 1\r\n@set\r\n' "$vcvars" > "$work/after.bat"
cmd //c "$(cygpath -w "$work/before.bat")" | tr -d '\r' > "$work/before"
cmd //c "$(cygpath -w "$work/after.bat")" | tr -d '\r' > "$work/after" ||
	{ echo "msvc-env: $vcvars x64 failed" >&2; exit 1; }
grep -q '^VCToolsInstallDir=' "$work/after" ||
	{ echo "msvc-env: vcvarsall ran but set no VCToolsInstallDir" >&2; exit 1; }

# name=value lines that are new or changed; PATH's new entries apart, in their order
changed="$(LC_ALL=C comm -13 <(LC_ALL=C sort "$work/before") <(LC_ALL=C sort "$work/after") |
	grep -viE '^(path|vcpkg_root)=' || true)"
old_path="$(grep -iE '^path=' "$work/before" | head -1 | cut -d= -f2-)"
new_path="$(grep -iE '^path=' "$work/after" | head -1 | cut -d= -f2-)"
added=()
IFS=';' read -ra entries <<< "$new_path"
for entry in "${entries[@]}"; do
	[[ -n "$entry" ]] || continue
	[[ ";$old_path;" == *";$entry;"* ]] || added+=("$entry")
done
((${#added[@]})) || { echo "msvc-env: vcvarsall added nothing to PATH" >&2; exit 1; }

if [[ -n "${GITHUB_ENV:-}" ]]; then
	printf '%s\n' "$changed" >> "$GITHUB_ENV"
	# each line of GITHUB_PATH goes in front of the last: written last-first, they keep vcvarsall's order
	for ((i = ${#added[@]} - 1; i >= 0; i--)); do printf '%s\n' "${added[i]}" >> "$GITHUB_PATH"; done
	echo "msvc-env: $vs, $(wc -l <<< "$changed") variables, ${#added[@]} PATH entries"
else
	while IFS= read -r line; do
		[[ -n "$line" ]] && printf 'export %q\n' "$line"
	done <<< "$changed"
	unix=()
	for entry in "${added[@]}"; do unix+=("$(cygpath -u "$entry")"); done
	printf 'export PATH=%q:"$PATH"\n' "$(IFS=:; echo "${unix[*]}")"
fi
