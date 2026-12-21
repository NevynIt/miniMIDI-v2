base=$PWD/build-r119/labs
apc=$base/apc-emulator
flags=(-I"$base"/{audio-buffers/r120,patchbay/r117,patchbay/include,sequencer/include}
       -I"$apc"/{performance,build/r101,r101/r99} -I"$PWD/r119"
       -DAPC_LIVE_SAMPLES=1 -DPATCHBAY_FIXED16=1
       -Wall -Wextra -Werror -fno-exceptions -fno-rtti)
live=("$base"/patchbay/src/engine.cpp "$base"/sequencer/src/{editor,player,transport,record}.cpp)
