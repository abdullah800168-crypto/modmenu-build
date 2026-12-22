LOCAL_PATH := $(call my-dir)

include $(CLEAR_VARS)
LOCAL_MODULE := modmenu
LOCAL_SRC_FILES := modmenu.cpp $(wildcard imgui/*.cpp) imgui/backends/imgui_impl_opengl3.cpp
LOCAL_CPPFLAGS := -std=c++20 -O2
LOCAL_LDLIBS := -llog -landroid -ldl -lGLESv3 -lEGL
LOCAL_C_INCLUDES := $(LOCAL_PATH)/imgui $(LOCAL_PATH)/imgui/backends
include $(BUILD_SHARED_LIBRARY)
