# Google apps and freeform windows
PRODUCT_PACKAGES += \
    ConfigUpdater \
    PrebuiltGmsCore \
    Phonesky \
    GoogleServicesFramework \
    GoogleLoginService \
    GoogleBackupTransport \
    GoogleFeedback \
    GoogleOneTimeInitializer \
    GooglePartnerSetup \
    GoogleContactsSyncAdapter \
    GoogleCalendarSyncAdapter \

PRODUCT_COPY_FILES += \
    device/samsung/snow/gapps/files/etc/default-permissions/default-permissions.xml:system/etc/default-permissions/default-permissions.xml \
    device/samsung/snow/gapps/files/etc/default-permissions/opengapps-permissions.xml:system/etc/default-permissions/opengapps-permissions.xml \
    device/samsung/snow/gapps/files/etc/permissions/com.google.android.maps.xml:system/etc/permissions/com.google.android.maps.xml \
    device/samsung/snow/gapps/files/etc/permissions/com.google.android.media.effects.xml:system/etc/permissions/com.google.android.media.effects.xml \
    device/samsung/snow/gapps/files/etc/preferred-apps/google.xml:system/etc/preferred-apps/google.xml \
    device/samsung/snow/gapps/files/etc/sysconfig/google.xml:system/etc/sysconfig/google.xml \
    device/samsung/snow/gapps/files/etc/sysconfig/google_build.xml:system/etc/sysconfig/google_build.xml \
    device/samsung/snow/gapps/files/etc/sysconfig/google_exclusives_enable.xml:system/etc/sysconfig/google_exclusives_enable.xml \
    device/samsung/snow/gapps/files/framework/com.google.android.maps.jar:system/framework/com.google.android.maps.jar \
    device/samsung/snow/gapps/files/framework/com.google.android.media.effects.jar:system/framework/com.google.android.media.effects.jar \
    device/samsung/snow/gapps/lib/Phonesky/libbrotli.so:system/priv-app/Phonesky/lib/arm/libbrotli.so \
    device/samsung/snow/gapps/lib/Phonesky/libconscrypt_jni.so:system/priv-app/Phonesky/lib/arm/libconscrypt_jni.so \
    device/samsung/snow/gapps/lib/Phonesky/libcronet.98.0.4758.34.so:system/priv-app/Phonesky/lib/arm/libcronet.98.0.4758.34.so \
    device/samsung/snow/gapps/lib/Phonesky/libempty_armeabi-v7a.so:system/priv-app/Phonesky/lib/arm/libempty_armeabi-v7a.so \
    device/samsung/snow/gapps/lib/Phonesky/libgame_sdk_device_info_jni.so:system/priv-app/Phonesky/lib/arm/libgame_sdk_device_info_jni.so \
    device/samsung/snow/gapps/lib/Phonesky/libmappedcountercacheversionjni.so:system/priv-app/Phonesky/lib/arm/libmappedcountercacheversionjni.so \
    device/samsung/snow/gapps/lib/Phonesky/libnnapi_device_enumeration_minimal.so:system/priv-app/Phonesky/lib/arm/libnnapi_device_enumeration_minimal.so \
    device/samsung/snow/gapps/lib/Phonesky/libphonesky_data_loader.so:system/priv-app/Phonesky/lib/arm/libphonesky_data_loader.so \
    device/samsung/snow/gapps/lib/Phonesky/libtensorflowlite_jni.so:system/priv-app/Phonesky/lib/arm/libtensorflowlite_jni.so \
    device/samsung/snow/gapps/lib/PrebuiltGmsCore/libAppDataSearch.so:system/priv-app/PrebuiltGmsCore/lib/arm/libAppDataSearch.so \
    device/samsung/snow/gapps/lib/PrebuiltGmsCore/libWhisper.so:system/priv-app/PrebuiltGmsCore/lib/arm/libWhisper.so \
    device/samsung/snow/gapps/lib/PrebuiltGmsCore/libbrotli_native.so:system/priv-app/PrebuiltGmsCore/lib/arm/libbrotli_native.so \
    device/samsung/snow/gapps/lib/PrebuiltGmsCore/libconscrypt_gmscore_jni.so:system/priv-app/PrebuiltGmsCore/lib/arm/libconscrypt_gmscore_jni.so \
    device/samsung/snow/gapps/lib/PrebuiltGmsCore/libgcastv2_base.so:system/priv-app/PrebuiltGmsCore/lib/arm/libgcastv2_base.so \
    device/samsung/snow/gapps/lib/PrebuiltGmsCore/libgcastv2_support.so:system/priv-app/PrebuiltGmsCore/lib/arm/libgcastv2_support.so \
    device/samsung/snow/gapps/lib/PrebuiltGmsCore/libgeller_jni_lite_lib.so:system/priv-app/PrebuiltGmsCore/lib/arm/libgeller_jni_lite_lib.so \
    device/samsung/snow/gapps/lib/PrebuiltGmsCore/libgmscore.so:system/priv-app/PrebuiltGmsCore/lib/arm/libgmscore.so \
    device/samsung/snow/gapps/lib/PrebuiltGmsCore/libgoogle-ocrclient-v3.so:system/priv-app/PrebuiltGmsCore/lib/arm/libgoogle-ocrclient-v3.so \
    device/samsung/snow/gapps/lib/PrebuiltGmsCore/libinertial-anchor-jni.so:system/priv-app/PrebuiltGmsCore/lib/arm/libinertial-anchor-jni.so \
    device/samsung/snow/gapps/lib/PrebuiltGmsCore/libjgcastservice.so:system/priv-app/PrebuiltGmsCore/lib/arm/libjgcastservice.so \
    device/samsung/snow/gapps/lib/PrebuiltGmsCore/libjingle_peerconnection_so.so:system/priv-app/PrebuiltGmsCore/lib/arm/libjingle_peerconnection_so.so \
    device/samsung/snow/gapps/lib/PrebuiltGmsCore/libleveldbjni.so:system/priv-app/PrebuiltGmsCore/lib/arm/libleveldbjni.so \
    device/samsung/snow/gapps/lib/PrebuiltGmsCore/libmatching.so:system/priv-app/PrebuiltGmsCore/lib/arm/libmatching.so \
    device/samsung/snow/gapps/lib/PrebuiltGmsCore/libsemanticlocation_inference_jni.so:system/priv-app/PrebuiltGmsCore/lib/arm/libsemanticlocation_inference_jni.so \
    device/samsung/snow/gapps/lib/PrebuiltGmsCore/libsslwrapper_jni.so:system/priv-app/PrebuiltGmsCore/lib/arm/libsslwrapper_jni.so \
    device/samsung/snow/gapps/lib/PrebuiltGmsCore/libtensorflowlite_jni.so:system/priv-app/PrebuiltGmsCore/lib/arm/libtensorflowlite_jni.so \
    device/samsung/snow/gapps/lib/PrebuiltGmsCore/libvcdiffjni.so:system/priv-app/PrebuiltGmsCore/lib/arm/libvcdiffjni.so \
    device/samsung/snow/gapps/lib/PrebuiltGmsCore/libwearable-selector.so:system/priv-app/PrebuiltGmsCore/lib/arm/libwearable-selector.so \
    frameworks/native/data/etc/android.software.freeform_window_management.xml:system/etc/permissions/android.software.freeform_window_management.xml

PRODUCT_PROPERTY_OVERRIDES += \
    ro.com.google.clientidbase=android-google
