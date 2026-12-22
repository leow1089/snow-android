#!/bin/bash
# The kernel for internal storage: same as the USB one, but its fstab names the
# eMMC. Run after a build; then build again so /system carries the new file.
set -euo pipefail
cd "$HOME/android-snow/androidboot"
P=../lineage-14.1/out/target/product/snow
O=$HOME/android-snow/kernel/out-snow-android
T=$HOME/android-snow/lineage-14.1/prebuilts/gcc/linux-x86/arm/arm-linux-androideabi-4.9/bin
K=/usr/share/vboot/devkeys
build() {
	rm -f $O/usr/initramfs_data.cpio*
	(cd ../kernel/chromeos-3.8-snow-android && make O=$O ARCH=arm CROSS_COMPILE="ccache $T/arm-linux-androidkernel-" \
		HOSTCC="gcc -fcommon" -j8 zImage > ~/android-snow/logs/kernel-emmc.log 2>&1)
}
gunzip -c $P/ramdisk.img > ramdisk-usb.cpio
python3 -I - <<'PY'
data = open('ramdisk-usb.cpio', 'rb').read()
out, pos, changed = b'', 0, 0
pad = lambda b: b + b'\0' * (-len(b) % 4)
while True:
    head = data[pos:pos + 110]
    assert head[:6] == b'070701'
    size, namelen = int(head[54:62], 16), int(head[94:102], 16)
    name = data[pos + 110:pos + 110 + namelen - 1]
    body_at = pos + ((110 + namelen + 3) & ~3)
    body = data[body_at:body_at + size]
    pos = body_at + ((size + 3) & ~3)
    if name == b'fstab.snow':
        old = b'platform/12110000.usb/by-name'
        assert body.count(old) == 2
        body = body.replace(old, b'platform/12200000.dwmmc0/by-name')
        head = head[:54] + b'%08X' % len(body) + head[62:]
        changed += 1
    out += head + pad(data[pos - ((size + 3) & ~3) - ((110 + namelen + 3) & ~3):][:110 + namelen])[110:] + pad(body)
    if name == b'TRAILER!!!':
        break
assert changed == 1
open('ramdisk.cpio', 'wb').write(out + b'\0' * (-len(out) % 512))
PY
cpio -t < ramdisk.cpio >/dev/null 2>&1
build
cp $O/arch/arm/boot/zImage . && mkimage -f snow.its snow.fit >/dev/null
mkdir -p ../lineage-14.1/device/samsung/snow/install
vbutil_kernel --pack emmc.kpart --keyblock $K/kernel.keyblock --signprivate $K/kernel_data_key.vbprivk \
	--version 1 --vmlinuz snow.fit --bootloader bootloader --config cmdline --arch arm
vbutil_kernel --verify emmc.kpart >/dev/null
cp emmc.kpart ../lineage-14.1/device/samsung/snow/install/emmc.kpart
# leave the tree as the USB build had it
cp ramdisk-usb.cpio ramdisk.cpio
build
cp $O/arch/arm/boot/zImage . && mkimage -f snow.its snow.fit >/dev/null
echo "emmc.kpart written"
