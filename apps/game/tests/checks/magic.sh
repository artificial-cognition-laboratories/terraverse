#!/usr/bin/env bash
# Magic on a live server (sprint 184): the official magic mod's spells, frost on water and fire on wood (--probe magic).
set -euo pipefail
source "$(dirname "$0")/lib/probe.sh"

probe_build
probe_world terra "$probe_atlas_default"
probe_run magic 120 'MAGIC .*'
probe_zero_failed "magic" 'MAGIC pass'
