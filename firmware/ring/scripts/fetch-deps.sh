#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
DEPS="$ROOT/.deps"
SDK_NAME="nRF5_SDK_17.1.0_ddde560"
SDK="$DEPS/$SDK_NAME"

if [[ -d "$SDK/components/softdevice/s112/headers" ]]; then
  echo "nRF5 SDK already present at $SDK"
  exit 0
fi

mkdir -p "$DEPS"
ZIP="$DEPS/$SDK_NAME.zip"
URLS=(
  "https://developer.nordicsemi.com/nRF5_SDK/nRF5_SDK_v17.x.x/nRF5_SDK_17.1.0_ddde560.zip"
  "https://nsscprodmedia.blob.core.windows.net/prod/software-and-other-downloads/sdks/nrf5/binaries/nrf5_sdk_17.1.0_ddde560.zip"
)

if [[ ! -f "$ZIP" ]]; then
  for url in "${URLS[@]}"; do
    echo "Downloading $url"
    if curl -fL --retry 3 --connect-timeout 20 -o "$ZIP" "$url"; then
      break
    fi
    rm -f "$ZIP"
  done
fi

if [[ ! -f "$ZIP" ]]; then
  echo "Failed to download nRF5 SDK 17.1.0. Fetch the zip from Nordic and unpack it to $SDK"
  exit 1
fi

echo "Unpacking SDK"
unzip -q -o "$ZIP" -d "$DEPS"
echo "SDK ready at $SDK"
