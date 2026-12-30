#!/usr/bin/env bash
# terra film (sprint 207): a shot with a cast, a cue and pieces over it, on a level disc, filmed twice on a display of
# its own: sound, whole, and the same picture both times; then cut into a video. Needs the engine built and
# staged, sway and ffmpeg.
set -euo pipefail

root="$(git -C "$(dirname "$0")" rev-parse --show-toplevel)"
terral="$root/apps/cli/bin/terral"
[ -x "$terral" ] || terral="$(command -v terral)"
cd "$root/apps/game/tests/checks/film/server"
made=".terra/film/tour.short"
failed=0
step() { if "${@:2}"; then echo "  ok    $1"; else echo "  FAIL  $1"; failed=1; fi; }
photo() { # shot, a name to keep it by
	"$terral" film photo "tour:short/$1@1.5" --size 1280x720 > "$out/said.txt" 2>&1 || { cat "$out/said.txt"; return 1; }
	cp "$made/photo-$1-1.5s.png" "$out/$2.png"
}
# (a creature's steps fall a few centimetres off, by where its server was in telling of it as the shot began)
near() { ffmpeg -hide_banner -i "$1" -i "$2" -filter_complex psnr -f null - 2>&1 | awk -F'average:' '/PSNR/ { split($2, v, " "); near = v[1] == "inf" || v[1] > 22 } END { exit !near }'; }
long() { ffprobe -v error -show_entries format=duration -of csv=p=0 "$made/draft.mp4" | awk -v s="$1" '{ exit !($1 > s - 0.1 && $1 < s + 0.1) }'; }

out="$(mktemp -d)"
trap 'rm -rf "$out"' EXIT
step "it's sound"                         "$terral" film check
step "a frame of land"                    photo land land1
step "and again"                          photo land land2
step "the same picture, to the byte"      cmp "$out/land1.png" "$out/land2.png"
step "a sheep walking, its cue given"     photo walk walk1
step "and again"                          photo walk walk2
step "the same sheep, as near as it goes" near "$out/walk1.png" "$out/walk2.png"
step "the film, cut and dissolved"        "$terral" film draft
step "and as long as its cut says, 5.5 s" long 5.5
exit "$failed"
