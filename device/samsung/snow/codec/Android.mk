# Samsung's OpenMAX codecs for the Exynos 5 video hardware (MFC). Their
# makefiles expect the exynos5 platform and its build switches.
ifeq ($(TARGET_DEVICE),snow)

# saved and put back: other makefiles react to these too
snow_TARGET_BOARD_PLATFORM := $(TARGET_BOARD_PLATFORM)
snow_BOARD_USE_V4L2 := $(BOARD_USE_V4L2)
snow_BOARD_USE_V4L2_ION := $(BOARD_USE_V4L2_ION)
snow_BOARD_USE_SAMSUNG_COLORFORMAT := $(BOARD_USE_SAMSUNG_COLORFORMAT)
snow_BOARD_FIX_NATIVE_COLOR_FORMAT := $(BOARD_FIX_NATIVE_COLOR_FORMAT)
snow_BOARD_NONBLOCK_MODE_PROCESS := $(BOARD_NONBLOCK_MODE_PROCESS)
snow_BOARD_USE_STOREMETADATA := $(BOARD_USE_STOREMETADATA)
snow_BOARD_USE_METADATABUFFERTYPE := $(BOARD_USE_METADATABUFFERTYPE)
snow_BOARD_USES_MFC_FPS := $(BOARD_USES_MFC_FPS)
snow_BOARD_USE_S3D_SUPPORT := $(BOARD_USE_S3D_SUPPORT)
snow_BOARD_USE_EXYNOS_OMX := $(BOARD_USE_EXYNOS_OMX)
TARGET_BOARD_PLATFORM := exynos5
BOARD_USE_V4L2 := true
BOARD_USE_V4L2_ION := true
BOARD_USE_SAMSUNG_COLORFORMAT := true
BOARD_FIX_NATIVE_COLOR_FORMAT := true
BOARD_NONBLOCK_MODE_PROCESS := true
BOARD_USE_STOREMETADATA := true
BOARD_USE_METADATABUFFERTYPE := true
BOARD_USES_MFC_FPS := true
BOARD_USE_S3D_SUPPORT := true
BOARD_USE_EXYNOS_OMX := true

include $(call all-named-subdir-makefiles,$(addprefix ../../../../hardware/samsung_slsi/exynos5/,\
    libexynosutils exynos_omx libstagefrighthw \
    libswconverter libv4l2))

include $(CLEAR_VARS)
LOCAL_PATH := device/samsung/snow/codec
LOCAL_MODULE := libion_exynos
LOCAL_MODULE_TAGS := optional
LOCAL_SRC_FILES := ion/ion_drm.c
LOCAL_C_INCLUDES := hardware/samsung_slsi/exynos5/include
LOCAL_EXPORT_C_INCLUDE_DIRS := hardware/samsung_slsi/exynos5/include
include $(BUILD_SHARED_LIBRARY)

# libcsc without the G-Scaler and G2D paths (they need Samsung's kernel)
LOCAL_PATH := hardware/samsung_slsi/exynos5/libcsc

OMX_NAME := exynos

include $(CLEAR_VARS)

LOCAL_SRC_FILES := \
    csc_helper.c

LOCAL_EXPORT_C_INCLUDE_DIRS := $(LOCAL_PATH)

LOCAL_C_INCLUDES := \
    $(TARGET_OUT_INTERMEDIATES)/KERNEL_OBJ/usr/include \
    system/core/include \
    $(LOCAL_PATH)/../exynos_omx/openmax/$(OMX_NAME)_omx/include/khronos \
    $(LOCAL_PATH)/../exynos_omx/openmax/$(OMX_NAME)_omx/include/$(OMX_NAME) \
    hardware/samsung_slsi/exynos5/include

LOCAL_ADDITIONAL_DEPENDENCIES := \
    $(TARGET_OUT_INTERMEDIATES)/KERNEL_OBJ/usr

LOCAL_CFLAGS := \
    -DUSE_SAMSUNG_COLORFORMAT \
    -DEXYNOS_OMX

LOCAL_MODULE := libcsc_helper
LOCAL_MODULE_TAGS := optional
LOCAL_STATIC_LIBRARIES := liblog

include $(BUILD_STATIC_LIBRARY)

include $(CLEAR_VARS)

LOCAL_MODULE_TAGS := optional

LOCAL_SRC_FILES := \
	csc.c

LOCAL_C_INCLUDES := \
	$(TARGET_OUT_INTERMEDIATES)/KERNEL_OBJ/usr/include \
	hardware/samsung_slsi/exynos5/include \
	$(LOCAL_PATH)/../exynos_omx/openmax/$(OMX_NAME)_omx/include/khronos \
	$(LOCAL_PATH)/../exynos_omx/openmax/$(OMX_NAME)_omx/include/$(OMX_NAME) \
	$(LOCAL_PATH)/../libexynosutils

LOCAL_ADDITIONAL_DEPENDENCIES := \
	$(TARGET_OUT_INTERMEDIATES)/KERNEL_OBJ/usr

LOCAL_EXPORT_C_INCLUDE_DIRS := $(LOCAL_PATH)

LOCAL_CFLAGS :=

LOCAL_MODULE := libcsc


LOCAL_ARM_MODE := arm

LOCAL_STATIC_LIBRARIES := libswconverter
LOCAL_WHOLE_STATIC_LIBRARIES := libcsc_helper
LOCAL_SHARED_LIBRARIES := liblog libexynosutils

LOCAL_CFLAGS += -DUSE_SAMSUNG_COLORFORMAT

LOCAL_C_INCLUDES += \
	$(LOCAL_PATH)/../include

LOCAL_SHARED_LIBRARIES += libexynosgscaler # stand-in, see no_gscaler.c

LOCAL_CFLAGS += -DUSE_ION
LOCAL_SHARED_LIBRARIES += libion_exynos

LOCAL_CFLAGS += -DEXYNOS_OMX

include $(BUILD_SHARED_LIBRARY)

include $(CLEAR_VARS)
LOCAL_PATH := device/samsung/snow/codec
LOCAL_MODULE := libexynosgscaler
LOCAL_MODULE_TAGS := optional
LOCAL_SRC_FILES := no_gscaler.c
include $(BUILD_SHARED_LIBRARY)

TARGET_BOARD_PLATFORM := $(snow_TARGET_BOARD_PLATFORM)

BOARD_USE_V4L2 := $(snow_BOARD_USE_V4L2)
BOARD_USE_V4L2_ION := $(snow_BOARD_USE_V4L2_ION)
BOARD_USE_SAMSUNG_COLORFORMAT := $(snow_BOARD_USE_SAMSUNG_COLORFORMAT)
BOARD_FIX_NATIVE_COLOR_FORMAT := $(snow_BOARD_FIX_NATIVE_COLOR_FORMAT)
BOARD_NONBLOCK_MODE_PROCESS := $(snow_BOARD_NONBLOCK_MODE_PROCESS)
BOARD_USE_STOREMETADATA := $(snow_BOARD_USE_STOREMETADATA)
BOARD_USE_METADATABUFFERTYPE := $(snow_BOARD_USE_METADATABUFFERTYPE)
BOARD_USES_MFC_FPS := $(snow_BOARD_USES_MFC_FPS)
BOARD_USE_S3D_SUPPORT := $(snow_BOARD_USE_S3D_SUPPORT)
BOARD_USE_EXYNOS_OMX := $(snow_BOARD_USE_EXYNOS_OMX)
endif
