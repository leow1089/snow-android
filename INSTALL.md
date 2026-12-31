# How to install Android on the Samsung Chromebook XE303C12

This guide takes you from the downloaded file to Android running on your
Chromebook. Read the whole thing once before you start. Allow about an hour.

This was made by an AI (Claude) with the owner of the Chromebook. If you are not
comfortable with that, please don't go ahead. Everything here is at your own
risk.

## What you need

- The Samsung Chromebook **XE303C12** (the 2012 ARM one). It will not work on
  any other model.
- The charger, plugged in the whole time.
- A **USB drive of 4.2 GB or more** for the Android image. Everything on it
  will be erased.
- A second USB drive or an SD card of **8 GB or more**, only if you want to be
  able to put ChromeOS back later (step 1).
- Another computer (Windows, Mac or Linux) to write the image.
- The download: `snow-android-7.1-nogapps-20261225.img.xz` from the Releases
  page, and `SHA256SUMS` if you want to check it.

## Two ways to use it

- **Just try it:** run Android from the USB drive. Nothing on the Chromebook
  is changed. It is slower, because it runs from the USB drive. Do steps 1 to 5 and stop.
- **Install it on the Chromebook:** Android goes on the Chromebook's own
  storage and **ChromeOS is erased**. Do all the steps.

## Step 1. Make a way back to ChromeOS (do this first)

Installing onto the Chromebook erases ChromeOS. To get it back you need a
ChromeOS recovery drive. On another computer, open the **Chromebook Recovery
Utility** (a Chrome browser extension from Google), pick the Samsung
Chromebook XE303C12 (the model is "SNOW"), and let it write the 8 GB drive.
Check that the tool still offers this model before you go on. If it doesn't, think twice about
installing onto the Chromebook.

## Step 2. Turn on developer mode on the Chromebook

This is needed to start anything that isn't ChromeOS. **It erases everything stored on
the Chromebook**, so copy off your files first.

1. Turn the Chromebook off.
2. Hold **Esc** and **Refresh** (the third key in the top row), and press
   **Power**. A screen says ChromeOS is missing or damaged. That is normal.
3. Press **Ctrl+D**, then **Enter** to confirm.
4. Wait. It starts up and shows "OS verification is OFF". Don't touch it. It
   takes several minutes the first time and then restarts.
5. Set ChromeOS up quickly (you can skip signing in), because you only need it
   for step 3.

From now on, every start shows the "OS verification is OFF" screen. That is
expected.

## Step 3. Allow starting from USB (only if needed)

Some Chromebooks beep and ignore the USB drive until this is switched on. You can
do this now or come back to it if step 6 doesn't work.

1. In ChromeOS press **Ctrl+Alt+T** to open a terminal, type `shell` and press Enter.
2. Type this and press Enter:

       sudo crossystem dev_boot_usb=1

3. If the Chromebook later refuses to start the image, also try:

       sudo crossystem dev_boot_signed_only=0

I could not check this on a Chromebook with its original settings, so these two lines
are the usual fix on this model rather than something I tested here.

## Step 4. Write the image to the USB drive

On the other computer. Plug in the USB drive (the one that will be erased) first.

**Windows or Mac:**

1. Install and open **balenaEtcher**.
2. Click **Flash from file** and choose the `.xz` file. Don't unpack it.
3. Click **Select target** and choose your USB drive. Check twice that it is the right one.
4. Click **Flash!** and wait until it says it has finished.

**Linux:** find the drive name with `lsblk` (look for the one that matches the
drive's size). Then, with `sdX` replaced by that name (it must be the whole
drive, like `sdb`, not `sdb1`):

    xz -dc snow-android-7.1-nogapps-20261225.img.xz | sudo dd of=/dev/sdX bs=4M conv=fsync status=progress

Writing to the wrong drive erases it for good. Be sure.

## Step 5. Start Android from the USB drive

1. Turn the Chromebook off.
2. Plug the USB drive into the **black USB 2 port**. Not the blue USB 3 port, which does
   not start Android.
3. Turn it on. When the "OS verification is OFF" screen shows, press **Ctrl+U**.
4. You see the boot picture, then Android. The first start is slow, so give it a few minutes.
5. Follow the on-screen set-up. You can skip signing in. Connect to Wi-Fi.

If it goes back to ChromeOS or beeps, see "If something goes wrong" below.

If you only wanted to try it, you can stop here. To go back to ChromeOS, turn off,
unplug the drive and turn it on again (and press Ctrl+D at the OS verification
screen, or wait).

## Step 6. Install it on the Chromebook (optional, erases ChromeOS)

Keep the charger plugged in and do not switch anything off while this runs.

1. In Android, open the app list and open **Install to Chromebook**.
2. Press **Install (erase)**. Read what it says and confirm. It erases
   everything on the Chromebook's own storage, including ChromeOS.
3. Wait. It takes some minutes. The app tells you when it has finished. If it shows
   an error, stop and write down the message. Don't switch the Chromebook
   off until the app says it is safe.
4. Switch the Chromebook off, **unplug the USB drive**, and turn it on.
5. At the "OS verification is OFF" screen, wait about 30 seconds, or press
   **Ctrl+D**. Android starts from the Chromebook's own storage.

Done. Later versions can be put on with the **Update** button in the same app
(start from a USB drive with the newer image, then choose Update). It keeps
your apps and files.

## Going back to ChromeOS

1. Turn the Chromebook off and plug in the recovery drive from step 1.
2. Hold **Esc** and **Refresh** and press **Power**.
3. Follow the instructions on the screen. It puts ChromeOS back and erases Android.

## If something goes wrong

- **Black screen or a loop after Ctrl+U:** wait five minutes first. Then try again with
  the drive in the black USB 2 port, and try step 3.
- **It beeps and starts ChromeOS:** do step 3 and try again. Make sure you pressed
  Ctrl+U at the "OS verification is OFF" screen, not Ctrl+D.
- **The installer says something is wrong with the drive:** start Android from the USB
  drive again (step 5) and run the install again. Don't switch off during it.
- **Settings > Reset does nothing:** it can't erase this Android. See the
  README for how to wipe it.
- **Nothing works at all:** use the recovery drive to go back to ChromeOS.

For problems that aren't covered here, open an issue on the GitHub page and say
what you did and what you saw.
