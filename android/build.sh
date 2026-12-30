#!/bin/zsh
# Builds the app for Android: android/build.sh [install]. With "install" it goes to the device that adb knows.
# Needs Android's SDK with its build tools, a platform and the NDK, and Java 17 or newer; see docs/ANDROID.md.
# Run setup.py first. The app contains files from your discs, so it is only for your own devices.
# With "kit FOLDER ICON" it only makes what the builder takes along: the app without the game and without anything from a disc (builder/kit.py).
# MKD_TEST=1 makes a small app without those files, which listens to test options and takes data/ from its folder on the device (MKD_PUSH=1 sends it);
# MKD_WHOLE=1 as well leaves the files in.
set -e; setopt extendedglob; cd ${0:A:h}
SDL_VERSION=3.4.22 ID=${MKD_APP_ID:-dev.joaodforce.mkdeception}
export ANDROID_HOME=${ANDROID_HOME:-$HOME/Library/Android/sdk}
if [[ -z ${JAVA_HOME:-} && -d /opt/homebrew/opt/openjdk/libexec/openjdk.jdk/Contents/Home ]]; then export JAVA_HOME=/opt/homebrew/opt/openjdk/libexec/openjdk.jdk/Contents/Home; fi
[[ -z ${JAVA_HOME:-} ]] || path=($JAVA_HOME/bin $path)
newest() { local found=($1/*~*(beta|ext)*(N/nOn)); [[ -n $found ]] || { echo "nothing in $1: see docs/ANDROID.md" >&2; exit 1; }; print -r -- $found[1]; }
tools=$(newest $ANDROID_HOME/build-tools) platform=$(newest $ANDROID_HOME/platforms)/android.jar ndk=${MKD_NDK:-$(newest $ANDROID_HOME/ndk)}
host=($ndk/toolchains/llvm/prebuilt/*(/[1])); export NDK=$host[1] DROIDSDL=$PWD/SDL3
if [[ ! -e SDL3/lib/libSDL3.so ]]; then
  echo "fetching SDL $SDL_VERSION"; rm -rf SDL3; mkdir -p SDL3/lib SDL3/parts
  curl -fL -o SDL3/sdl.zip https://github.com/libsdl-org/SDL/releases/download/release-$SDL_VERSION/SDL3-devel-$SDL_VERSION-android.zip
  unzip -qj SDL3/sdl.zip '*.aar' -d SDL3; unzip -q SDL3/*.aar -d SDL3/parts
  cp SDL3/parts/classes.jar SDL3/; cp -R SDL3/parts/prefab/modules/SDL3-Headers/include SDL3/; cp SDL3/parts/prefab/modules/SDL3-shared/libs/android.arm64-v8a/libSDL3.so SDL3/lib/
  rm -rf SDL3/parts SDL3/sdl.zip SDL3/*.aar
fi
OUT=out ICON=icon; [[ ${1:-} != kit ]] || { OUT=$2 ICON=$3; }
mkdir -p $OUT/lib/arm64-v8a $OUT/classes
[[ ${1:-} = kit ]] || { TARGET=android OUT=$PWD/out/libmkd.so ../build.sh; $NDK/bin/llvm-strip -o out/lib/arm64-v8a/libmkd.so out/libmkd.so; }
$NDK/bin/clang --target=aarch64-linux-android29 -O2 -Wall -fPIC -shared -s -I$DROIDSDL/include main.c -o $OUT/lib/arm64-v8a/libmain.so -L$DROIDSDL/lib -lSDL3 -llog -ldl -Wl,-z,max-page-size=16384
cp SDL3/lib/libSDL3.so $OUT/lib/arm64-v8a/
[[ -e $ICON ]] || python3 ../tools/icon.py
rm -rf $OUT/classes; mkdir $OUT/classes; javac -nowarn --release 17 -cp $platform:SDL3/classes.jar -d $OUT/classes java/**/*.java
$tools/d8 --release --min-api 29 --lib $platform --output $OUT $OUT/classes/**/*.class SDL3/classes.jar
$tools/aapt2 compile --dir res -o $OUT/res.zip; $tools/aapt2 compile --dir $ICON -o $OUT/icon.zip
$tools/aapt2 link -o $OUT/base.apk -I $platform --manifest AndroidManifest.xml --rename-manifest-package $ID --version-code ${MKD_VERSION_CODE:-1} --version-name 1.0 ${MKD_TEST:+--debug-mode} $OUT/res.zip $OUT/icon.zip
[[ ${1:-} != kit ]] || exit 0
python3 pack.py out/base.apk out/MKDeception.apk $([[ -z ${MKD_TEST:-} || -n ${MKD_WHOLE:-} ]] || echo --without-data)
[[ -e own.keystore ]] || keytool -genkeypair -keystore own.keystore -storepass android -alias own -keyalg RSA -keysize 3072 -validity 20000 -dname "CN=MK Deception own build" 2> /dev/null
$tools/apksigner sign --ks own.keystore --ks-pass pass:android --v1-signing-enabled false --v4-signing-enabled false --alignment-preserved true out/MKDeception.apk
echo "built android/out/MKDeception.apk"
[[ ${1:-} = install ]] || exit 0
adb=$ANDROID_HOME/platform-tools/adb
$adb install -r out/MKDeception.apk
if [[ -n ${MKD_PUSH:-} ]]; then
    $adb push --sync ../data /sdcard/Android/data/$ID/files/
    # files sent by an adb that runs as root would stay closed to the app
    [[ $($adb shell id -u) != 0* ]] || $adb shell "d=/data/media/0/Android/data/$ID/files; chown -R \$(stat -c %u \$d):ext_data_rw \$d/data; chcon -R u:object_r:media_rw_data_file:s0 \$d/data"
fi
