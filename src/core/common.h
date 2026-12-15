// Ortak yardımcılar: günlük, dosya, metin biçimlendirme, UTF-8
#pragma once
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdarg>
#include <string>
#include <vector>
#include <memory>
#include "math.h"

void logMsg(const char* fmt, ...);
#define LOGI(...) logMsg(__VA_ARGS__)

inline std::string strf(const char* fmt, ...) {
    char buf[1024];
    va_list ap; va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    return buf;
}

// UTF-8'den kod noktalarına (Türkçe harfler için)
inline uint32_t utf8Next(const char*& s) {
    unsigned char c = (unsigned char)*s;
    if (!c) return 0;
    if (c < 0x80) { s++; return c; }
    if ((c >> 5) == 6 && s[1]) { uint32_t cp = ((c & 0x1F) << 6) | (s[1] & 0x3F); s += 2; return cp; }
    if ((c >> 4) == 14 && s[1] && s[2]) { uint32_t cp = ((c & 0x0F) << 12) | ((s[1] & 0x3F) << 6) | (s[2] & 0x3F); s += 3; return cp; }
    if ((c >> 3) == 30 && s[1] && s[2] && s[3]) {
        uint32_t cp = ((c & 0x07) << 18) | ((s[1] & 0x3F) << 12) | ((s[2] & 0x3F) << 6) | (s[3] & 0x3F); s += 4; return cp;
    }
    s++; return '?';
}

// Türkçe büyük harf dönüşümü (i -> İ, ı -> I)
std::string upperTR(const std::string& s);

// Küçük ikili okuyucu (varlık dosyaları için)
struct BinReader {
    const uint8_t* p; size_t n, i = 0;
    BinReader(const std::vector<uint8_t>& v) : p(v.data()), n(v.size()) {}
    bool ok(size_t k) const { return i + k <= n; }
    template <class T> T get() { T v{}; if (ok(sizeof(T))) { memcpy(&v, p + i, sizeof(T)); } i += sizeof(T); return v; }
    void read(void* dst, size_t k) { if (ok(k)) memcpy(dst, p + i, k); i += k; }
};
