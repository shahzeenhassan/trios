#!/bin/bash
# Builds kernel/framework.dex, TriOS's own Java and Android library, from the framework/*.txt files.
# Needs: javac, Android's android.jar (only to look up class names while compiling) and d8 (in r8.jar).
# Set ANDROID_JAR and R8_JAR, for example ANDROID_JAR=~/sdk/android-34/android.jar R8_JAR=~/sdk/r8.jar
set -e; cd "$(dirname "$0")"; T=../build/framework; rm -rf $T; mkdir -p $T/src $T/cls $T/dex
python3 split.py $T/src *.txt
javac -nowarn -encoding UTF-8 -source 8 -target 8 -XDignore.symbol.file -Xmaxerrs 400 -bootclasspath "$ANDROID_JAR" -d $T/cls $(find $T/src -name '*.java') 2>&1 | grep -v '^warning\|^Note\|JAVA_TOOL' || true
[ -n "$(find $T/cls -name App.class)" ] || { echo "compile failed"; exit 1; }
java -cp "$R8_JAR" com.android.tools.r8.D8 --release --min-api 24 --android-platform-build --lib "$ANDROID_JAR" --output $T/dex $(find $T/cls -name '*.class') 2>&1 | grep -v JAVA_TOOL | head -20
cp $T/dex/classes.dex ../kernel/framework.dex; ls -l ../kernel/framework.dex
