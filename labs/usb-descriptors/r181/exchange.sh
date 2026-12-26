#!/bin/bash
set -eu
cd build/r181/base
source android/env.sh
javac --release 8 -cp android/out/host -d android/out/host Exchange.java
cd android/out/host
java -Djava.library.path=. org.minimidi.crossing.Exchange
