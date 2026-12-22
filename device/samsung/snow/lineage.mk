TARGET_SCREEN_HEIGHT := 768
TARGET_SCREEN_WIDTH := 1366
$(call inherit-product, vendor/cm/config/common_mini_tablet_wifionly.mk)
$(call inherit-product, $(SRC_TARGET_DIR)/product/aosp_base.mk)
$(call inherit-product, device/samsung/snow/device.mk)

PRODUCT_NAME := lineage_snow
PRODUCT_DEVICE := snow
PRODUCT_BRAND := Samsung
PRODUCT_MODEL := Chromebook XE303C12
PRODUCT_MANUFACTURER := samsung
