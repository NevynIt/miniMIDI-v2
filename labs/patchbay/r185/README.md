# R185 · Crossing 1.5 offline comparison

Extract the complete archive and open index.html. Use build-record.md for the decision and missing tests. Run sha256sum -c artifacts.sha256 for downloads and sha256sum --quiet -c SHA256SUMS for the complete folder. Keep the sources and notices with the binaries. The APK manual is under R176. The matching Android input tree is R178/android. Historical test records in dependencies do not certify new builds.

## Reproduce in the Linux lab environment

Use the original staging paths /mnt/data/R176 and /mnt/data/Crossing-1.5/R177 through R184. The review does not modify them. The files are also included in the archive. Retain the local Git objects from miniMIDI-v2. See each staged README for prerequisites. Use GCC 12, Arm GNU Embedded, Pico SDK, Ninja, CMake, Unicorn, Node 22, Playwright Chromium, Linux QEMU cross tools, Android NDK r27d and JDK 17. Do not start a device or sound server.

From this review directory run

~~~sh
set -e
here=$PWD
t=$(mktemp -d)
bash run.sh "$t"
cd "$t"
bash "$here/android.sh"
bash R179/verify.sh
bash "$here/compare.sh"
~~~

The supplied logs replace scratch paths with SCRATCH. Each job runs in a disposable copy. The hub recipe uses sibling R177 adapter sources. Its audit removes the Pico SDK metadata sector before byte comparison. The first local wrapper omitted the sibling R179 bank and compared the unprocessed SDK file. Both wrapper errors were corrected and the hub job passed from a fresh copy. The checks use API mocks, loopback and digitally muted render buffers. No USB, display hardware, speaker, ADB session or target is needed.

R178 supplies the exact 59-event and 400,000-frame reference and compact player. R179 adds storage. R180 runs QEMU service tests and staged install rollback. R181 rebuilds Studio and drives Chromium. R182 runs two local browser seats and JNI round trips. R183 rebuilds and emulates all four linked boards. R184 runs a captured and synthetic hub plus an emulated short take. The shared storage test is deliberately separate. The supplied R176 Android 9 emulator evidence covers upgrade and restart. R185 rebuilds Android from 121a2e1, checks the signed library and uses a mock bridge against the packaged HTML. It never signs an APK.

To regenerate the index from the committed lab use python3 release.py /absolute/new/folder. The final manifest and REVISION are added after committing. The download links are relative to the complete folder. Source pins are in each REVISION and pins.sha256. Android carryover affects all targets and all six tests.
