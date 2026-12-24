"${cc[@]}" -I"$base" "$src/engine.cpp" player.o -o crossing
"$target-size" crossing
printf 'status\n' | "${qemu[@]}" ./crossing
