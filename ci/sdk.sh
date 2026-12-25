#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/../inputs"
archive=rexglue-sdk-0.13.1-mac-arm64.zip
curl -fsSL --retry 3 "https://github.com/rexglue/rexglue-sdk/releases/download/v0.13.1/$archive" -o "$archive"
echo "95f16657b5299140a8aabea1524bca9f0f6a8df6d97a002842225e958ac03578  $archive" | shasum -a 256 -c -
unzip -q "$archive"
mv mac-arm64 rexglue-sdk
