#ifndef AGENT_JSON_H
#define AGENT_JSON_H

#include "agent/vc6_compat.h"
#include <string>
#include <vector>

namespace agent {

enum JsonType {
    JSON_NULL = 0,
    JSON_BOOL,
    JSON_INT,
    JSON_DOUBLE,
    JSON_STRING,
    JSON_ARRAY,
    JSON_OBJECT
};

class JsonValue;

struct JsonMember {
    std::string key;
    JsonValue* value;
    JsonMember() : value(NULL) {}
    JsonMember(const std::string& k, JsonValue* v) : key(k), value(v) {}
};

class JsonValue {
public:
    JsonValue();
    explicit JsonValue(JsonType type);
    explicit JsonValue(bool b);
    explicit JsonValue(int n);
    explicit JsonValue(ag_int64 n);
    explicit JsonValue(double d);
    explicit JsonValue(const char* s);
    explicit JsonValue(const std::string& s);
    JsonValue(const JsonValue& other);
    JsonValue& operator=(const JsonValue& other);
    ~JsonValue();

    static JsonValue MakeObject();
    static JsonValue MakeArray();

    JsonType GetType() const { return type_; }
    bool IsNull() const { return type_ == JSON_NULL; }
    bool IsBool() const { return type_ == JSON_BOOL; }
    bool IsInt() const { return type_ == JSON_INT; }
    bool IsNumber() const { return type_ == JSON_INT || type_ == JSON_DOUBLE; }
    bool IsString() const { return type_ == JSON_STRING; }
    bool IsArray() const { return type_ == JSON_ARRAY; }
    bool IsObject() const { return type_ == JSON_OBJECT; }

    bool AsBool(bool defVal = false) const;
    ag_int64 AsInt64(ag_int64 defVal = 0) const;
    int AsInt(int defVal = 0) const;
    double AsDouble(double defVal = 0.0) const;
    const std::string& AsString() const;
    std::string AsStringOr(const std::string& defVal) const;

    /* Array operations */
    size_t Size() const;
    const JsonValue& At(size_t idx) const;
    JsonValue& AtMut(size_t idx);
    void Push(const JsonValue& v);
    void PushStr(const std::string& s);

    /* Object operations (insertion-order preserving) */
    bool HasKey(const std::string& key) const;
    const JsonValue* Find(const std::string& key) const;
    JsonValue* FindMut(const std::string& key);
    const JsonValue& Get(const std::string& key) const;
    std::string GetStr(const std::string& key, const std::string& defVal = "") const;
    int GetInt(const std::string& key, int defVal = 0) const;
    ag_int64 GetInt64(const std::string& key, ag_int64 defVal = 0) const;
    bool GetBool(const std::string& key, bool defVal = false) const;

    void Set(const std::string& key, const JsonValue& v);
    void SetStr(const std::string& key, const std::string& s);
    void SetInt(const std::string& key, int n);
    void SetInt64(const std::string& key, ag_int64 n);
    void SetBool(const std::string& key, bool b);
    void SetNull(const std::string& key);

    const std::vector<JsonMember>& Members() const { return objVal_; }

    /* Serialize to UTF-8 JSON string */
    std::string Dump(bool pretty = false, int indentSpaces = 2) const;

private:
    void ClearInternal();
    void CopyFrom(const JsonValue& other);

    JsonType type_;
    bool boolVal_;
    ag_int64 intVal_;
    double dblVal_;
    std::string strVal_;
    std::vector<JsonValue*> arrVal_;
    std::vector<JsonMember> objVal_;
};

bool JsonParse(const std::string& text, JsonValue& outVal, std::string* outError = NULL);
std::string JsonEscapeString(const std::string& s);

} /* namespace agent */

#endif /* AGENT_JSON_H */
