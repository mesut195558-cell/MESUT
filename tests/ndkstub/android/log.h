#pragma once
#include <stdarg.h>
enum { ANDROID_LOG_INFO = 4 };
extern "C" int __android_log_vprint(int prio, const char* tag, const char* fmt, va_list ap);
