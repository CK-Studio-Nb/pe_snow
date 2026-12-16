#!/bin/bash
set -e
# Android NDK r29 (clang 21) 位于 /opt/android-ndk-toolchain
# 该工具链在 aarch64 主机上经 qemu 运行 x86_64 clang，
# 必须「先 -c 编译成 .o，再单独链接」，同一条命令里编译+链接会触发 SIGILL。
NDK=${NDK:-/opt/android-ndk-toolchain}
CXX=$NDK/bin/clang++
LDPATH=$NDK/bin/ld.lld
TGT=--target=aarch64-linux-android24
SYSROOT=$NDK/sysroot

OUT=build
mkdir -p $OUT

SRCS="jni/src/mem.cpp jni/src/il2cpp.cpp jni/src/esp.cpp jni/src/overlay.cpp jni/src/main.cpp"
OBJS=""

echo "[1/3] compile -> .o"
for s in $SRCS; do
  o=$OUT/$(basename ${s%.cpp}).o
  $CXX $TGT --sysroot=$SYSROOT -fPIC -O2 -std=c++17 -Wall -I jni/include -c $s -o $o
  OBJS="$OBJS $o"
done

echo "[2/3] link -> libpe_snow.so"
$CXX $TGT --sysroot=$SYSROOT -shared -fPIC \
     $OBJS -o $OUT/libpe_snow.so \
     --ld-path=$LDPATH \
     -llog -landroid -lEGL -lGLESv3 -lc++_static -lc++abi

echo "[3/3] verify"
ls -l $OUT/libpe_snow.so
$NDK/bin/llvm-strip --strip-unneeded $OUT/libpe_snow.so 2>/dev/null || true
echo "OK -> build/libpe_snow.so"
