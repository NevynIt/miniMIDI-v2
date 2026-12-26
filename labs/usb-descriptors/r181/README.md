# miniMIDI Studio 1.5 · R181

Extract the ZIP. Open **Studio.html** in Chrome or Edge. See **Guide.html** for the instrument, scene, tape and port controls. Open Classic.html for earlier Studio projects, legacy simulation and monitoring. Keep the two formats separate. No installation or firmware changes are required.

## Rebuild

From the extracted source directory use Python 3 to run the first line. The full check also requires Bash, GCC 12, JDK 17 with JAVA_HOME set, Node 22, Playwright and local Chromium with CHROME set. Use a fresh working directory with space for the copied Android sources.

```sh
python3 r181/build.py R178 ../rebuilt
MISSING="$PWD/Missing.mmp" bash r181/verify.sh "$PWD/R178" "$PWD/../rebuilt"
```

From labs/usb-descriptors in the checkout the equivalent is `bash r181/verify.sh`, then `bash r181/package.sh`. Inputs are the staged R178 release and the R168 Missing.mmp fixture. The extra Classic regression used the R168 environment and `python3 r168/test.py file:///mnt/data/Crossing-1.5/R181/Classic.html`. Run r168/build.sh first in a fresh checkout. The R178 README covers rebuilding the shared WASM from source. Use a disposable copy.

## Sources

Android 121a2e1a6ea77d1d3e49c4926d4a2a26d7cf8838 via R178 e4403975a5b718bed2afca6520cfd105033ae080, with original APK evidence in /mnt/data/R176. The supplied R178 manifest SHA-256 is 6f2751081e649dd18c3c76af1d4b1ce80c9f6f361c3365b4008c8f0c32572a99. See android-delta.txt for the 108 paths changed since R170. R172 separated the audio gate, R173 expanded instruments and recording, R174 added trim and touch, R175 added GM and balance, R176 added recovery, mixed picks and chains. Studio reuses the supplied Android touch document, R178 API and the unchanged WASM. The browser replaces the Java host and file picker. R168 fc30aa25a1c52ceb617af87c7eabe97befb83e7e supplies Classic and its serial adapter.

Keep the accompanying source and notices with the application. The original TimGM6mb.sf2 by Tim Brechbill and David Bolton is under source/R178/pack/GM with its GPL-2 terms. Pocket sources and bank generation are under source/R178/android/content and android/bank.py. See source/R178/runtime/vendor, LICENSE and NOTICES.txt for the other components.
