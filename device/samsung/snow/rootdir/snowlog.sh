#!/system/bin/sh
# Debugging without adb: keep logs in /data/snowlog on the USB drive.
D=/data/snowlog
mkdir -p $D
chmod 755 $D
exec > $D/trace.txt 2>&1
date
# The kernel log, written as it happens and kept across boots, and pushed to the
# drive every other second: a hang leaves nothing else to go by.
[ -f $D/kmsg.txt ] && [ $(stat -c %s $D/kmsg.txt) -gt 4000000 ] && mv $D/kmsg.txt $D/kmsg.old.txt
echo "===== boot $(date)" >> $D/kmsg.txt
cat /dev/kmsg >> $D/kmsg.txt &
# what the kernel said before a crash or a watchdog restart
for f in /sys/fs/pstore/*; do
    [ -f "$f" ] && cp "$f" "$D/crash-$(date +%m%d-%H%M%S)-${f##*/}"
done
while true; do sync; sleep 2; done &
logcat -b main -b system -b crash -v threadtime -f $D/logcat.txt "*:I" &
getevent -lp > $D/input.txt
# pointer and touch only: keystrokes (passwords) are never written
getevent -lt | while read -r l; do case "$l" in *KEY_*|*SCAN*) ;; *) echo "$l" ;; esac; done > $D/events.txt &
n=0
while true; do
    dmesg > $D/dmesg.txt
    getprop > $D/getprop.txt
    cat /sys/class/power_supply/*/uevent > $D/power.txt
    ps > $D/ps.txt
    { date; cd /sys/devices/system/cpu/cpu0/cpufreq && cat scaling_governor scaling_cur_freq scaling_max_freq; cd /
      find /sys/kernel/debug/clk -path '*g3d*' -name clk_rate | while read f; do echo "$f $(cat $f)"; done; } > $D/clocks.txt 2>&1
    tinymix > $D/mixer.txt
    { date; tinymix | grep -E 'Headphone|Speaker'; } >> $D/mixer-history.txt
    ls -l /sys/block > $D/blocks.txt
    cat /proc/mounts > $D/mounts.txt
    { date; dumpsys window displays; dumpsys window windows; dumpsys SurfaceFlinger; dumpsys input; } > $D/windows.txt 2>&1
    cp /data/tombstones/tombstone_* $D/
    cp /data/media/0/Pictures/Screenshots/*.png $D/
    chmod 644 $D/*
    sync
    n=$((n + 1))
    if [ $n -lt 20 ]; then sleep 5; else sleep 60; fi
done
