set -eu
cd "$(dirname "$0")"
bash build.sh
bash test.sh
i=0
for b in waveshare_rp2040_pizero r9_weact waveshare_rp2040_zero yd163; do
 echo "$b"
 python3 audit.py "$WORK" "$b"
 io="$WORK/inputs/R163"
 g++ -std=c++20 -O2 -DR163_BOARD=$i -DR163_REPLAY -I"$WORK/inputs/R164/runtime/vendor/r158" -I"$io/build/inputs/r112" -I"$io/build/inputs" -I"$io" "$io/replay.cpp" -o "$WORK/$b/usb"
 "$WORK/$b/usb" "$WORK/$b/config"
 i=$((i+1))
done
