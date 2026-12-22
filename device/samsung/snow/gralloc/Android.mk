LOCAL_PATH := $(call my-dir)

include $(CLEAR_VARS)
LOCAL_MODULE := gralloc.snow
LOCAL_MODULE_RELATIVE_PATH := hw
LOCAL_PROPRIETARY_MODULE := true
LOCAL_MODULE_TAGS := optional
LOCAL_SHARED_LIBRARIES := liblog libcutils libutils libdrm
LOCAL_C_INCLUDES := $(LOCAL_PATH) external/libdrm/include external/libdrm external/libdrm/include/drm
LOCAL_SRC_FILES := gralloc.cpp framebuffer.cpp mapper.cpp
LOCAL_CFLAGS := -DLOG_TAG=\"gralloc\"
include $(BUILD_SHARED_LIBRARY)
