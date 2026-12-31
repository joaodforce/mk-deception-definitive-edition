#!/bin/zsh
# builder/sdl_windows.sh FOLDER: puts our SDL3.dll into SDL's folder for MinGW (x86_64-w64-mingw32), in place of the official one. It is SDL's own source
# with builder/sdl_windows.patch. Needs cmake, ninja and Homebrew's mingw-w64. Drop this when an SDL release has the correction.
set -e
SDL=3.4.22 SUM=60311d7eb782ba4db8dcf29c01c25e04071973a464a31dd96016dcdbe3ec9427
here=${0:A:h}; to=${1:A}; [[ -f $to/bin/SDL3.dll ]] || { echo "no bin/SDL3.dll in $to"; exit 1; }
t=$(mktemp -d); trap 'rm -rf $t' EXIT; cd $t
curl -fsSL -o sdl.tar.gz https://github.com/libsdl-org/SDL/releases/download/release-$SDL/SDL3-$SDL.tar.gz
echo "$SUM  sdl.tar.gz" | shasum -a 256 -c -
tar xf sdl.tar.gz; cd SDL3-$SDL; patch -p1 < $here/sdl_windows.patch
cmake -G Ninja -B b -DCMAKE_TOOLCHAIN_FILE=build-scripts/cmake-toolchain-mingw64-x86_64.cmake -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_FLAGS=-ffile-prefix-map=$PWD=. -DCMAKE_CXX_FLAGS=-ffile-prefix-map=$PWD=. \
  -DSDL_SHARED=ON -DSDL_STATIC=OFF -DSDL_TESTS=OFF -DSDL_TEST_LIBRARY=OFF -DSDL_EXAMPLES=OFF -DSDL_HIDAPI_LIBUSB=OFF "-DSDL_VENDOR_INFO=changed for MK Deception DE" > cmake.log || { cat cmake.log; exit 1; }
ninja -C b ${MKD_JOBS:+-j$MKD_JOBS} SDL3.dll | tail -1
x86_64-w64-mingw32-strip b/SDL3.dll; cp b/SDL3.dll $to/bin/SDL3.dll; ls -l $to/bin/SDL3.dll
