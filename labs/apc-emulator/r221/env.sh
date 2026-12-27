p=${FIRMWARE:-/mnt/data/Firmware}
flags=(-std=c11 -Wall -Wextra -Werror -pedantic -I"$p/R204/include" -I"$p/R209/include" -I"$p/R211")
src=(lights.c "$p/R211/pixel.c" "$p/R209/comm.c")
mkdir -p build
