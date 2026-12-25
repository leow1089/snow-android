# Android 7.1 for the Samsung Chromebook XE303C12

A ready-made USB image. It starts the Chromebook from the USB drive, and it can
install itself onto the Chromebook's own storage. It has no Google apps.

**Made by AI.** This was made by Claude, an AI from Anthropic, working with the
owner of the Chromebook, who tested the versions on a real machine. If you are
not comfortable running software made this way, please don't install it.

**Not tested yet:** this exact image has been built and checked, but it has not
been started on a Chromebook yet.

## Before you start

- The Chromebook must be in developer mode.
- Installing it onto the Chromebook **replaces ChromeOS**. Make a ChromeOS
  recovery USB first.
- It is a hobby build, not an official release. Use it at your own risk.
- Settings > Reset does not erase it. To wipe it, use "Install to Chromebook"
  > "Install (erase)" from the USB drive, or put ChromeOS back with a recovery
  USB.

## Put it on a USB drive

You need a USB drive of 4.2 GB or more. Everything on it will be erased.

- **Windows or Mac:** open the `.xz` file in balenaEtcher and write it to the
  drive.
- **Linux:** replace `/dev/sdX` with your USB drive (check with `lsblk`):

      xz -dc snow-android-7.1-nogapps-20261225.img.xz | sudo dd of=/dev/sdX bs=4M conv=fsync status=progress

To check the download is not damaged: `sha256sum -c SHA256SUMS`.

## Start it

1. Plug the drive into the black USB 2 port of the Chromebook.
2. Turn it on. When the "OS verification is OFF" screen appears, press
   **Ctrl+U**.
3. To install it onto the Chromebook, open the **Install to Chromebook** app.

## What works

Screen, keyboard and trackpad (with palm rejection), Wi-Fi, Bluetooth, sound
(speakers, headphone jack, external microphone), HDMI with sound, video
playback and recording, a USB webcam, sleep and wake, charging, and windows
you can move and resize.

The files used to make it are at https://github.com/leow1089/snow-android
