base=$PWD/build-r128/labs
apc=$base/apc-emulator
flags=(-std=c++20 -I"$base"/{patchbay/include,sequencer/include,stack-boot/r104,stack-boot/r126}
       -I"$apc"/{performance,build/r101,r101/r99} -I"$PWD/r128"
       -DAPC_LIVE_SAMPLES=1 -DPATCHBAY_FIXED16=1
       -Wall -Wextra -Werror -fno-exceptions -fno-rtti)
live=("$base"/patchbay/src/engine.cpp "$base"/sequencer/src/{editor,player,transport,record}.cpp)
