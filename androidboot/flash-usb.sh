#!/bin/bash
# Write snow-android.img to a USB drive. ERASES THE WHOLE DRIVE.
# Usage: sudo bash flash-usb.sh /dev/sdX
set -euo pipefail
img="$(dirname "$(readlink -f "$0")")/snow-android.img"
die() { echo "STOP: $*" >&2; exit 1; }

dev="${1:-}"
[ -n "$dev" ] || { lsblk -d -o NAME,TRAN,SIZE,MODEL; die "give the USB drive, for example /dev/sdc"; }
dev="$(readlink -f "$dev")"
[ -b "$dev" ] || die "$dev is not a drive"
[ "$(lsblk -dno TYPE "$dev")" = disk ] || die "$dev is a partition or not a disk; give the whole drive"
[ "$(lsblk -dno TRAN "$dev" | tr -d ' ')" = usb ] || die "$dev is not a USB drive"
mounts="$(lsblk -nro MOUNTPOINT "$dev" | grep -v '^$' || true)"
if echo "$mounts" | grep -qxE '/|/boot|/boot/efi|/home|\[SWAP\]'; then
	die "$dev is the drive this Ubuntu runs from"
fi
[ -z "$mounts" ] || die "unmount it first (Files app, eject button is not enough). Mounted at: $mounts"
[ -f "$img" ] || die "missing $img"
[ "$(id -u)" = 0 ] || die "run with sudo"

echo "About to ERASE everything on:"
lsblk -o NAME,TRAN,SIZE,MODEL,LABEL,FSTYPE "$dev"
read -r -p "Type ERASE to continue: " ans
[ "$ans" = ERASE ] || die "nothing written"

wipefs -a "$dev" >/dev/null
dd if="$img" of="$dev" bs=4M conv=fsync status=progress
cgpt repair "$dev"
sync
partprobe "$dev" 2>/dev/null || true
cgpt show "$dev"
echo "DONE. Unplug the drive."
