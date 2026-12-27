p=${FIRMWARE:-/mnt/data/Firmware}
flags=(-std=c11 -Wall -Wextra -Werror -I"$p/R204/include" -I"$p/R207" -I"$p/R209/include" -I"$p/R215" -I"$p/R240")
src=(apc.c "$p/R209/comm.c" "$p/R240/action.c" "$p/R215/async215.c" "$p/R207/memory.c")
mkdir -p build
