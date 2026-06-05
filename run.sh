#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")"

# Hardcoded Delta Exchange API credentials.
# Replace these values with your real key and secret.
# API_KEY="SVan0NRLz8C6GmwUQrzbgLGZbY1Y5T"
# API_SECRET="VowNJKkBVrgg0TxlaRBjD2w9vRJyLJJP6OthbHKrxsIVOov9Yq6bu9mAV6Ql"

API_KEY="GWL51PtL0dFljhmbyT5p1mwlXAqFJ6"
API_SECRET="HQP28X8a40COesOt87pXOjqPTEpGbOegh9jmN7UBjq0Wgnmsd64W6T9808oG"
BASE_URL="https://cdn-ind.testnet.deltaex.org"

if [[ -z "$API_KEY" || "$API_KEY" == "YOUR_API_KEY" || -z "$API_SECRET" || "$API_SECRET" == "YOUR_API_SECRET" ]]; then
  echo "Error: API_KEY and API_SECRET must be set in run.sh"
  exit 1
fi

BIN="./build/GENAI"
if [[ ! -x "$BIN" ]]; then
  echo "Error: executable not found: $BIN"
  echo "Build the project first with: cmake --build build --target GENAI"
  exit 1
fi

exec "$BIN" --mode live --api-key "$API_KEY" --api-secret "$API_SECRET" --base-url "$BASE_URL" "$@"
