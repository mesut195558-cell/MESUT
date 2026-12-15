#pragma once
#include <android/native_activity.h>
#include <android/input.h>
#include <android/looper.h>
struct android_app;
struct android_poll_source { int32_t id; struct android_app* app; void (*process)(struct android_app* app, struct android_poll_source* source); };
typedef struct ANativeWindow ANativeWindow;
struct android_app { void* userData; void (*onAppCmd)(struct android_app* app, int32_t cmd); int32_t (*onInputEvent)(struct android_app* app, AInputEvent* event);
  ANativeActivity* activity; ANativeWindow* window; int destroyRequested; };
enum { APP_CMD_INIT_WINDOW, APP_CMD_TERM_WINDOW, APP_CMD_WINDOW_RESIZED, APP_CMD_GAINED_FOCUS = 6, APP_CMD_LOST_FOCUS, APP_CMD_CONFIG_CHANGED, APP_CMD_RESUME = 11, APP_CMD_PAUSE = 13, APP_CMD_DESTROY = 15 };
extern "C" void android_main(struct android_app* app);
