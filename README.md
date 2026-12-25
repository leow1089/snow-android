# Android 7.1 (LineageOS 14.1) on the Samsung Chromebook XE303C12 ("snow")

Notes and patches from getting LineageOS 14.1 running on the 2012 Samsung
Chromebook (Exynos 5250, Mali-T604, 2 GB RAM, 16 GB eMMC). It boots from a USB
drive and can install itself to the internal storage.

This is a hobby build made on one machine. It is not an official LineageOS
release, and nothing here has been tested on other units.

## What works (tested on the author's Chromebook)

Display, trackpad and keyboard, Wi-Fi, Bluetooth, audio (speakers, headphone
jack, external mic), HDMI (with resolution and picture size settings, and
sound), hardware video decoding and encoding, camera (USB webcam), sleep and
wake, battery and charging, install to the internal eMMC (with an app that can
update it while keeping data), freeform windows, trackpad palm rejection and
"trackpad as touch" switches in Settings, compressed swap (zram).

The most recent changes (zram, palm rejection, trackpad as touch, the
Android 8 `RenderProcessGoneDetail` stub, removal of the debug logger by default)
were built but the very last build had not been fully re-tested when this was
written.

## Ready-made image

A prebuilt USB image without Google apps is offered as a release download (see
the Releases page, when there is one). Notes for it are in `RELEASE_NOTES.md`.

## What is not here

- Google apps (Open GApps) and the third-party launchers: not ours to
  redistribute. Without them the build is a plain Lineage-style build with no
  Google apps. `device/samsung/snow/gapps/` has only the makefiles; if you put
  the Open GApps files next to them (names in `gapps/Android.mk`) they are
  included, unless a file called `gapps/DISABLE` exists.
- Built images and firmware blobs.
- The LineageOS 14.1 sources themselves. Use `repo` as usual and apply the patches.

## Layout

- `patches/lineage-14.1/<project>/`: one commit each for frameworks/base,
  frameworks/native, hardware/samsung_slsi/exynos5, packages/apps/Settings and
  system/sepolicy. Apply with `git am` in the matching source directory.
- `patches/kernel/`: the kernel changes on top of the ChromiumOS 3.8 kernel at
  commit `439074a4` (chromiumos/third_party/kernel, 3.8 branch).
  Includes the Mali r5p0 driver from ChromiumOS release-R44-7077.B
  and an Android config fragment for snow. `kernel.config` in the device tree
  is the full config that was used (build paths in it are examples).
- `device/samsung/snow/`: the device tree (copy to `device/samsung/snow`).
- `androidboot/`: scripts that pack the kernel with a ramdisk, sign it for
  ChromeOS's verified boot (vbutil_kernel with the dev keys), and write a USB
  drive. Read them before running: they write to disks.

## Warnings

- **No factory reset from Settings.** There is no recovery system, and /cache
  is kept in RAM, so Settings > Reset cannot wipe the device. To erase it, use
  Install to Chromebook > Install (erase) from a USB boot, or restore ChromeOS
  with a recovery USB.
- The scripts write to whole disks. Check the device name every time.
- Installing to the internal storage replaces ChromeOS. Keep a ChromeOS
  recovery USB.
- It needs developer mode on the Chromebook, and the author also changed the
  firmware boot flags.
- Everything is provided as is, with no warranty. The patches keep the licences
  of the projects they modify (Apache 2.0 for Android, GPL 2 for the kernel).
