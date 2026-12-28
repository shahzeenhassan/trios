#!/bin/bash
# Builds the conformance programs into build/tests (same tools as samples/build.sh).
set -e; cd "$(dirname "$0")"; O=../build/tests; rm -rf $O; mkdir -p $O/cls $O/dex; LLD64=${LLD64:-ld64.lld}
(x86_64-w64-mingw32-gcc -O2 -w -o $O/crt.exe conf/crt.c; x86_64-w64-mingw32-gcc -O1 -w -o $O/crash.exe conf/crash.c; x86_64-w64-mingw32-gcc -O1 -w -o $O/spin.exe conf/spin.c) & a=$!
x86_64-w64-mingw32-g++ -O2 -s -static -o $O/cpp.exe conf/cpp.cpp & b=$!
(echo 'int x;' >/dev/null; $SDK_BT/aapt2 link -o $O/java.apk -I $SDK_PL/android.jar --manifest java/AndroidManifest.xml
 javac -nowarn -source 8 -target 8 -bootclasspath $SDK_PL/android.jar:$SDK_BT/core-lambda-stubs.jar -d $O/cls java/src/t/Main.java 2>&1 | grep -A3 'error:' || true
 ${D8:-$SDK_BT/d8} --release --min-api 21 --lib $SDK_PL/android.jar --output $O/dex $(find $O/cls -name '*.class')
 cd $O/dex; python3 -c "import zipfile;z=zipfile.ZipFile('../java.apk','a',zipfile.ZIP_DEFLATED);z.write('classes.dex')") & c=$!
(mkdir -p $O/dbc $O/dbd; $SDK_BT/aapt2 link -o $O/db.apk -I $SDK_PL/android.jar --manifest db/AndroidManifest.xml
 javac -nowarn -source 8 -target 8 -bootclasspath $SDK_PL/android.jar:$SDK_BT/core-lambda-stubs.jar -d $O/dbc db/src/t/Db.java 2>&1 | grep -A3 'error:' || true
 ${D8:-$SDK_BT/d8} --release --min-api 21 --lib $SDK_PL/android.jar --output $O/dbd $(find $O/dbc -name '*.class')
 cd $O/dbd; python3 -c "import zipfile;z=zipfile.ZipFile('../db.apk','a',zipfile.ZIP_DEFLATED);z.write('classes.dex')") & d=$!
(mkdir -p $O/natc $O/natd $O/natl/lib/arm64-v8a; clang --target=aarch64-linux-android21 -O2 -fPIC -shared -nostdlib -o $O/natl/lib/arm64-v8a/libnat.so nat/jni/nat.c
 $SDK_BT/aapt2 link -o $O/nat.apk -I $SDK_PL/android.jar --manifest nat/AndroidManifest.xml
 javac -nowarn -source 8 -target 8 -bootclasspath $SDK_PL/android.jar -d $O/natc nat/src/t/Nat.java 2>&1 | grep -A3 'error:' || true
 ${D8:-$SDK_BT/d8} --release --min-api 21 --lib $SDK_PL/android.jar --output $O/natd $(find $O/natc -name '*.class')
 cd $O/natd; python3 -c "import zipfile;z=zipfile.ZipFile('../nat.apk','a',zipfile.ZIP_DEFLATED);z.write('classes.dex')"; cd ../natl; python3 -c "import zipfile;z=zipfile.ZipFile('../nat.apk','a',zipfile.ZIP_DEFLATED);z.write('lib/arm64-v8a/libnat.so')") & e=$!
(mkdir -p $O/glc $O/gld; $SDK_BT/aapt2 link -o $O/gl.apk -I $SDK_PL/android.jar --manifest gl/AndroidManifest.xml
 javac -nowarn -source 8 -target 8 -bootclasspath $SDK_PL/android.jar -d $O/glc gl/src/t/Gl.java 2>&1 | grep -A3 'error:' || true
 ${D8:-$SDK_BT/d8} --release --min-api 21 --lib $SDK_PL/android.jar --output $O/gld $(find $O/glc -name '*.class')
 cd $O/gld; python3 -c "import zipfile;z=zipfile.ZipFile('../gl.apk','a',zipfile.ZIP_DEFLATED);z.write('classes.dex')") & f=$!
r=0; for p in $a $b $c $d $e $f; do wait $p || r=1; done
P=../build/tests32; mkdir -p $P; for x in crt crash spin; do i686-w64-mingw32-gcc -O1 -w -o $P/$x.exe conf/$x.c; done; i686-w64-mingw32-g++ -O2 -s -static -o $P/cpp.exe conf/cpp.cpp # for trios-32.iso
S=../build/samples/dmg; for m in bzip2 raw; do python3 ../tools/mkdmg.py $S Spending $O/$m.dmg $m; done; ls $O; exit $r
