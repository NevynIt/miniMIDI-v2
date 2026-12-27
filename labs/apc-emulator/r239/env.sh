p=${FIRMWARE:-/mnt/data/Firmware}
flags=(-std=c11 -Wall -Wextra -Werror -I"$p/R204/include" -I"$p/R207" -I"$p/R210/include" -I"$p/R224")
src=(mapper.c "$p/R210/control.c" "$p/R224/values.c" "$p/R207/memory.c")
mkdir -p build
