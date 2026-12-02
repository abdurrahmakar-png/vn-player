// Minimal JSON value with parse/dump, for tips.json, saves and settings.
#pragma once
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace mg {

class Json {
public:
    enum Type { Null, Bool, Number, String, Array, Object };

    Json() = default;
    Json(bool b) : type_(Bool), num_(b ? 1 : 0) {}
    Json(int n) : type_(Number), num_(n) {}
    Json(double n) : type_(Number), num_(n) {}
    Json(const char* s) : type_(String), str_(s) {}
    Json(std::string s) : type_(String), str_(std::move(s)) {}
    static Json array() { Json j; j.type_ = Array; return j; }
    static Json object() { Json j; j.type_ = Object; return j; }

    Type type() const { return type_; }
    bool isNull() const { return type_ == Null; }
    double num(double def = 0) const { return type_ == Number || type_ == Bool ? num_ : def; }
    int integer(int def = 0) const { return type_ == Number || type_ == Bool ? (int)num_ : def; }
    bool boolean(bool def = false) const { return type_ == Bool || type_ == Number ? num_ != 0 : def; }
    const std::string& str() const { return str_; }
    std::string str(const std::string& def) const { return type_ == String ? str_ : def; }

    // Arrays
    size_t size() const { return type_ == Array ? arr_.size() : type_ == Object ? obj_.size() : 0; }
    const Json& operator[](size_t i) const { return i < arr_.size() ? arr_[i] : nullValue(); }
    void push(Json v) { if (type_ != Array) { *this = array(); } arr_.push_back(std::move(v)); }
    const std::vector<Json>& items() const { return arr_; }

    // Objects
    const Json& operator[](const std::string& k) const {
        auto it = obj_.find(k);
        return it == obj_.end() ? nullValue() : it->second;
    }
    Json& set(const std::string& k, Json v) {
        if (type_ != Object) *this = object();
        return obj_[k] = std::move(v);
    }
    bool has(const std::string& k) const { return obj_.count(k) != 0; }
    const std::map<std::string, Json>& members() const { return obj_; }

    static Json parse(const std::string& text, std::string* error = nullptr);
    std::string dump() const;

private:
    static const Json& nullValue() { static Json n; return n; }
    void dumpTo(std::string& out) const;
    Type type_ = Null;
    double num_ = 0;
    std::string str_;
    std::vector<Json> arr_;
    std::map<std::string, Json> obj_;
};

} // namespace mg
