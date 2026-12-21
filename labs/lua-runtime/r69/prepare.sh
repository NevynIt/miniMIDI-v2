#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build-r69/score
git -C ../.. archive 3027d79abf0322d52e730e8f8c423a10e26e7323:labs/sequencer include src studio/project.hpp r04/project.hpp r47/{console.cpp,night.hpp,prepare.mjs,fixtures/settings.jsonl} | tar -C build-r69/score -x
(cd build-r69/score && node r47/prepare.mjs)
