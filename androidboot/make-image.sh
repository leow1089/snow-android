#!/bin/bash
# Pack the kernel (with Android's ramdisk inside) and the Android images into a USB image.
set -euo pipefail
cd "$HOME/android-snow/androidboot"
O=$HOME/android-snow/kernel/out-snow-android/arch/arm/boot
P=$HOME/android-snow/lineage-14.1/out/target/product/snow
S=$HOME/android-snow/lineage-14.1/out/host/linux-x86/bin/simg2img
cp /tmp/snow-kernel/out/arch/arm/boot/zImage .
cp "$O"/dts/exynos5250-snow-rev[45].dtb .
sed 's/snow boot test/snow android/' ../boottest/snow.its > snow.its
mkimage -f snow.its snow.fit >/dev/null
echo "console=tty1 loglevel=1 quiet vt.global_cursor_default=0 panic=5 rootwait androidboot.hardware=snow androidboot.selinux=permissive" > cmdline
printf 'x' > bootloader
K=/usr/share/vboot/devkeys
vbutil_kernel --pack snow.kpart --keyblock $K/kernel.keyblock --signprivate $K/kernel_data_key.vbprivk \
	--version 1 --vmlinuz snow.fit --bootloader bootloader --config cmdline --arch arm
vbutil_kernel --verify snow.kpart >/dev/null
"$S" "$P/system.img" system.raw
"$S" "$P/userdata.img" data.raw
rm -f cache.raw log.raw
truncate -s 256M cache.raw; mkfs.ext4 -q -F -L cache cache.raw
truncate -s 128M log.raw;   mkfs.ext4 -q -F -L SNOWLOG -E root_owner="$(id -u):$(id -g)" log.raw

img=snow-android.img
rm -f $img; truncate -s 4200M $img
cgpt create $img
start=8192
add() { # number label type file extra...
	local n=$1 label=$2 type=$3 file=$4; shift 4
	local bytes sectors
	bytes=$(stat -c %s "$file"); [ "$n" = 1 ] && bytes=$((16*1024*1024))
	sectors=$(( (bytes + 511) / 512 ))
	cgpt add -i "$n" -l "$label" -t "$type" -b $start -s $sectors "$@" $img
	dd if="$file" of=$img bs=1M seek=$((start * 512)) oflag=seek_bytes conv=notrunc,sparse status=none
	start=$(( (start + sectors + 2047) / 2048 * 2048 ))
}
add 1 KERN   kernel snow.kpart -S 1 -T 5 -P 10
add 2 SYSTEM data   system.raw
add 3 DATA   data   data.raw
add 4 CACHE  data   cache.raw
add 5 LOG    data   log.raw
cgpt boot -p $img >/dev/null
cgpt show $img
