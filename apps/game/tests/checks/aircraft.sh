#!/usr/bin/env bash
# A mod's aircraft on a live server (sprint 143): the official monoplane stood on a runway as the creative
# menu stands it, its balance read, then flown off it, climbed, rolled each way, pitched and stalled (--probe aircraft).
set -euo pipefail
source "$(dirname "$0")/lib/probe.sh"

probe_build
probe_world singlenode
probe_run aircraft 150 'AIRCRAFT .*'
probe_zero_failed vehicles:plane 'AIRCRAFT pass'
