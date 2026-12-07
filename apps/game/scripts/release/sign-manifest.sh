#!/usr/bin/env bash
# Signs a release's manifest (the game's manifest.json, or the launcher's launcher.json) with the
# update key, writing <file>.sig, and checks it against the public half the game and install.sh
# trust (update-key.pub), so a release never ships a signature it would refuse.
#   UPDATE_SIGNING_KEY=<pem> apps/game/scripts/release/sign-manifest.sh <folder> [file, default manifest.json]
# The private key exists only as the release's UPDATE_SIGNING_KEY secret: it touches the disk only
# in a 0600 file removed on exit.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
dir="$1"
file="${2:-manifest.json}"
[[ -n "${UPDATE_SIGNING_KEY:-}" ]] || { echo "sign-manifest: UPDATE_SIGNING_KEY isn't set" >&2; exit 1; }

key="$(mktemp)"
trap 'rm -f "$key"' EXIT
(umask 077; printf '%s\n' "$UPDATE_SIGNING_KEY" > "$key")
cd "$dir"
openssl pkeyutl -sign -inkey "$key" -rawin -in "$file" -out "$file.sig"
openssl pkeyutl -verify -pubin -inkey "$here/update-key.pub" -rawin -in "$file" -sigfile "$file.sig"
