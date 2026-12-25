#!/usr/bin/env bash
# Package CI and local test artifacts using only the fixed public test key.
set -euo pipefail
cd "$(dirname "$0")/.."
[[ $# == 2 ]] || { echo "Usage: $0 BASE_APK OUTPUT_APK" >&2; exit 2; }
base=$1
output=$2
native=os4/out/libliquiddock4.so
tools="${ANDROID_BUILD_TOOLS:-}"
if [[ -z "$tools" ]]; then
  sdk="${ANDROID_HOME:-${ANDROID_SDK_ROOT:-}}"
  [[ -n "$sdk" ]] || { echo "Set ANDROID_HOME or ANDROID_BUILD_TOOLS" >&2; exit 2; }
  tools="$(find "$sdk/build-tools" -mindepth 1 -maxdepth 1 -type d | sort -V | tail -1)"
fi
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
  --out "$work/signed.apk" "$work/packed.apk"
"$tools/apksigner" verify --verbose --print-certs "$work/signed.apk"
python3 os4/tools/verify_installer.py "$work/signed.apk" "$native"
mv -f "$work/signed.apk" "$output"
