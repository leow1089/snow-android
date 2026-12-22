LOCAL_PATH := $(call my-dir)

include $(CLEAR_VARS)
LOCAL_MODULE := snow-installd
LOCAL_SRC_FILES := snow-installd.c
LOCAL_SHARED_LIBRARIES := libcutils
LOCAL_INIT_RC := snow-installd.rc
include $(BUILD_EXECUTABLE)
