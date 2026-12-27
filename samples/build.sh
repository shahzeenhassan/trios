#!/bin/bash
# Rebuilds the sample apps with each platform's own compilers.
# Needs: x86_64-w64-mingw32-gcc; javac + Android SDK (SDK_BT=build-tools dir, SDK_PL=platform dir); clang + ld64.lld (LLD64).
set -e; cd "$(dirname "$0")"; B=../build/samples; F=../files; rm -rf $B; mkdir -p $B $F; LLD64=${LLD64:-ld64.lld}
win(){ x86_64-w64-mingw32-gcc -O2 -s -o $F/Guess.exe windows/guess.c; x86_64-w64-mingw32-gcc -O2 -s -mwindows -o $F/Paint.exe windows/paint.c
  mkdir -p ../files32; i686-w64-mingw32-gcc -O2 -s -o ../files32/Guess.exe windows/guess.c; i686-w64-mingw32-gcc -O2 -s -mwindows -o ../files32/Paint.exe windows/paint.c; }
apk(){ local A=$B/apk; mkdir -p $A/gen $A/cls $A/dex; $SDK_BT/aapt2 compile --dir android/res -o $A/res.zip
  $SDK_BT/aapt2 link -o $A/base.apk -I $SDK_PL/android.jar --manifest android/AndroidManifest.xml --java $A/gen $A/res.zip
  javac -nowarn -source 8 -target 8 -bootclasspath $SDK_PL/android.jar:$SDK_BT/core-lambda-stubs.jar -d $A/cls $(find android/src $A/gen -name '*.java') 2>&1 | grep -E 'error' || true
  ${D8:-$SDK_BT/d8} --release --min-api 21 --lib $SDK_PL/android.jar --output $A/dex $(find $A/cls -name '*.class')
  (cd $A/dex && python3 -c "import zipfile;z=zipfile.ZipFile('../base.apk','a',zipfile.ZIP_DEFLATED);z.write('classes.dex')"); cp $A/base.apk $F/TicTacToe.apk; mkdir -p ../files32; cp $A/base.apk ../files32/TicTacToe.apk; }
mac(){ local M=$B/dmg A; A="$M/Spending.app/Contents"; mkdir -p "$A/MacOS" "$M/Tools"; T="-target x86_64-apple-macos11 -O2 -w -fno-stack-protector"
  clang $T -c mac/spend.m -o $B/spend.o; clang $T -ffreestanding -c mac/primes.c -o $B/primes.o
  L="$LLD64 -arch x86_64 -platform_version macos 11.0 11.0 -undefined dynamic_lookup"
  $L -no_fixup_chains -o "$A/MacOS/Spending" $B/spend.o; $L -fixup_chains -o "$M/Tools/primes" $B/primes.o
  echo '<?xml version="1.0"?><plist version="1.0"><dict><key>CFBundleExecutable</key><string>Spending</string><key>CFBundleName</key><string>Spending</string></dict></plist>' > "$A/Info.plist"; echo "Open Spending, or look in Tools for a command-line program." > "$M/Read me.txt"
  python3 ../tools/mkdmg.py $M "Spending" $F/Spending.dmg zlib --img $B/hfs.img; }
if [ $# -gt 0 ]; then for t in "$@"; do $t; done; else win & a=$!; apk & b=$!; mac & c=$!; r=0; for p in $a $b $c; do wait $p || r=1; done; exit $r; fi
