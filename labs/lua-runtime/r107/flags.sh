b=${R107_TREE:-build-r107}
apc="$b/apc-emulator"
flags=(-std=c++20 -I"$apc/build/r101" -I"$apc/performance" -I"$apc/r101" -I"$b/patchbay/include" -I"$b/sequencer/include"
       -DAPC_R105=1 -DAPC_LIVE_SAMPLES=1 -DPATCHBAY_FIXED16=1 -Wall -Wextra -Werror -fno-exceptions -fno-rtti)
engine=("$b"/patchbay/src/engine.cpp "$b"/sequencer/src/{editor,player,transport,record}.cpp)
