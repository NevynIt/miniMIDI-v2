#!/bin/bash
# Linux x86_64. Override paths to use an existing Android SDK and JDK.
cd "$(dirname "${BASH_SOURCE[0]}")"
ROOT="$PWD"
SDK="${SDK:-$ROOT/../android-sdk}"
NDK="${NDK:-$SDK/android-ndk-r27d}"
TOOLS="${TOOLS:-$SDK/android-15}"
ANDROID_JAR="${ANDROID_JAR:-$SDK/android-35/android.jar}"
export JAVA_HOME="${JAVA_HOME:-$SDK/jdk-17.0.21.1+2}"
export PATH="$JAVA_HOME/bin:$TOOLS:$PATH"
BASE="$ROOT/engine/labs/apc-emulator"
native() (
  cd "$BASE"
  "$@" -std=c++20 -O3 -I. -Ibuild/r101 -I../patchbay/include -I../sequencer/include \
    -DAPC_LIVE_SAMPLES=1 -DAPC_R105=1 -DPATCHBAY_FIXED16=1 -fno-exceptions -fno-rtti \
    -fPIC -ffunction-sections -fdata-sections -fvisibility=hidden -shared -Wl,--gc-sections,-z,defs \
    "$ROOT/app/bridge.cpp" ../patchbay/src/engine.cpp ../sequencer/src/{editor,player,transport,record}.cpp
)
