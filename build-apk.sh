#!/bin/sh
# Construit Chantonne.apk avec les outils du SDK Android (sans Gradle).
set -e
BT=$(ls -d "$ANDROID_HOME"/build-tools/* | sort -V | tail -1)
JAR=$(ls -d "$ANDROID_HOME"/platforms/android-* | sort -V | tail -1)/android.jar
mkdir -p out/classes
"$BT/aapt2" link -o out/base.apk -I "$JAR" --manifest AndroidManifest.xml \
  --min-sdk-version 24 --target-sdk-version 34 --version-code "${GITHUB_RUN_NUMBER:-1}" --version-name 1.0
javac -encoding utf-8 --release 8 -classpath "$JAR" -d out/classes MainActivity.java
"$BT/d8" --min-api 24 --lib "$JAR" --output out $(find out/classes -name '*.class')
(cd out && zip -q base.apk classes.dex)
"$BT/zipalign" -f 4 out/base.apk out/aligned.apk
keytool -genkeypair -keystore out/key.jks -storepass chantonne -keypass chantonne -alias k \
  -keyalg RSA -keysize 2048 -validity 10000 -dname "CN=Chantonne"
"$BT/apksigner" sign --ks out/key.jks --ks-pass pass:chantonne --out Chantonne.apk out/aligned.apk
