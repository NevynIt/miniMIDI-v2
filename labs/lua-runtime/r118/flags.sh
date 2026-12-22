b=build-r118
flags=(-std=c++20 -I"$b" -I"$b/apc-emulator/performance" -I"$b/patchbay/include" -I"$b/sequencer/include" -DPATCHBAY_FIXED16 -Wall -Wextra -Werror -fno-exceptions -fno-rtti)
engine=("$b"/patchbay/src/engine.cpp "$b"/sequencer/src/{editor,player,transport,record}.cpp)
