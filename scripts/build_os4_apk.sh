#!/usr/bin/env bash
# Build and package OS4. Debug uses the public test key; Release stays unsigned.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
VARIANT="${1:-debug}"
if [[ $# -gt 1 || ( "$VARIANT" != debug && "$VARIANT" != release ) ]]; then
  echo "Usage: $0 [debug|release]" >&2
  exit 2
fi
OUT_DIR="$ROOT/build/outputs/os4"
mkdir -p "$OUT_DIR"

cd "$ROOT"
bash os4/native/build.sh

if [[ "$VARIANT" == release ]]; then
  ./gradlew testDebugUnitTest assembleRelease --quiet
  shopt -s nullglob
  apks=(build/outputs/apk/release/*-unsigned.apk)
  [[ ${#apks[@]} -eq 1 ]] || { echo "Expected exactly one unsigned release APK" >&2; exit 1; }
  output="$OUT_DIR/LiquidDock-release-unsigned.apk"
  python3 os4/tools/package_native.py "${apks[0]}" os4/out/libliquiddock4.so "$output"
  python3 os4/tools/verify_installer.py "$output" os4/out/libliquiddock4.so
  echo "Unsigned release payload: $output (use isolated release signing)"
else
  ./gradlew testDebugUnitTest assembleDebug --quiet
  shopt -s nullglob
  apks=(build/outputs/apk/debug/*.apk)
  [[ ${#apks[@]} -eq 1 ]] || { echo "Expected exactly one debug APK" >&2; exit 1; }
  output="$OUT_DIR/LiquidDock-debug-signed.apk"
  bash scripts/ci_package_os4_apk.sh "${apks[0]}" "$output"
  echo "Ready to install: $output"
fi
