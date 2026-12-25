#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
cp port/*_manifest.toml inputs/
for file in port/overrides*.toml; do
  if [[ -f "$file" ]]; then cp "$file" inputs/; fi
done
cp -R port/templates inputs/
cd inputs
./rexglue-sdk/bin/rexglue codegen *_manifest.toml
test -s generated/default/sources.cmake
if [[ -f ../port/fix_generated.py ]]; then
  python3 ../port/fix_generated.py generated/default
fi
