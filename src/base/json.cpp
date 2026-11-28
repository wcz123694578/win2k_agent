#include "base/json.h"
#include "base/encoding.h"
#include "base/str_utils.h"
#include <math.h>
#include <errno.h>

namespace agent {

static const JsonValue g_nullJsonValue;
static const std::string g_emptyString;

JsonValue::JsonValue()
    : type_(JSON_NULL), boolVal_(false), intVal_(0), dblVal_(0.0) {}

JsonValue::JsonValue(JsonType type)
    : type_(type), boolVal_(false), intVal_(0), dblVal_(0.0) {}

JsonValue::JsonValue(bool b)
    : type_(JSON_BOOL), boolVal_(b), intVal_(b ? 1 : 0), dblVal_(b ? 1.0 : 0.0) {}

JsonValue::JsonValue(int n)
    : type_(JSON_INT), boolVal_(n != 0), intVal_((ag_int64)n), dblVal_((double)n) {}

JsonValue::JsonValue(ag_int64 n)
    : type_(JSON_INT), boolVal_(n != 0), intVal_(n), dblVal_((double)n) {}

JsonValue::JsonValue(double d)
    : type_(JSON_DOUBLE), boolVal_(d != 0.0), intVal_((ag_int64)d), dblVal_(d) {}

JsonValue::JsonValue(const char* s)
    : type_(JSON_STRING), boolVal_(false), intVal_(0), dblVal_(0.0), strVal_(s ? s : "") {}

JsonValue::JsonValue(const std::string& s)
    : type_(JSON_STRING), boolVal_(false), intVal_(0), dblVal_(0.0), strVal_(s) {}

JsonValue::JsonValue(const JsonValue& other)
    : type_(JSON_NULL), boolVal_(false), intVal_(0), dblVal_(0.0) {
    CopyFrom(other);
}

JsonValue& JsonValue::operator=(const JsonValue& other) {
    if (this != &other) {
        ClearInternal();
        CopyFrom(other);
    }
    return *this;
}

JsonValue::~JsonValue() {
    ClearInternal();
}

JsonValue JsonValue::MakeObject() { return JsonValue(JSON_OBJECT); }
JsonValue JsonValue::MakeArray() { return JsonValue(JSON_ARRAY); }

void JsonValue::ClearInternal() {
    size_t i;
    for (i = 0; i < arrVal_.size(); ++i) {
        delete arrVal_[i];
    }
    arrVal_.clear();
    for (i = 0; i < objVal_.size(); ++i) {
        delete objVal_[i].value;
    }
    objVal_.clear();
    StrClear(strVal_);
    type_ = JSON_NULL;
    boolVal_ = false;
    intVal_ = 0;
    dblVal_ = 0.0;
}

void JsonValue::CopyFrom(const JsonValue& other) {
    size_t i;
    type_ = other.type_;
    boolVal_ = other.boolVal_;
    intVal_ = other.intVal_;
    dblVal_ = other.dblVal_;
    strVal_ = StrDeepCopy(other.strVal_);
    if (other.type_ == JSON_ARRAY) {
        arrVal_.reserve(other.arrVal_.size());
        for (i = 0; i < other.arrVal_.size(); ++i) {
            arrVal_.push_back(new JsonValue(*other.arrVal_[i]));
        }
    } else if (other.type_ == JSON_OBJECT) {
        objVal_.reserve(other.objVal_.size());
        for (i = 0; i < other.objVal_.size(); ++i) {
            objVal_.push_back(JsonMember(
                StrDeepCopy(other.objVal_[i].key),
                new JsonValue(*other.objVal_[i].value)
            ));
        }
    }
}

bool JsonValue::AsBool(bool defVal) const {
    if (type_ == JSON_BOOL) return boolVal_;
    if (type_ == JSON_INT) return intVal_ != 0;
    return defVal;
}

ag_int64 JsonValue::AsInt64(ag_int64 defVal) const {
    if (type_ == JSON_INT) return intVal_;
    if (type_ == JSON_DOUBLE) return (ag_int64)dblVal_;
    if (type_ == JSON_STRING && !strVal_.empty()) return ag_atoi64(strVal_.c_str());
    return defVal;
}

int JsonValue::AsInt(int defVal) const {
    return (int)AsInt64((ag_int64)defVal);
}

double JsonValue::AsDouble(double defVal) const {
    if (type_ == JSON_DOUBLE) return dblVal_;
    if (type_ == JSON_INT) return (double)intVal_;
    return defVal;
}

const std::string& JsonValue::AsString() const {
    if (type_ == JSON_STRING) return strVal_;
    return g_emptyString;
}

std::string JsonValue::AsStringOr(const std::string& defVal) const {
    if (type_ == JSON_STRING) return strVal_;
    return defVal;
}

size_t JsonValue::Size() const {
    if (type_ == JSON_ARRAY) return arrVal_.size();
    if (type_ == JSON_OBJECT) return objVal_.size();
    return 0;
}

const JsonValue& JsonValue::At(size_t idx) const {
    if (type_ == JSON_ARRAY && idx < arrVal_.size()) {
        return *arrVal_[idx];
    }
    return g_nullJsonValue;
}

JsonValue& JsonValue::AtMut(size_t idx) {
    return *arrVal_[idx];
}

void JsonValue::Push(const JsonValue& v) {
    if (type_ != JSON_ARRAY) {
        ClearInternal();
        type_ = JSON_ARRAY;
    }
    arrVal_.push_back(new JsonValue(v));
}

void JsonValue::PushStr(const std::string& s) {
    Push(JsonValue(s));
}

bool JsonValue::HasKey(const std::string& key) const {
    return Find(key) != NULL;
}

const JsonValue* JsonValue::Find(const std::string& key) const {
    size_t i;
    if (type_ != JSON_OBJECT) return NULL;
    for (i = 0; i < objVal_.size(); ++i) {
        if (objVal_[i].key == key) return objVal_[i].value;
    }
    return NULL;
}

JsonValue* JsonValue::FindMut(const std::string& key) {
    size_t i;
    if (type_ != JSON_OBJECT) return NULL;
    for (i = 0; i < objVal_.size(); ++i) {
        if (objVal_[i].key == key) return objVal_[i].value;
    }
    return NULL;
}

const JsonValue& JsonValue::Get(const std::string& key) const {
    const JsonValue* v = Find(key);
    return v ? *v : g_nullJsonValue;
}

std::string JsonValue::GetStr(const std::string& key, const std::string& defVal) const {
    const JsonValue* v = Find(key);
    if (v && v->IsString()) return v->AsString();
    return defVal;
}

int JsonValue::GetInt(const std::string& key, int defVal) const {
    const JsonValue* v = Find(key);
    if (v) return v->AsInt(defVal);
    return defVal;
}

ag_int64 JsonValue::GetInt64(const std::string& key, ag_int64 defVal) const {
    const JsonValue* v = Find(key);
    if (v) return v->AsInt64(defVal);
    return defVal;
}

bool JsonValue::GetBool(const std::string& key, bool defVal) const {
    const JsonValue* v = Find(key);
    if (v) return v->AsBool(defVal);
    return defVal;
}

void JsonValue::Set(const std::string& key, const JsonValue& v) {
    size_t i;
    if (type_ != JSON_OBJECT) {
        ClearInternal();
        type_ = JSON_OBJECT;
    }
    for (i = 0; i < objVal_.size(); ++i) {
        if (objVal_[i].key == key) {
            *objVal_[i].value = v;
            return;
        }
    }
    objVal_.push_back(JsonMember(key, new JsonValue(v)));
}

void JsonValue::SetStr(const std::string& key, const std::string& s) { Set(key, JsonValue(s)); }
void JsonValue::SetInt(const std::string& key, int n) { Set(key, JsonValue(n)); }
void JsonValue::SetInt64(const std::string& key, ag_int64 n) { Set(key, JsonValue(n)); }
void JsonValue::SetBool(const std::string& key, bool b) { Set(key, JsonValue(b)); }
void JsonValue::SetNull(const std::string& key) { Set(key, JsonValue(JSON_NULL)); }

static void AppendEscaped(std::string& out, const std::string& s) {
    size_t i = 0;
    size_t n = s.size();
    StrPush(out, '"');
    while (i < n) {
        unsigned char c = (unsigned char)s[i];
        switch (c) {
        case '"':  out.append("\\\""); ++i; break;
        case '\\': out.append("\\\\"); ++i; break;
        case '\b': out.append("\\b");  ++i; break;
        case '\f': out.append("\\f");  ++i; break;
        case '\n': out.append("\\n");  ++i; break;
        case '\r': out.append("\\r");  ++i; break;
        case '\t': out.append("\\t");  ++i; break;
        default:
            if (c < 0x20) {
                char hex[8];
                ag_snprintf(hex, sizeof(hex), "\\u%04x", (unsigned int)c);
                out.append(hex);
                ++i;
            } else if (c < 0x80) {
                StrPush(out, (char)c);
                ++i;
            } else {
                /* Validate multi-byte UTF-8 so broken byte slices never corrupt JSON POST bodies */
                size_t seqLen = 0;
                if ((c & 0xE0) == 0xC0 && c >= 0xC2) seqLen = 2;
                else if ((c & 0xF0) == 0xE0) seqLen = 3;
                else if ((c & 0xF8) == 0xF0 && c <= 0xF4) seqLen = 4;

                if (seqLen >= 2 && i + seqLen <= n) {
                    bool valid = true;
                    size_t k;
                    for (k = 1; k < seqLen; ++k) {
                        if ((((unsigned char)s[i + k]) & 0xC0) != 0x80) {
                            valid = false;
                            break;
                        }
                    }
                    if (valid) {
                        out.append(s.data() + i, seqLen);
                        i += seqLen;
                        break;
                    }
                }
                out.append("\\ufffd");
                ++i;
            }
            break;
        }
    }
    StrPush(out, '"');
}

std::string JsonEscapeString(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 8);
    AppendEscaped(out, s);
    return out;
}

