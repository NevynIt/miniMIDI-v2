#!/bin/bash
set -eu
cd "$(dirname "$0")"
cd room
node unit.mjs
node model.mjs
if [ "${1:-}" = exchange ]; then
  ROOM_EXPORT=../Room.mmp node duet.cjs
  bash ../exchange.sh
fi
ANDROID_RETURN=../AndroidRoom.mmp node duet.cjs
