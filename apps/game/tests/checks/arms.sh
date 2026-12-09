#!/usr/bin/env bash
# Arms on a live server (sprint 154): the official arms mod's shots flown at a wall, up and level; a charge's
# blast in stone; one charge setting off another; a grenade bursting (--probe arms).
set -euo pipefail
source "$(dirname "$0")/lib/probe.sh"

probe_build
probe_world terra "$probe_atlas_default"
probe_run arms 120 'ARMS .*'
probe_zero_failed "arms" 'ARMS pass'
