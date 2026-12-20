#!/bin/bash
# Needs Jill's current R67 assignment. Each invocation verifies silent
# workbench before loading one identical SRAM image, then verifies release.
set -euo pipefail
cd "$(dirname "$0")/.."
case "$2" in
  control) modes=(base missed normal join noA noB noC delay old wrong lost loseA loseB loseC post recover);;
  faults) modes=(normal periodic interval perframe missing repeat invalid starve late low high resume halt haltbad pad recover reset);;
  *) exit 2;;
esac
exec python3 -Bu r67/bench.py "$1" "${modes[@]}"
