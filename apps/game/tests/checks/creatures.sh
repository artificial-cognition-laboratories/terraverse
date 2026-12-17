#!/usr/bin/env bash
# Creatures on a live server (sprint 177): an egg hatches one, it wanders on its feet, it's saved as itself, and
# punched it runs, and dies (--probe creatures).
set -euo pipefail
source "$(dirname "$0")/lib/probe.sh"

probe_build
probe_world singlenode
probe_run creatures 120 'CREATURES .*'
probe_zero_failed "creatures" 'CREATURES pass'
