// Küçük JSON okuyucu/yazıcı (DOM)
#pragma once
#include <utility>
#include <string>
#include <vector>
#include <map>
#include <memory>
#include <cstdint>

struct Json {
    enum Type { NUL, BOOL, NUM, STR, ARR, OBJ } type = NUL;
    bool b = false;
    double n = 0;
    std::string s;
    std::vector<Json> arr;
    std::vector<std::pair<std::string, Json>> obj;

    static Json parse(const std::string& text, bool* ok = nullptr);
    std::string dump() const;
    const Json& operator[](const char* key) const;
    const Json& operator[](size_t i) const;
    bool has(const char* key) const;
    size_t size() const { return type == ARR ? arr.size() : obj.size(); }
    bool isNull() const { return type == NUL; }
    // tür esnek okuyucular (SStats sayıları bazen metin döndürür)
    double num(double def = 0) const;
    int64_t i64(int64_t def = 0) const { return (int64_t)num((double)def); }
    std::string str(const std::string& def = "") const;
    // yazma yardımcıları
    static Json object() { Json j; j.type = OBJ; return j; }
    static Json array() { Json j; j.type = ARR; return j; }
    static Json of(const std::string& v) { Json j; j.type = STR; j.s = v; return j; }
    static Json of(double v) { Json j; j.type = NUM; j.n = v; return j; }
    Json& set(const std::string& k, const Json& v) { type = OBJ; obj.push_back({k, v}); return *this; }
    Json& push(const Json& v) { type = ARR; arr.push_back(v); return *this; }
};
