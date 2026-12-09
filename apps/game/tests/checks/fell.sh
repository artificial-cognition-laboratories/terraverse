#!/usr/bin/env bash
# Felling on a live server (sprint 152): a tree the land grew, chopped from one side until it snaps; it falls
# as a machine with its crown and comes to rest as a log (--probe fell).
set -euo pipefail
source "$(dirname "$0")/lib/probe.sh"

probe_build
probe_world terra "$probe_atlas_default"
probe_run fell 240 'FELL .*'
probe_zero_failed "fell" 'FELL pass'
