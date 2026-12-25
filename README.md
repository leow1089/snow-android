# Android on the Samsung Chromebook XE303C12 ("snow")

This lets the 2012 Samsung Chromebook (the ARM one, model XE303C12) run
Android 7.1 instead of ChromeOS. It starts from a USB drive, and it can also
install itself onto the Chromebook's own storage.

## Made by AI

This project was made by Claude, an AI from Anthropic, working with the owner
of the Chromebook, who tested every version on a real machine. The code, the
fixes and the notes were written by the AI.

If you are not comfortable running software made this way, please don't
install it.

## What works

- Screen, keyboard and trackpad (with palm rejection)
- Wi-Fi and Bluetooth
- Sound: speakers, headphone jack and an external microphone
- HDMI output, with sound, and settings for its size and resolution
- Video playback and recording, and a USB webcam
- Sleep and wake, battery and charging
- Windows you can move and resize

## Please read before installing

- **It replaces ChromeOS** if you install it onto the Chromebook. Make a
  ChromeOS recovery USB first, in case you want to go back.
- The Chromebook has to be in developer mode.
- This is a hobby build, not an official release, and nobody is promising it
  is safe or reliable. Use it at your own risk.
- It has no Google apps (no Play Store).
- **Settings > Reset does not erase it.** To wipe it, start from the USB drive
  and use "Install to Chromebook" > "Install (erase)", or put ChromeOS back
  with a recovery USB.

## How to get it

The ready-made, working Android image is on this repository's **Releases**
page (right-hand side of the repository's front page). Download it, write it
to a USB drive, and start the Chromebook from that drive. The steps are in
`RELEASE_NOTES.md`.

## For developers

You don't need this part to use the image. The files in this repository are
the source changes, for people who want to build their own copy; the image
itself is on the Releases page.

- `patches/lineage-14.1/`: changes to LineageOS 14.1, one folder per project.
  Apply them with `git am` in the matching source folder.
- `patches/kernel/`: changes to the ChromiumOS 3.8 kernel (starting from commit
  `439074a4`), including the Mali GPU driver from ChromiumOS release R44.
- `device/samsung/snow/`: the device files, to be copied into a LineageOS
  14.1 source tree. `kernel.config` is the kernel settings that were used.
- `androidboot/`: scripts that pack the kernel and write the USB image. Read
  them before running them, because they write to whole disks.
- Google apps are not included. If you put the Open GApps files next to
  `device/samsung/snow/gapps/Android.mk`, they are added to the build, unless
  a file called `DISABLE` is in that folder.

The changes keep the licences of the projects they modify: Apache 2.0 for
Android and GPL 2 for the kernel. Everything is provided as it is, without
any warranty.
