#!/usr/bin/env bash
set -euo pipefail

# pe_snow build script - works on BOTH:
#   1) official Android NDK (toolchains/llvm/prebuilt/<host>/bin)  <- GitHub Actions
#   2) local flattened NDK at /opt/android-ndk-toolchain (bin/clang++ + sysroot/)
NDK=${NDK:-/opt/android-ndk-toolchain}

if [ -x "$NDK/toolchains/llvm/prebuilt/linux-x86_64/bin/clang++" ]; then
  # ---- official NDK layout ----
  HOSTBIN="$NDK/toolchains/llvm/prebuilt/linux-x86_64/bin"
  API=24
  CXX="$HOSTBIN/clang++"
  TGT="--target=aarch64-linux-android$API"
  SYSROOT_FLAGS="--sysroot=$NDK/toolchains/llvm/prebuilt/linux-x86_64/sysroot"
  LD_PATH_FLAG=""
  LINK_EXTRA="-llog -landroid -lEGL -lGLESv3"
else
  # ---- flattened local NDK ----
  CXX="$NDK/bin/clang++"
  TGT="--target=aarch64-linux-android24"
  SYSROOT_FLAGS="--sysroot=$NDK/sysroot"
  LD_PATH_FLAG="--ld-path=$NDK/bin/ld.lld"
  LINK_EXTRA="-llog -landroid -lEGL -lGLESv3 -lc++_static -lc++abi"
fi

echo "NDK  = $NDK"
echo "CXX  = $CXX"
echo "TGT  = $TGT"

OUT=build
mkdir -p "$OUT"

SRCS="jni/src/mem.cpp jni/src/il2cpp.cpp jni/src/esp.cpp jni/src/overlay.cpp jni/src/main.cpp"
OBJS=""

echo "[1/3] compile -> .o"
for s in $SRCS; do
  o="$OUT/$(basename "${s%.cpp}").o"
  # 分开编译（不要和链接合并，扁平 NDK 下会崩）
  "$CXX" $TGT $SYSROOT_FLAGS -fPIC -O2 -std=c++17 -Wall -I jni/include -c "$s" -o "$o"
  OBJS="$OBJS $o"
done

echo "[2/3] link -> $OUT/libpe_snow.so"
"$CXX" $TGT $SYSROOT_FLAGS -shared -fPIC $LD_PATH_FLAG \
     $OBJS -o "$OUT/libpe_snow.so" $LINK_EXTRA

echo "[3/3] verify"
ls -l "$OUT/libpe_snow.so"
if [ -x "$NDK/toolchains/llvm/prebuilt/linux-x86_64/bin/llvm-strip" ]; then
  "$NDK/toolchains/llvm/prebuilt/linux-x86_64/bin/llvm-strip" --strip-unneeded "$OUT/libpe_snow.so" || true
elif [ -x "$NDK/bin/llvm-strip" ]; then
  "$NDK/bin/llvm-strip" --strip-unneeded "$OUT/libpe_snow.so" 2>/dev/null || true
fi
echo "OK -> $OUT/libpe_snow.so"
