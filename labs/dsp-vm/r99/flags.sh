apc=build-r99/labs/apc-emulator
stock=("$apc"/../patchbay/src/engine.cpp "$apc"/../sequencer/src/{editor,player,transport,record}.cpp)
flags=(-std=c++20 -I"$apc"/{performance,build/live,../patchbay/include,../sequencer/include}
       -DPATCHBAY_FIXED16 -Wall -Wextra -Werror -fno-exceptions -fno-rtti)
