#!/system/bin/sh
# Put the Android running from the USB drive onto the internal storage.
# Run as root (the Installer app does this for you):
#   snow-install                ERASES the internal storage, asks first
#   snow-install --update       new kernel and system only, keeps apps and files
#   snow-install --check        looks, and writes nothing

USB=/dev/block/platform/12110000.usb/by-name
KPART=/system/etc/snow/emmc.kpart
DISK=/dev/block/mmcblk0
CHROMEOS_KERNEL=FE3A2A5D-4F32-41A7-B725-ACCC3285A309
LINUX_DATA=0FC63DAF-8483-4772-8E79-3D69D8477DE4

die() { echo "STOP: $*"; exit 1; }
sectors_of() { cat /sys/class/block/$(basename $(readlink -f $1))/size; }

[ "$(id -u)" = 0 ] || die "not root: run 'adb root' first"
grep -q "^$USB/SYSTEM /system " /proc/mounts || die "this Android was not started from the USB drive"
[ -b $DISK ] || die "no internal storage found"
case "$(readlink -f /sys/class/block/mmcblk0)" in
    */12200000.dwmmc0/*) ;;
    *) die "mmcblk0 is not the internal storage" ;;
esac
[ "$(cat /sys/class/block/mmcblk0/device/type)" = MMC ] || die "mmcblk0 is a card, not the internal storage"
grep -q -e "^$DISK" -e platform/12200000.dwmmc0 /proc/mounts && die "something on the internal storage is in use"
[ -f $KPART ] || die "missing $KPART"

disk=$(sectors_of $DISK)
system=$(sectors_of $USB/SYSTEM)
kpart=$(stat -c %s $KPART)
[ $system -gt 0 ] || die "cannot size the system partition"
[ $kpart -le 16777216 ] || die "kernel too large"
[ $disk -gt $((system + 8000000)) ] || die "internal storage too small"

capacity=0; plugged=0
for f in /sys/class/power_supply/*/capacity; do [ -f $f ] && capacity=$(cat $f); done
for f in /sys/class/power_supply/*ac*/online; do [ -f $f ] && plugged=$(cat $f); done
[ $plugged = 1 -o $capacity -ge 50 ] || die "plug in the charger (battery $capacity%)"

# our own layout from an earlier install, which --update needs
installed=0
name_of() { grep "^PARTNAME=" /sys/class/block/mmcblk0p$1/uevent 2>/dev/null | cut -d= -f2; }
if [ "$(name_of 1)" = KERN ] && [ "$(name_of 2)" = SYSTEM ] && [ "$(name_of 3)" = DATA ] &&
        [ "$(cat /sys/class/block/mmcblk0p2/size)" = "$system" ]; then
    installed=1
fi

echo "Internal storage: $((disk / 2048)) MB. System: $((system / 2048)) MB. Battery $capacity%, charger $plugged."
mode=erase
case "$1" in
    "") ;;
    --yes-erase) ;;
    --update) mode=update ;;
    --check)
        if [ $installed = 1 ]; then echo "Android is installed: it can be updated."; else echo "Android is not installed yet."; fi
        echo "CHECK OK. Nothing was written."; exit 0 ;;
    *) die "unknown option $1" ;;
esac
[ $mode = update -a $installed = 0 ] && die "nothing to update: install first"

if [ $mode = erase -a "$1" != --yes-erase ]; then
    echo
    echo "This ERASES the internal storage: ChromeOS and every file on it."
    echo -n "Type ERASE to continue: "
    read answer
    [ "$answer" = ERASE ] || die "nothing written"
fi

set -e
trap 'echo "STOP: did not finish. The USB drive is unchanged; start from it and run this again."' EXIT
if [ $mode = erase ]; then
echo "Partitioning..."
# Android's sgdisk only understands the long options
sgdisk --zap-all $DISK >/dev/null
sgdisk --set-alignment=2048 \
    --new=1:8192:+16M      --typecode=1:$CHROMEOS_KERNEL --change-name=1:KERN \
    --new=2:0:+$system     --typecode=2:$LINUX_DATA      --change-name=2:SYSTEM \
    --new=3:0:0            --typecode=3:$LINUX_DATA      --change-name=3:DATA \
    $DISK >/dev/null
# how the firmware picks a kernel: priority 10 (bits 49, 51), 5 tries (52, 54), successful (56)
sgdisk --attributes=1:set:49 --attributes=1:set:51 --attributes=1:set:52 \
    --attributes=1:set:54 --attributes=1:set:56 $DISK >/dev/null
sync
blockdev --rereadpt $DISK || true
sleep 3
[ "$(cat /sys/class/block/mmcblk0p2/size)" = "$system" ] || die "partitions did not show up; restart and run again"
[ -b ${DISK}p3 ] || die "partitions did not show up; restart and run again"
fi

echo "Copying the kernel..."
dd if=$KPART of=${DISK}p1 bs=1048576 2>/dev/null
echo "Copying the system (a few minutes)..."
dd if=$USB/SYSTEM of=${DISK}p2 bs=4194304 2>/dev/null
if [ $mode = erase ]; then
    echo "Making an empty data partition..."
    make_ext4fs -L DATA ${DISK}p3 >/dev/null
fi
sync

echo "Checking the copies..."
echo 3 > /proc/sys/vm/drop_caches
written=$(dd if=${DISK}p1 bs=512 count=$((kpart / 512)) 2>/dev/null | sha1sum | cut -d' ' -f1)
[ "$written" = "$(sha1sum < $KPART | cut -d' ' -f1)" ] || die "kernel copy differs"
cmp $USB/SYSTEM ${DISK}p2 || die "system copy differs"
trap - EXIT
echo
echo "DONE. Shut down, unplug the USB drive, start, and press Ctrl+D at the warning screen."
