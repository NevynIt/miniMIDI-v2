#!/bin/bash
set -eu
cd "$(dirname "$0")"
source android/env.sh
(cd android; bash host.sh; bash mobile-test.sh)
cp Room.mmp android/out/host/
javac --release 8 -cp android/out/host -d android/out/host RoomExchange.java
(cd android/out/host; java -Djava.library.path=. org.minimidi.crossing.RoomExchange)
cp android/out/host/AndroidRoom.mmp .
