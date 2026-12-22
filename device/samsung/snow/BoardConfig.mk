TARGET_ARCH := arm
TARGET_ARCH_VARIANT := armv7-a-neon
TARGET_CPU_ABI := armeabi-v7a
TARGET_CPU_ABI2 := armeabi
TARGET_CPU_VARIANT := cortex-a15
TARGET_BOARD_PLATFORM := snow
TARGET_BOOTLOADER_BOARD_NAME := snow

# The kernel is built and packed outside the Android tree (see kernel/ notes).
TARGET_NO_KERNEL := true
TARGET_NO_BOOTLOADER := true
TARGET_NO_RECOVERY := true
TARGET_NO_RADIOIMAGE := true

TARGET_USERIMAGES_USE_EXT4 := true
BOARD_SYSTEMIMAGE_PARTITION_SIZE := 1610612736
BOARD_USERDATAIMAGE_PARTITION_SIZE := 2147483648
BOARD_FLASH_BLOCK_SIZE := 4096

USE_OPENGL_RENDERER := true
NUM_FRAMEBUFFER_SURFACE_BUFFERS := 3

# The 3.8 kernel reads SELinux policy up to version 28 (Android's default is 30).
POLICYVERS := 28

# Wi-Fi: Marvell SD8797, plain nl80211 (the kernel names it wlan0)
BOARD_WPA_SUPPLICANT_DRIVER := NL80211
WPA_SUPPLICANT_VERSION := VER_0_8_X

BOARD_HAVE_BLUETOOTH := true

# Video hardware (codec/Android.mk): the Exynos codecs need these kernel headers
TARGET_SPECIFIC_HEADER_PATH := device/samsung/snow/codec/include

