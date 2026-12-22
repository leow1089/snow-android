# First Android 7.1 boot on the Chromebook (XE303C12)

This image has never been booted. A first try that stops partway is likely (guess).
It runs from the USB drive and is not set up to write to the eMMC.

## On the Ubuntu machine

1. Plug in the USB 3 drive. **The whole drive gets erased.**
2. Find its name. `/dev/sdb` is Ubuntu, so it is usually `/dev/sda` or `/dev/sdc`.
   Check SIZE and MODEL.

```bash
lsblk -o NAME,TRAN,SIZE,MODEL,MOUNTPOINT
```

3. Unmount anything from that drive (SNOWLOG from last time), then write it.
   Replace `sdX`, and type ERASE when asked. It writes about 4 GB.

```bash
sudo bash ~/android-snow/androidboot/flash-usb.sh /dev/sdX
```

## On the Chromebook

4. Shut it down. Plug the drive into the USB 2.0 port, the same one as last time.
5. Power on and press **Ctrl+U** at the white screen.
6. Wait **10 minutes**, even if the screen stays black. The first start is slow.
7. Take a photo of whatever is on the screen, then hold power to turn it off.

## Send back

8. Put the drive in the Ubuntu machine, open SNOWLOG, then run:

```bash
cd /media/$USER/SNOWLOG; ls -l; grep -iE 'mali|gralloc|surfaceflinger|FATAL|boot_completed' logcat.txt | tail -n 120
```

```bash
grep -iE 'init:|mali|drm|panic|EXT4' /media/$USER/SNOWLOG/dmesg.txt | tail -n 60
```

Paste both outputs with the photo. If SNOWLOG has no files, say so and send the photo.
Logs can include serial numbers or MAC addresses.
