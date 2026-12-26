host="$src/build/android/out/host"
cp AAEEA.mmp "$host/"
cp pack/{Pocket.pcm,GM/TimGM6mb.sf2} "$host/"
(cd "$host"; java -Djava.library.path=. org.minimidi.crossing.Exchange)
cp "$host/Android.mmp" .
python3 -B "$src/exchange.py" "${qemu[@]}" ./crossing
sha256sum AAEEA.mmp Android.mmp crossing
