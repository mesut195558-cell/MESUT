#pragma once
typedef struct ALooper ALooper;
enum { ALOOPER_POLL_WAKE = -1, ALOOPER_POLL_CALLBACK = -2, ALOOPER_POLL_TIMEOUT = -3, ALOOPER_POLL_ERROR = -4 };
extern "C" int ALooper_pollOnce(int timeoutMillis, int* outFd, int* outEvents, void** outData);
