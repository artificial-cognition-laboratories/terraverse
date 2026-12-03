#!/usr/bin/env bash
# A mod's machine on a live server (sprint 142): the official buggies, each stood on the ground as the
# creative menu stands it, settled, driven, turned and stopped (--probe vehicle).
set -euo pipefail
source "$(dirname "$0")/lib/probe.sh"

probe_build
for machine in vehicles:buggy vehicles:buggy2; do
	probe_world singlenode
	export PROBE_MACHINE="$machine"
	probe_run vehicle 120 'VEHICLE .*'
	probe_zero_failed "$machine" 'VEHICLE pass'
done
