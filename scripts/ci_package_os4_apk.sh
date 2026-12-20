#!/usr/bin/env bash
# Only for CI test artifacts. Never use a production signing key here.
set -euo pipefail
cd "$(dirname "$0")/.."
[[ $# == 2 ]] || { echo "Usage: $0 BASE_APK OUTPUT_APK" >&2; exit 2; }
base=$1
output=$2
native=os4/out/libliquiddock4.so
tools="$(find "${ANDROID_HOME:?}/build-tools" -mindepth 1 -maxdepth 1 -type d | sort -V | tail -1)"
[[ -x "$tools/apksigner" ]] || { echo "apksigner not found" >&2; exit 1; }

work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
# Packaging adds both LSPosed's native entry and the .so, 16 KiB aligned.
# Do not run zipalign -p afterwards: it can reduce this to 4 KiB.
python3 os4/tools/package_native.py "$base" "$native" "$work/packed.apk"
python3 os4/tools/verify_installer.py "$work/packed.apk" "$native"
"$tools/apksigner" sign \
  --ks signing/hellovoid-debug.keystore \
  --ks-key-alias hellovoid-debug \
  --ks-pass pass:hellovoid-debug \
  --key-pass pass:hellovoid-debug \
  --v1-signing-enabled false \
  --v2-signing-enabled true \
  --alignment-preserved true \
  --out "$output" "$work/packed.apk"
"$tools/apksigner" verify --verbose --print-certs "$output"
python3 os4/tools/verify_installer.py "$output" "$native"
