#!/system/bin/sh
# Debugging without adb: keep logs in /data/snowlog on the USB drive.
D=/data/snowlog
mkdir -p $D
chmod 755 $D
exec > $D/trace.txt 2>&1
date
logcat -b all -v threadtime -f $D/logcat.txt &
n=0
while true; do
    dmesg > $D/dmesg.txt
    getprop > $D/getprop.txt
    cat /sys/class/power_supply/*/uevent > $D/power.txt
    ps > $D/ps.txt
    cp /data/tombstones/tombstone_* $D/
    chmod 644 $D/*
    sync
    n=$((n + 1))
    if [ $n -lt 20 ]; then sleep 5; else sleep 60; fi
done
