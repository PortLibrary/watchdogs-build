#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
inputs=$(cd "${PORT_INPUTS:?Set PORT_INPUTS to the prepared local directory}" && pwd -P)
prefix=$(sed -nE 's/^set\(([A-Za-z0-9_]+)_METAL_DRIVER .*/\1/p' port/ios-app/CMakeLists.txt)
[[ "$prefix" =~ ^[A-Za-z0-9_]+$ ]] || { echo "Expected one Metal driver setting" >&2; exit 1; }
cmake -S port/ios-app -B build -G Ninja --fresh \
  -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_SYSROOT=iphoneos \
  -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_OSX_DEPLOYMENT_TARGET=18.0 \
  -DCMAKE_BUILD_TYPE=Release -DREXGLUE_RECOMP_OPTIMIZATION=O1 \
  -DREXGLUE_SDK="$inputs/rexglue-sdk" \
  -DREXGLUE_IOS_SOURCE="$inputs/rexglue-source" \
  -D"${prefix}_GENERATED_DIR=$inputs/generated/default" \
  -D"${prefix}_METAL_DRIVER=$inputs/xenios-gpu/ios/librexgpu-xenos-metal.dylib" \
  -D"${prefix}_APP_ICON_ASSETS=$inputs/AppIcon.xcassets"
cmake --build build --parallel "${JOBS:-4}"
