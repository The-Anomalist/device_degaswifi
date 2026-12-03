# Direct child: the device makefile includes only immediate subdirectories.
LOCAL_PATH := $(call my-dir)

include $(CLEAR_VARS)
LOCAL_MODULE := degas_audio_probe
LOCAL_SRC_FILES := audio_probe.c
LOCAL_SHARED_LIBRARIES := libhardware liblog libcutils libm libdl libtinyalsa
LOCAL_C_INCLUDES := external/tinyalsa/include
LOCAL_CFLAGS := -Wall -Wextra -Werror
LOCAL_MODULE_TAGS := optional
include $(BUILD_EXECUTABLE)

include $(CLEAR_VARS)
LOCAL_MODULE := degas_media_probe
LOCAL_SRC_FILES := media_probe.cpp
LOCAL_SHARED_LIBRARIES := libmedia libstagefright libbinder libutils libcutils liblog libm
LOCAL_C_INCLUDES := frameworks/native/include/media/openmax
LOCAL_CFLAGS := -Wall -Wextra -Werror
LOCAL_MODULE_TAGS := optional
include $(BUILD_EXECUTABLE)

include $(CLEAR_VARS)
LOCAL_MODULE := degas_egl_probe
LOCAL_SRC_FILES := egl_probe.c
LOCAL_SHARED_LIBRARIES := libEGL libGLESv2
LOCAL_CFLAGS := -Wall -Wextra -Werror
LOCAL_MODULE_TAGS := optional
include $(BUILD_EXECUTABLE)
