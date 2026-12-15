#pragma once
#include <stdint.h>
typedef int32_t aaudio_result_t; typedef int32_t aaudio_data_callback_result_t;
typedef struct AAudioStreamStruct AAudioStream; typedef struct AAudioStreamBuilderStruct AAudioStreamBuilder;
enum { AAUDIO_OK = 0, AAUDIO_FORMAT_PCM_I16 = 1, AAUDIO_PERFORMANCE_MODE_LOW_LATENCY = 12, AAUDIO_SHARING_MODE_SHARED = 1, AAUDIO_CALLBACK_RESULT_CONTINUE = 0 };
typedef aaudio_data_callback_result_t (*AAudioStream_dataCallback)(AAudioStream*, void*, void*, int32_t);
typedef void (*AAudioStream_errorCallback)(AAudioStream*, void*, aaudio_result_t);
extern "C" { aaudio_result_t AAudio_createStreamBuilder(AAudioStreamBuilder**); void AAudioStreamBuilder_setFormat(AAudioStreamBuilder*, int32_t);
  void AAudioStreamBuilder_setChannelCount(AAudioStreamBuilder*, int32_t); void AAudioStreamBuilder_setSampleRate(AAudioStreamBuilder*, int32_t);
  void AAudioStreamBuilder_setPerformanceMode(AAudioStreamBuilder*, int32_t); void AAudioStreamBuilder_setSharingMode(AAudioStreamBuilder*, int32_t);
  void AAudioStreamBuilder_setDataCallback(AAudioStreamBuilder*, AAudioStream_dataCallback, void*); void AAudioStreamBuilder_setErrorCallback(AAudioStreamBuilder*, AAudioStream_errorCallback, void*);
  aaudio_result_t AAudioStreamBuilder_openStream(AAudioStreamBuilder*, AAudioStream**); aaudio_result_t AAudioStreamBuilder_delete(AAudioStreamBuilder*);
  int32_t AAudioStream_getSampleRate(AAudioStream*); int32_t AAudioStream_getChannelCount(AAudioStream*); aaudio_result_t AAudioStream_requestStart(AAudioStream*);
  aaudio_result_t AAudioStream_requestPause(AAudioStream*); aaudio_result_t AAudioStream_requestStop(AAudioStream*); aaudio_result_t AAudioStream_close(AAudioStream*); }
