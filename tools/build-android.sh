#!/usr/bin/env bash
# Run with bash on Linux x86-64 using the Android NDK.
set -eu
ndk=${ANDROID_NDK_HOME:-${ANDROID_NDK_ROOT:-}}
bin="${ndk:?Set ANDROID_NDK_HOME}/toolchains/llvm/prebuilt/linux-x86_64/bin"
mkdir -p build/android
for abi in aarch64 x86_64; do
    exe="build/android/orku-$abi"
    "$bin/${abi}-linux-android28-clang++" -std=c++20 -DORKU_PORTABLE -O2 -pthread \
        -static-libstdc++ -Wl,-z,max-page-size=16384 src/main.cpp -o "$exe"
    "$bin/llvm-readelf" -h "$exe" | grep -E 'Class:|Machine:'
done
