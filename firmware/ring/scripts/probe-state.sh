#!/usr/bin/env bash
# Dump markers, MBR magic, reset cause, and VTOR after a SoftDevice test.
set -euo pipefail
CHIP=nRF52805_xxAA
PROBE="${PROBE:-$HOME/.local/bin/probe-rs}"

echo "==== 0x20000000 MBR / 0x20001F00 LOW / 0x20002400 HIGH ===="
"$PROBE" read --chip "$CHIP" b32 0x20000000 1
"$PROBE" read --chip "$CHIP" b32 0x20001F00 4
"$PROBE" read --chip "$CHIP" b32 0x20002400 1
echo "==== RESETREAS / HFCLKSTAT ===="
"$PROBE" read --chip "$CHIP" b32 0x40000400 1
"$PROBE" read --chip "$CHIP" b32 0x4000040C 1
echo "==== VTOR / app vector ===="
"$PROBE" read --chip "$CHIP" b32 0xE000ED08 1
"$PROBE" read --chip "$CHIP" b32 0x00019000 2
echo "==== decode ===="
echo "LOW1=4C4F5731 HIG1=48494731 FLT1=464C5431 DEAD=poison ADV!=41445621"
