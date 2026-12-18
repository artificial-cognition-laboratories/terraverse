#!/usr/bin/env bash
# Disc and cube worlds (sprint 188: .agents/planning/sprint-188-world-shapes.md), made headless
# from their codes: inside the edge, bedrock at the bottom and ground over it; past it, nothing
# (--probe plane: apps/game/tests/probe/plane.cpp). A disc of the planet's land, a cube of noise.
set -euo pipefail
source "$(dirname "$0")/lib/probe.sh"

probe_build
for code in \
	TF28.ZmxhdA.AAKAqoCAAGZAgICAgICAgICCVQEAALDkjDk \
	TF28.ZmxhdA.AAKAqoCAAGZAgICAgICAgICCVQIAAYAAgAA; do
	probe_world plane "$code"
	probe_run plane 300 'PLANE .*'
	probe_zero_failed "plane $code" 'PLANE pass'
	rm -rf "$work"
done
