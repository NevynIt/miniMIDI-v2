set -eu
mkdir -p build/android
if [ ! -f build/android/host.sh ];then
 git -C ../../.. archive 121a2e1:labs/android/r170|tar xf - -C build/android
fi
cd build/android
source env.sh
bash host.sh
bash mobile-test.sh
javac --release 8 -cp out/host -d out/host ../../Exchange.java
java -Xcheck:jni -Djava.library.path=out/host -cp out/host org.minimidi.crossing.Exchange ../work/build/test/After.mmp ../android.mmp
cd ../work
g++ -std=c++20 -O2 -Iinputs/common/runtime -Iinputs/common/runtime/vendor/r160 ../../return.cpp build/player.o -o build/return
build/return ../android.mmp
