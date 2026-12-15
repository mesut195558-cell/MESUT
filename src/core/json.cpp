#include "json.h"
#include <cstdlib>
#include <cstdio>
#include <cmath>
#include <cstring>

namespace {
struct P {
    const char* s; const char* e; bool ok = true;
    void ws() { while (s < e && (*s == ' ' || *s == '\n' || *s == '\r' || *s == '\t')) s++; }
    bool lit(const char* l) { size_t n = strlen(l); if ((size_t)(e - s) >= n && !strncmp(s, l, n)) { s += n; return true; } return false; }
    static void putUtf8(std::string& o, uint32_t c) {
        if (c < 0x80) o += (char)c;
        else if (c < 0x800) { o += (char)(0xC0 | (c >> 6)); o += (char)(0x80 | (c & 0x3F)); }
        else if (c < 0x10000) { o += (char)(0xE0 | (c >> 12)); o += (char)(0x80 | ((c >> 6) & 0x3F)); o += (char)(0x80 | (c & 0x3F)); }
        else { o += (char)(0xF0 | (c >> 18)); o += (char)(0x80 | ((c >> 12) & 0x3F)); o += (char)(0x80 | ((c >> 6) & 0x3F)); o += (char)(0x80 | (c & 0x3F)); }
    }
    bool hex4(uint32_t& v) {
        if (e - s < 4) return false;
        v = 0;
        for (int i = 0; i < 4; i++) {
            char c = s[i]; v <<= 4;
            if (c >= '0' && c <= '9') v |= c - '0'; else if (c >= 'a' && c <= 'f') v |= c - 'a' + 10; else if (c >= 'A' && c <= 'F') v |= c - 'A' + 10; else return false;
        }
        s += 4; return true;
    }
    std::string str() {
        std::string o;
        s++;  // "
        while (s < e && *s != '"') {
            if (*s == '\\') {
                s++;
                if (s >= e) break;
                char c = *s++;
                switch (c) {
                case 'n': o += '\n'; break; case 't': o += '\t'; break; case 'r': o += '\r'; break; case 'b': o += '\b'; break; case 'f': o += '\f'; break;
                case 'u': {
                    uint32_t v;
                    if (!hex4(v)) { ok = false; return o; }
                    if (v >= 0xD800 && v < 0xDC00 && e - s >= 6 && s[0] == '\\' && s[1] == 'u') {
                        s += 2; uint32_t lo;
                        if (hex4(lo)) v = 0x10000 + ((v - 0xD800) << 10) + (lo - 0xDC00);
                    }
                    putUtf8(o, v);
                    break;
                }
                default: o += c;
                }
            } else o += *s++;
        }
        if (s < e) s++; else ok = false;
        return o;
    }
    Json val(int depth) {
        Json j;
        ws();
        if (s >= e || depth > 64) { ok = false; return j; }
        char c = *s;
        if (c == '{') {
            j.type = Json::OBJ; s++;
            ws();
            if (s < e && *s == '}') { s++; return j; }
            while (ok && s < e) {
                ws();
                if (s >= e || *s != '"') { ok = false; break; }
                std::string k = str();
                ws();
                if (s >= e || *s != ':') { ok = false; break; }
                s++;
                j.obj.push_back({k, val(depth + 1)});
                ws();
                if (s < e && *s == ',') { s++; continue; }
                if (s < e && *s == '}') { s++; break; }
                ok = false;
            }
        } else if (c == '[') {
            j.type = Json::ARR; s++;
            ws();
            if (s < e && *s == ']') { s++; return j; }
            while (ok && s < e) {
                j.arr.push_back(val(depth + 1));
                ws();
                if (s < e && *s == ',') { s++; continue; }
                if (s < e && *s == ']') { s++; break; }
                ok = false;
            }
        } else if (c == '"') {
            j.type = Json::STR; j.s = str();
        } else if (lit("true")) { j.type = Json::BOOL; j.b = true; }
        else if (lit("false")) { j.type = Json::BOOL; j.b = false; }
        else if (lit("null")) { j.type = Json::NUL; }
        else {
            char* end;
            j.n = strtod(s, &end);
            if (end == s) { ok = false; return j; }
            j.type = Json::NUM; s = end;
        }
        return j;
    }
};
const Json kNull;
void esc(std::string& o, const std::string& s) {
    o += '"';
    for (unsigned char c : s) {
        if (c == '"') o += "\\\""; else if (c == '\\') o += "\\\\"; else if (c == '\n') o += "\\n"; else if (c < 0x20) { char b[8]; snprintf(b, 8, "\\u%04x", c); o += b; }
        else o += (char)c;
    }
    o += '"';
}
void dumpTo(const Json& j, std::string& o) {
    switch (j.type) {
    case Json::NUL: o += "null"; break;
    case Json::BOOL: o += j.b ? "true" : "false"; break;
    case Json::NUM: { char b[32]; if (j.n == std::floor(j.n) && std::fabs(j.n) < 1e15) snprintf(b, 32, "%lld", (long long)j.n); else snprintf(b, 32, "%.6g", j.n); o += b; break; }
    case Json::STR: esc(o, j.s); break;
    case Json::ARR: o += '['; for (size_t i = 0; i < j.arr.size(); i++) { if (i) o += ','; dumpTo(j.arr[i], o); } o += ']'; break;
    case Json::OBJ: o += '{'; for (size_t i = 0; i < j.obj.size(); i++) { if (i) o += ','; esc(o, j.obj[i].first); o += ':'; dumpTo(j.obj[i].second, o); } o += '}'; break;
    }
}
}  // namespace

Json Json::parse(const std::string& t, bool* ok) {
    P p{t.data(), t.data() + t.size()};
    Json j = p.val(0);
    if (ok) *ok = p.ok;
    return j;
}
std::string Json::dump() const { std::string o; dumpTo(*this, o); return o; }
const Json& Json::operator[](const char* k) const {
    if (type != OBJ) return kNull;
    for (auto& kv : obj) if (kv.first == k) return kv.second;
    return kNull;
}
const Json& Json::operator[](size_t i) const { return (type == ARR && i < arr.size()) ? arr[i] : kNull; }
bool Json::has(const char* k) const { return type == OBJ && !(*this)[k].isNull(); }
double Json::num(double def) const {
    if (type == NUM) return n;
    if (type == STR && !s.empty()) { char* e; double v = strtod(s.c_str(), &e); if (e != s.c_str()) return v; }
    if (type == BOOL) return b ? 1 : 0;
    return def;
}
std::string Json::str(const std::string& def) const {
    if (type == STR) return s;
    if (type == NUM) { char b[32]; if (n == std::floor(n)) snprintf(b, 32, "%lld", (long long)n); else snprintf(b, 32, "%g", n); return b; }
    return def;
}
