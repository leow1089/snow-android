#!/bin/bash
# Replace only the Android system partition on the USB drive. Keeps data and settings.
# Usage: sudo bash flash-system.sh /dev/sdX
set -euo pipefail
dir="$(dirname "$(readlink -f "$0")")"
die() { echo "STOP: $*" >&2; exit 1; }
dev="$(readlink -f "${1:-/nonexistent}")"; img="$dir/system.raw"
[ -b "$dev" ] || die "give the USB drive, for example /dev/sdc"
[ "$(lsblk -dno TYPE "$dev")" = disk ] || die "give the whole drive, not a partition"
[ "$(lsblk -dno TRAN "$dev" | tr -d ' ')" = usb ] || die "$dev is not a USB drive"
[ "$(lsblk -no PARTLABEL "${dev}2" 2>/dev/null)" = SYSTEM ] && [ "$(lsblk -no PARTLABEL "${dev}1")" = KERN ] || die "$dev is not the Android test drive"
[ -z "$(lsblk -nro MOUNTPOINT "${dev}2" | tr -d '[:space:]')" ] || die "unmount ${dev}2 first"
[ -f "$img" ] || die "missing $img"
[ "$(id -u)" = 0 ] || die "run with sudo"
dd if="$img" of="${dev}2" bs=4M conv=fsync status=progress
echo "DONE. System partition updated."
