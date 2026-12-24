LOCAL_PATH := device/samsung/snow

PRODUCT_COPY_FILES += \
    $(LOCAL_PATH)/rootdir/init.snow.rc:root/init.snow.rc \
    $(LOCAL_PATH)/rootdir/fstab.snow:root/fstab.snow \
    $(LOCAL_PATH)/rootdir/ueventd.snow.rc:root/ueventd.snow.rc \
    $(LOCAL_PATH)/rootdir/snowlog.sh:root/snowlog.sh \
    frameworks/native/data/etc/tablet_core_hardware.xml:system/etc/permissions/tablet_core_hardware.xml \
    vendor/samsung/manta/proprietary/vendor/lib/egl/libGLES_mali.so:system/vendor/lib/egl/libGLES_mali.so

# libstlport: the Mali blob needs it
PRODUCT_PACKAGES += \
    gralloc.snow \
    libstlport \
    audio.primary.default

PRODUCT_PROPERTY_OVERRIDES += \
    ro.opengles.version=196609 \
    ro.sf.lcd_density=160 \
    ro.zygote.disable_gl_preload=true

PRODUCT_CHARACTERISTICS := tablet
PRODUCT_AAPT_CONFIG := large
PRODUCT_AAPT_PREF_CONFIG := mdpi

$(call inherit-product, frameworks/native/build/tablet-7in-hdpi-1024-dalvik-heap.mk)

PRODUCT_COPY_FILES += \
    $(LOCAL_PATH)/wifi/wpa_supplicant_overlay.conf:system/etc/wifi/wpa_supplicant_overlay.conf \
    frameworks/native/data/etc/android.hardware.wifi.xml:system/etc/permissions/android.hardware.wifi.xml

PRODUCT_PACKAGES += \
    libwpa_client \
    wpa_supplicant \

PRODUCT_PROPERTY_OVERRIDES += \
    wifi.interface=wlan0

DEVICE_PACKAGE_OVERLAYS += $(LOCAL_PATH)/overlay

PRODUCT_COPY_FILES += \
    $(LOCAL_PATH)/audio/audio_policy.conf:system/etc/audio_policy.conf \
    $(LOCAL_PATH)/keylayout/cros-ec-i2c.kl:system/usr/keylayout/cros-ec-i2c.kl \
    frameworks/native/data/etc/android.hardware.usb.host.xml:system/etc/permissions/android.hardware.usb.host.xml

PRODUCT_PACKAGES += \
    audio.primary.snow \
    lights.snow \
    tinymix

PRODUCT_PROPERTY_OVERRIDES += \
    ro.radio.noril=yes

PRODUCT_PACKAGES += \
    kdgraphics

PRODUCT_COPY_FILES += \
    $(LOCAL_PATH)/wifi/wpa_supplicant.conf:system/etc/wifi/wpa_supplicant.conf

PRODUCT_COPY_FILES += \
    $(LOCAL_PATH)/media/media_codecs.xml:system/etc/media_codecs.xml \
    frameworks/av/media/libstagefright/data/media_codecs_google_audio.xml:system/etc/media_codecs_google_audio.xml \
    frameworks/av/media/libstagefright/data/media_codecs_google_video.xml:system/etc/media_codecs_google_video.xml

PRODUCT_PACKAGES += \
    Recorder

PRODUCT_PACKAGES += \
    libbt-vendor \
    audio.a2dp.default

PRODUCT_COPY_FILES +=

# Hardware video decoder and encoder
PRODUCT_PACKAGES += \
    libstagefrighthw \
    libExynosOMX_Core \
    libExynosOMX_Resourcemanager \
    libOMX.Exynos.AVC.Decoder \
    libOMX.Exynos.MPEG4.Decoder \
    libOMX.Exynos.VP8.Decoder \
    libOMX.Exynos.AVC.Encoder \
    libOMX.Exynos.MPEG4.Encoder

# Boot picture (splash/make_splash.py draws both)
PRODUCT_COPY_FILES += \
    $(LOCAL_PATH)/splash/splash.raw:root/splash.raw

# built-in USB webcam
PRODUCT_PACKAGES += \
    camera.snow

PRODUCT_COPY_FILES += \
    $(LOCAL_PATH)/camera/media_profiles.xml:system/etc/media_profiles.xml \
    frameworks/native/data/etc/android.hardware.camera.xml:system/etc/permissions/android.hardware.camera.xml

# Install to internal storage (the Installer app, or snow-install as root).
# install/emmc.kpart comes from androidboot/make-emmc-kernel.sh.
PRODUCT_COPY_FILES += \
    $(LOCAL_PATH)/install/snow-install.sh:system/bin/snow-install \
    $(LOCAL_PATH)/install/emmc.kpart:system/etc/snow/emmc.kpart

# root for the Terminal app, to run snow-install there
PRODUCT_PACKAGES += su

# Windows that can be moved and resized (Smart Dock and Taskbar use this).
PRODUCT_COPY_FILES += \
    frameworks/native/data/etc/android.software.freeform_window_management.xml:system/etc/permissions/android.software.freeform_window_management.xml

PRODUCT_PACKAGES += \
    SnowInstaller \
    snow-installd

# Google apps: only if the files were put in gapps/ (see the README) and
# gapps/DISABLE does not exist. Without them this is a build with no Google apps.
ifneq ($(wildcard device/samsung/snow/gapps/Phonesky.apk),)
ifeq ($(wildcard device/samsung/snow/gapps/DISABLE),)
$(call inherit-product, device/samsung/snow/gapps/gapps.mk)
endif
endif
