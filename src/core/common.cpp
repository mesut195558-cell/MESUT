#include "common.h"

std::string upperTR(const std::string& s) {
    std::string o;
    const char* p = s.c_str();
    uint32_t cp;
    auto put = [&](uint32_t c) {
        if (c < 0x80) o += (char)c;
        else if (c < 0x800) { o += (char)(0xC0 | (c >> 6)); o += (char)(0x80 | (c & 0x3F)); }
        else { o += (char)(0xE0 | (c >> 12)); o += (char)(0x80 | ((c >> 6) & 0x3F)); o += (char)(0x80 | (c & 0x3F)); }
    };
    while ((cp = utf8Next(p)) != 0) {
        if (cp == 'i') cp = 0x130;                    // i -> İ
        else if (cp == 0x131) cp = 'I';               // ı -> I
        else if (cp >= 'a' && cp <= 'z') cp -= 32;
        else if (cp == 0xE7) cp = 0xC7;               // ç
        else if (cp == 0x11F) cp = 0x11E;             // ğ
        else if (cp == 0xF6) cp = 0xD6;               // ö
        else if (cp == 0x15F) cp = 0x15E;             // ş
        else if (cp == 0xFC) cp = 0xDC;               // ü
        else if (cp >= 0xE0 && cp <= 0xFE && cp != 0xF7) cp -= 32;
        put(cp);
    }
    return o;
}
