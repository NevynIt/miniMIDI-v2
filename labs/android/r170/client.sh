#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
source env.sh
mkdir -p out/client
cat >out/client/AndroidManifest.xml <<'XML'
<manifest xmlns:android="http://schemas.android.com/apk/res/android" package="org.minimidi.client">
 <uses-sdk android:minSdkVersion="26" android:targetSdkVersion="35"/>
 <application android:label="Crossing test controller"><activity android:name=".Client" android:exported="true"/></application>
</manifest>
XML
javac --release 8 -cp "$JAR" -d out/client Client.java
d8 --min-api 26 --lib "$JAR" --output out/client out/client/org/minimidi/client/*.class
aapt2 link -I "$JAR" --manifest out/client/AndroidManifest.xml -o out/controller.apk
(cd out; zip -q -j controller.apk client/classes.dex)
apksigner sign --ks "${KEY:-$HOME/.minimidi-portable-test.p12}" --ks-pass pass:android --v4-signing-enabled false out/controller.apk