static void DumpIndent(std::string& out, int depth, int spaces) {
    int total = depth * spaces;
    if (total > 0) {
        out.append((size_t)total, ' ');
    }
}

static void DumpRecursive(const JsonValue& v, std::string& out, bool pretty, int indentSpaces, int depth) {
    size_t i;
    switch (v.GetType()) {
    case JSON_NULL:
        out.append("null");
        break;
    case JSON_BOOL:
        out.append(v.AsBool() ? "true" : "false");
        break;
    case JSON_INT:
        out.append(Int64ToStr(v.AsInt64()));
        break;
    case JSON_DOUBLE: {
        char buf[64];
        double d = v.AsDouble();
        /* Check NaN or Inf safely in C89 */
        if (d != d || d * 0.0 != 0.0) {
            out.append("null");
        } else {
            ag_snprintf(buf, sizeof(buf), "%.15g", d);
            out.append(buf);
        }
        break;
    }
    case JSON_STRING:
        AppendEscaped(out, v.AsString());
        break;
    case JSON_ARRAY:
        if (v.Size() == 0) {
            out.append("[]");
        } else {
            StrPush(out, '[');
            if (pretty) StrPush(out, '\n');
            for (i = 0; i < v.Size(); ++i) {
                if (pretty) DumpIndent(out, depth + 1, indentSpaces);
                DumpRecursive(v.At(i), out, pretty, indentSpaces, depth + 1);
                if (i + 1 < v.Size()) StrPush(out, ',');
                if (pretty) StrPush(out, '\n');
            }
            if (pretty) DumpIndent(out, depth, indentSpaces);
            StrPush(out, ']');
        }
        break;
    case JSON_OBJECT: {
        const std::vector<JsonMember>& m = v.Members();
        if (m.empty()) {
            out.append("{}");
        } else {
            StrPush(out, '{');
            if (pretty) StrPush(out, '\n');
            for (i = 0; i < m.size(); ++i) {
                if (pretty) DumpIndent(out, depth + 1, indentSpaces);
                AppendEscaped(out, m[i].key);
                out.append(pretty ? ": " : ":");
                DumpRecursive(*m[i].value, out, pretty, indentSpaces, depth + 1);
                if (i + 1 < m.size()) StrPush(out, ',');
                if (pretty) StrPush(out, '\n');
            }
            if (pretty) DumpIndent(out, depth, indentSpaces);
            StrPush(out, '}');
        }
        break;
    }
    }
}

