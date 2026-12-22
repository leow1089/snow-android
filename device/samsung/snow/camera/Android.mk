LOCAL_PATH := $(call my-dir)

include $(CLEAR_VARS)
LOCAL_MODULE := camera.snow
LOCAL_MODULE_RELATIVE_PATH := hw
LOCAL_MODULE_TAGS := optional
LOCAL_SRC_FILES := camera.cpp
LOCAL_C_INCLUDES := external/libjpeg-turbo system/media/camera/include
LOCAL_SHARED_LIBRARIES := liblog libcutils libutils libhardware libjpeg
include $(BUILD_SHARED_LIBRARY)
