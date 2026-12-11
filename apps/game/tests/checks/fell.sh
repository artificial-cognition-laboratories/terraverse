#!/usr/bin/env bash
# Felling on a live server (sprint 152; 156): the biggest tree near spawn, chopped round until it snaps; it falls
# as a machine with its crown, on its hinge, and lies still where it comes down (--probe fell).
set -euo pipefail
source "$(dirname "$0")/lib/probe.sh"

probe_build
probe_world terra "$probe_atlas_default"
probe_run fell 240 'FELL .*'
probe_zero_failed "fell" 'FELL pass'