std::string JsonValue::Dump(bool pretty, int indentSpaces) const {
    std::string out;
    out.reserve(256);
    DumpRecursive(*this, out, pretty, indentSpaces, 0);
    return out;
}

/* ---------------- Parser ---------------- */

class JsonParser {
public:
    JsonParser(const char* src, size_t len)
        : src_(src), len_(len), pos_(0), depth_(0) {}

    bool ParseRoot(JsonValue& out, std::string& err) {
        /* Skip UTF-8 BOM if present */
        if (len_ >= 3 &&
            (unsigned char)src_[0] == 0xEF &&
            (unsigned char)src_[1] == 0xBB &&
            (unsigned char)src_[2] == 0xBF) {
            pos_ = 3;
        }
        SkipWs();
        if (!ParseValue(out, err)) return false;
        SkipWs();
        if (pos_ != len_) {
            err = StrFormat("Trailing characters at byte %u", (unsigned int)pos_);
            return false;
        }
        return true;
    }

private:
    void SkipWs() {
        while (pos_ < len_) {
            char c = src_[pos_];
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
                ++pos_;
            } else {
                break;
            }
        }
    }

    bool ParseValue(JsonValue& out, std::string& err) {
        SkipWs();
        if (pos_ >= len_) {
            err = "Unexpected end of JSON input";
            return false;
        }
        if (depth_ > 128) {
            err = "JSON nesting too deep";
            return false;
        }
        char c = src_[pos_];
        if (c == '{') return ParseObject(out, err);
        if (c == '[') return ParseArray(out, err);
        if (c == '"') {
            std::string s;
            if (!ParseString(s, err)) return false;
            out = JsonValue(s);
            return true;
        }
        if (c == 't') {
            if (pos_ + 4 <= len_ && memcmp(src_ + pos_, "true", 4) == 0) {
                pos_ += 4;
                out = JsonValue(true);
                return true;
            }
        }
        if (c == 'f') {
            if (pos_ + 5 <= len_ && memcmp(src_ + pos_, "false", 5) == 0) {
                pos_ += 5;
                out = JsonValue(false);
                return true;
            }
        }
        if (c == 'n') {
            if (pos_ + 4 <= len_ && memcmp(src_ + pos_, "null", 4) == 0) {
                pos_ += 4;
                out = JsonValue(JSON_NULL);
                return true;
            }
        }
        if (c == '-' || (c >= '0' && c <= '9')) {
            return ParseNumber(out, err);
        }
        err = StrFormat("Unexpected character '%c' at byte %u", c, (unsigned int)pos_);
        return false;
    }

    static int HexVal(char c) {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    }

    bool ParseHex4(ag_uint32& outVal) {
        int i;
        outVal = 0;
        if (pos_ + 4 > len_) return false;
        for (i = 0; i < 4; ++i) {
            int hv = HexVal(src_[pos_ + (size_t)i]);
            if (hv < 0) return false;
            outVal = (outVal << 4) | (ag_uint32)hv;
        }
        pos_ += 4;
        return true;
    }

    bool ParseString(std::string& out, std::string& err) {
        StrClear(out);
        if (pos_ >= len_ || src_[pos_] != '"') {
            err = "Expected '\"'";
            return false;
        }
        ++pos_;
        while (pos_ < len_) {
            unsigned char c = (unsigned char)src_[pos_++];
            if (c == '"') {
                return true;
            }
            if (c < 0x20) {
                err = "Unescaped control character in JSON string";
                return false;
            }
            if (c != '\\') {
                StrPush(out, (char)c);
                continue;
            }
            if (pos_ >= len_) {
                err = "Unterminated escape sequence";
                return false;
            }
            char esc = src_[pos_++];
            switch (esc) {
            case '"':  StrPush(out, '"'); break;
            case '\\': StrPush(out, '\\'); break;
            case '/':  StrPush(out, '/'); break;
            case 'b':  StrPush(out, '\b'); break;
            case 'f':  StrPush(out, '\f'); break;
            case 'n':  StrPush(out, '\n'); break;
            case 'r':  StrPush(out, '\r'); break;
            case 't':  StrPush(out, '\t'); break;
            case 'u': {
                ag_uint32 u1 = 0;
                if (!ParseHex4(u1)) {
                    err = "Invalid \\uXXXX escape";
                    return false;
                }
                if (u1 >= 0xD800 && u1 <= 0xDBFF) {
                    /* High surrogate: check for low surrogate \uDC00..\uDFFF */
                    if (pos_ + 6 <= len_ && src_[pos_] == '\\' && src_[pos_ + 1] == 'u') {
                        size_t saved = pos_;
                        pos_ += 2;
                        ag_uint32 u2 = 0;
                        if (ParseHex4(u2) && u2 >= 0xDC00 && u2 <= 0xDFFF) {
                            ag_uint32 cp = 0x10000 + (((u1 - 0xD800) << 10) | (u2 - 0xDC00));
                            AppendCodepointUtf8(out, cp);
                        } else {
                            pos_ = saved;
                            AppendCodepointUtf8(out, 0xFFFD);
                        }
                    } else {
                        AppendCodepointUtf8(out, 0xFFFD);
                    }
                } else if (u1 >= 0xDC00 && u1 <= 0xDFFF) {
                    AppendCodepointUtf8(out, 0xFFFD);
                } else {
                    AppendCodepointUtf8(out, u1);
                }
                break;
            }
            default:
                err = StrFormat("Invalid escape '\\%c'", esc);
                return false;
            }
        }
        err = "Unterminated JSON string";
        return false;
    }

    bool ParseNumber(JsonValue& out, std::string& err) {
        size_t start = pos_;
        bool isFloat = false;
        if (src_[pos_] == '-') ++pos_;
        if (pos_ >= len_ || src_[pos_] < '0' || src_[pos_] > '9') {
            err = "Invalid number";
            return false;
        }
        if (src_[pos_] == '0') {
            ++pos_;
        } else {
            while (pos_ < len_ && src_[pos_] >= '0' && src_[pos_] <= '9') ++pos_;
        }
        if (pos_ < len_ && src_[pos_] == '.') {
            isFloat = true;
            ++pos_;
            if (pos_ >= len_ || src_[pos_] < '0' || src_[pos_] > '9') {
                err = "Invalid fraction in number";
                return false;
            }
            while (pos_ < len_ && src_[pos_] >= '0' && src_[pos_] <= '9') ++pos_;
        }
        if (pos_ < len_ && (src_[pos_] == 'e' || src_[pos_] == 'E')) {
            isFloat = true;
            ++pos_;
            if (pos_ < len_ && (src_[pos_] == '+' || src_[pos_] == '-')) ++pos_;
            if (pos_ >= len_ || src_[pos_] < '0' || src_[pos_] > '9') {
                err = "Invalid exponent in number";
                return false;
            }
            while (pos_ < len_ && src_[pos_] >= '0' && src_[pos_] <= '9') ++pos_;
        }
        std::string numStr(src_ + start, pos_ - start);
        if (!isFloat && numStr.size() <= 18) {
            out = JsonValue(ag_atoi64(numStr.c_str()));
        } else {
            char* endPtr = NULL;
            double d = strtod(numStr.c_str(), &endPtr);
            out = JsonValue(d);
        }
        return true;
    }

    bool ParseArray(JsonValue& out, std::string& err) {
        out = JsonValue::MakeArray();
        ++pos_; /* '[' */
        ++depth_;
        SkipWs();
        if (pos_ < len_ && src_[pos_] == ']') {
            ++pos_;
            --depth_;
            return true;
        }
        while (pos_ < len_) {
            JsonValue elem;
            if (!ParseValue(elem, err)) {
                --depth_;
                return false;
            }
            out.Push(elem);
            SkipWs();
            if (pos_ < len_ && src_[pos_] == ',') {
                ++pos_;
                continue;
            }
            if (pos_ < len_ && src_[pos_] == ']') {
                ++pos_;
                --depth_;
                return true;
            }
            --depth_;
            err = StrFormat("Expected ',' or ']' at byte %u", (unsigned int)pos_);
            return false;
        }
        --depth_;
        err = "Unterminated JSON array";
        return false;
    }

    bool ParseObject(JsonValue& out, std::string& err) {
        out = JsonValue::MakeObject();
        ++pos_; /* '{' */
        ++depth_;
        SkipWs();
        if (pos_ < len_ && src_[pos_] == '}') {
            ++pos_;
            --depth_;
            return true;
        }
        while (pos_ < len_) {
            SkipWs();
            std::string key;
            if (!ParseString(key, err)) {
                --depth_;
                return false;
            }
            SkipWs();
            if (pos_ >= len_ || src_[pos_] != ':') {
                --depth_;
                err = StrFormat("Expected ':' after key '%s'", key.c_str());
                return false;
            }
            ++pos_;
            JsonValue val;
            if (!ParseValue(val, err)) {
                --depth_;
                return false;
            }
            out.Set(key, val);
            SkipWs();
            if (pos_ < len_ && src_[pos_] == ',') {
                ++pos_;
                continue;
            }
            if (pos_ < len_ && src_[pos_] == '}') {
                ++pos_;
                --depth_;
                return true;
            }
            --depth_;
            err = StrFormat("Expected ',' or '}' at byte %u", (unsigned int)pos_);
            return false;
        }
        --depth_;
        err = "Unterminated JSON object";
        return false;
    }

    const char* src_;
    size_t len_;
    size_t pos_;
    int depth_;
};

bool JsonParse(const std::string& text, JsonValue& outVal, std::string* outError) {
    std::string err;
    JsonParser parser(text.data(), text.size());
    if (!parser.ParseRoot(outVal, err)) {
        if (outError) *outError = err;
        return false;
    }
    return true;
}

} /* namespace agent */
