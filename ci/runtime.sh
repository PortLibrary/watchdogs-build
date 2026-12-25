#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/../inputs"
curl -fsSL --retry 3 https://raw.githubusercontent.com/ibuhs/ac3ios/eca23a965b16f45653880ccbc67d4ef51798c2e0/toolchain.tar.gz -o runtime.tar.gz
echo "aa88899b26a2ab7b4d0903eca7628345b1282acc7dabdb5f81fb36a45a2f8713  runtime.tar.gz" | shasum -a 256 -c -
tar -xzf runtime.tar.gz
