# Android 7.1 (LineageOS 14.1) for the Samsung Chromebook XE303C12 "snow"

A ready-to-write USB image. It boots the Chromebook from USB and can install
itself to the internal storage. No Google apps are included.

**Test status:** this exact image was built and its files and partitions were
checked, but the version without Google apps has not been started on a
Chromebook yet (the same code with Google apps has).

## Before you start

- The Chromebook must be in developer mode.
- Installing to the internal storage **replaces ChromeOS**. Keep a ChromeOS
  recovery USB if you may want it back.
- The image is a userdebug build signed with public test keys, with SELinux
  permissive. It is a hobby build, not an official LineageOS release.
- Settings > Reset (factory data reset) does **not** work: there is no
  recovery system. To erase the device use Install to Chromebook > Install
  (erase) from a USB boot, or restore ChromeOS with a recovery USB.

## Write it to a USB drive (4.2 GB or bigger; everything on it is erased)

Linux, replacing `/dev/sdX` with the whole USB drive (check with `lsblk`):

    xz -dc snow-android-7.1-nogapps-20261225.img.xz | sudo dd of=/dev/sdX bs=4M conv=fsync status=progress

Windows or Mac: balenaEtcher can write the `.xz` file directly.

Check the download first: `sha256sum -c SHA256SUMS`.

## Boot it

Put the drive in the USB 2 (black) port. At the "OS verification is OFF"
screen press Ctrl+U. To install to the internal storage, open **Install to
Chromebook** in the app list and follow it.

## What works

Display, keyboard and trackpad (with palm rejection and an optional
"trackpad as touch" switch in Settings > Languages & input), Wi-Fi, Bluetooth,
audio (speakers, headphone jack, external mic), HDMI with resolution and
picture-size settings, hardware video decode and encode, USB webcam, sleep and
wake, charging, freeform windows, compressed swap.

## Source

https://github.com/leow1089/snow-android (device tree, scripts and patches).
