#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
ulimit -c 0
bash r99/prepare.sh
source r99/flags.sh
for test in r99/check.cpp "$apc/performance/test.cpp"; do
  [[ ! -e /tmp/minimidi-watch-20261219/STOP ]]
  g++ "${flags[@]}" -g -O1 -no-pie -fsanitize=address,undefined -fno-sanitize-recover=all "$test" "${stock[@]}" -o build-r99/test
  if [[ $test == r99/check.cpp ]]; then
    build-r99/test > build-r99/checks.csv
    python3 - <<'PY'
import csv,json
vectors=json.load(open('build-r99/bank/vectors.json'))
rows=list(csv.DictReader(open('build-r99/checks.csv')))
assert len(rows)==76
for row in rows:
    entry=vectors[row['bank']]['entries'][int(row['id'])]
    i=[32,64,96,127].index(int(row['velocity']))
    assert row['sourceCRC']==entry['strengthCRC32'][i]
    assert int(row['frames48'])==entry['frames']*2
    if i==3: assert row['outputCRC']==entry['pcm48CRC32']
print('R98 vectors passed, 76 strengths and 19 root 48 kHz CRCs')
PY
    cmp build-r99/checks.csv r99/results/checks.csv
  else
    build-r99/test
  fi
done
