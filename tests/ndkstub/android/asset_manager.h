#pragma once
#include <sys/types.h>
typedef struct AAssetManager AAssetManager; typedef struct AAsset AAsset;
enum { AASSET_MODE_UNKNOWN = 0, AASSET_MODE_RANDOM = 1, AASSET_MODE_STREAMING = 2, AASSET_MODE_BUFFER = 3 };
extern "C" { AAsset* AAssetManager_open(AAssetManager*, const char*, int); off_t AAsset_getLength(AAsset*); int AAsset_read(AAsset*, void*, size_t); void AAsset_close(AAsset*); }
