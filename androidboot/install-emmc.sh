#!/bin/bash
# Run on the laptop. Installs Android to the Chromebook's internal storage over Wi-Fi.
# Usage: bash install-emmc.sh CHROMEBOOK_IP [--check]
set -euo pipefail
[ $# -ge 1 ] || { echo "usage: bash install-emmc.sh CHROMEBOOK_IP [--check]"; exit 1; }
ADB="$HOME/android-snow/lineage-14.1/out/host/linux-x86/bin/adb"
T="$1:5555"; shift
"$ADB" connect "$T"
echo "If the Chromebook asks to allow debugging, tap OK."
timeout 120 "$ADB" -s "$T" wait-for-device
"$ADB" -s "$T" root || true
sleep 4
"$ADB" connect "$T"
timeout 60 "$ADB" -s "$T" wait-for-device
"$ADB" -s "$T" shell -t snow-install "$@"
