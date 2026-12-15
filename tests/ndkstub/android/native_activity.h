#pragma once
#include <jni.h>
#include <stdint.h>
#include "asset_manager.h"
struct ANativeActivity;
typedef struct ANativeActivityCallbacks { void (*onStart)(ANativeActivity*); void (*onWindowFocusChanged)(ANativeActivity*, int hasFocus); } ANativeActivityCallbacks;
typedef struct ANativeActivity { ANativeActivityCallbacks* callbacks; JavaVM* vm; JNIEnv* env; jobject clazz; const char* internalDataPath; const char* externalDataPath; int32_t sdkVersion; void* instance; AAssetManager* assetManager; } ANativeActivity;
extern "C" { void ANativeActivity_finish(ANativeActivity*); void ANativeActivity_setWindowFlags(ANativeActivity*, uint32_t addFlags, uint32_t removeFlags); }
