#!/usr/bin/env bash
# A machine over an atlas's seam (sprint 143): the official monoplane thrown east over the ring's
# wrap on the default world must come out on the far grid, going on as it was (--probe machine-seam).
set -euo pipefail
source "$(dirname "$0")/lib/probe.sh"

probe_build
probe_world terra "$probe_atlas_default"
probe_run machine-seam 150 'SEAM .*'
probe_zero_failed "machine seam" 'SEAM pass'
