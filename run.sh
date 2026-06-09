#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")"

# Hardcoded Delta Exchange API credentials.
API_KEY="GWL51PtL0dFljhmbyT5p1mwlXAqFJ6"
API_SECRET="HQP28X8a40COesOt87pXOjqPTEpGbOegh9jmN7UBjq0Wgnmsd64W6T9808oG"
BASE_URL="https://cdn-ind.testnet.deltaex.org"

if [[ -z "$API_KEY" || "$API_KEY" == "YOUR_API_KEY" || -z "$API_SECRET" || "$API_SECRET" == "YOUR_API_SECRET" ]]; then
  echo "Error: API_KEY and API_SECRET must be set in run.sh"
  exit 1
fi

BUILD_DIR="${1:-build}"
shift || true

cmake -S . -B "$BUILD_DIR" -DCMAKE_BUILD_TYPE=Debug >/dev/null
cmake --build "$BUILD_DIR" -j"$(sysctl -n hw.ncpu 2>/dev/null || echo 4)"

BIN="$BUILD_DIR/GENAI"
if [[ ! -x "$BIN" ]]; then
  echo "Error: executable not found: $BIN"
  exit 1
fi

echo "Debug build ready: $BIN"
echo "To debug with LLDB: lldb $BIN -- <args>"
echo "To debug with GDB: gdb --args $BIN $*"
echo ""

exec "$BIN" --mode live --api-key "$API_KEY" --api-secret "$API_SECRET" --base-url "$BASE_URL" "$@"
