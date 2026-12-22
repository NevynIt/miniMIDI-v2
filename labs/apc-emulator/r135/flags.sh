flags=(-std=c++20 -Ibuild/r101 -Ibuild/r135 -I../patchbay/include -I../sequencer/include
 -DAPC_LIVE_SAMPLES=1 -DAPC_R105=1 -DAPC_R135=1 -DPATCHBAY_FIXED16=1
 -Wall -Wextra -Werror -fno-exceptions -fno-rtti)
stock=(../patchbay/src/engine.cpp ../sequencer/src/{editor,player,transport,record}.cpp)
direct=(-Ibuild/r135/raw/labs/mmedia -Ibuild/r135/labs/dsp-vm -DR135_FRAMES=12288 -DR134_SMALL -DR12_PAGES=8 -DR14)
