#!/usr/bin/env bash
# Wake nRF52805 from SYSTEMOFF (or a stuck run) with a power cycle, then flash app.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
PROBE="${PROBE:-$HOME/.local/bin/probe-rs}"
CHIP=nRF52805_xxAA
HEX="$ROOT/build/ring.hex"
TRIES="${TRIES:-40}"

if [[ ! -f "$HEX" ]]; then
  echo "Missing $HEX — run: make -C $ROOT all"
  exit 1
fi

cat <<'EOF'
Wake + flash (nRF52805 ring)
----------------------------
1. Wire SWD: Pico GP2→SWCLK, GP3→SWDIO, GND→GND.
2. Power the ring: 5 V on the charge pads (Pico VBUS is fine).
   Do NOT tie Pico 3V3 to VDD_3V0 if a cell is on BPOS.
3. HARD WAKE: remove 5 V for ~2 s, plug 5 V back in (POR reset).
   Optional: tap any button once right after power returns.
4. Keep SWD connected; this script retries flash for ~40 s.

Note: SYSTEMOFF kills SWD on many boards. Power cycle is the reliable wake.
      After a good flash, unplug SWDIO/SWCLK for phone BLE scans.

EOF

echo "Waiting for target / flashing (up to $TRIES tries)..."
for ((i = 1; i <= TRIES; i++)); do
  if "$PROBE" download --speed 500 --chip "$CHIP" --binary-format hex "$HEX" 2>/dev/null; then
    echo "Download OK (try $i)."
    if "$PROBE" reset --chip "$CHIP" 2>/dev/null; then
      echo "Reset OK."
    else
      echo "Reset failed — power-cycle once; firmware may still run."
    fi
    echo "Done. Unplug SWDIO/SWCLK, scan for Keyfob-* in Mentra (~15 s)."
    exit 0
  fi
  printf '.'
  sleep 1
done

echo
echo "Flash failed: no SWD halt. Check power, wiring, and repeat step 3 (power cycle)."
exit 1
