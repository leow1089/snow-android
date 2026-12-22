#!/bin/bash
# Replace only the kernel partition on the Android USB drive (made by flash-usb.sh).
# Usage: sudo bash flash-kernel.sh /dev/sdX [file.kpart]
set -euo pipefail
dir="$(dirname "$(readlink -f "$0")")"
die() { echo "STOP: $*" >&2; exit 1; }
dev="$(readlink -f "${1:-/nonexistent}")"; img="${2:-$dir/snow.kpart}"
[ -b "$dev" ] || die "give the USB drive, for example /dev/sdc"
[ "$(lsblk -dno TYPE "$dev")" = disk ] || die "give the whole drive, not a partition"
[ "$(lsblk -dno TRAN "$dev" | tr -d ' ')" = usb ] || die "$dev is not a USB drive"
[ "$(lsblk -no LABEL "${dev}5" 2>/dev/null)" = SNOWLOG ] && [ "$(lsblk -no PARTLABEL "${dev}1")" = KERN ] || die "$dev is not the Android test drive"
[ -f "$img" ] || die "missing $img"
[ "$(id -u)" = 0 ] || die "run with sudo"
dd if="$img" of="${dev}1" bs=1M conv=fsync status=none
cmp -n "$(stat -c %s "$img")" "$img" "${dev}1" || die "verify failed"
echo "DONE. New kernel written to ${dev}1. Unmount SNOWLOG and unplug."
