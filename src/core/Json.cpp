#include "Json.h"

#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "Utf8.h"

namespace wordle::json {

Value Value::array() {
    Value v;
    v.type_ = Type::Array;
    return v;
}

Value Value::object() {
    Value v;
    v.type_ = Type::Object;
    return v;
}

Value& Value::set(const std::string& key, Value v) {
    if (type_ != Type::Object) *this = Value::object();
    for (size_t i = 0; i < keys_.size(); ++i) {
        if (keys_[i] == key) {
            values_[i] = std::move(v);
            return *this;
        }
    }
    keys_.push_back(key);
    values_.push_back(std::move(v));
    return *this;
}

Value& Value::push(Value v) {
    if (type_ != Type::Array) *this = Value::array();
    values_.push_back(std::move(v));
    return *this;
}

const Value* Value::find(const std::string& key) const {
    if (type_ != Type::Object) return nullptr;
    for (size_t i = 0; i < keys_.size(); ++i)
        if (keys_[i] == key) return &values_[i];
    return nullptr;
}

// ---------- сериализация ----------

static void escapeTo(const std::string& s, std::string& out) {
    out.push_back('"');
    for (unsigned char c : s) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) {
                    char buf[8];
                    std::snprintf(buf, sizeof buf, "\\u%04x", c);
                    out += buf;
                } else {
                    out.push_back(static_cast<char>(c));  // UTF-8 передаём как есть
                }
        }
    }
    out.push_back('"');
}

void Value::dumpTo(std::string& out) const {
    switch (type_) {
        case Type::Null: out += "null"; break;
        case Type::Bool: out += bool_ ? "true" : "false"; break;
        case Type::Number: {
            char buf[64];
            if (std::floor(num_) == num_ && std::fabs(num_) < 1e15)
                std::snprintf(buf, sizeof buf, "%lld", static_cast<long long>(num_));
            else
                std::snprintf(buf, sizeof buf, "%.15g", num_);
            out += buf;
            break;
        }
        case Type::String: escapeTo(str_, out); break;
        case Type::Array:
            out.push_back('[');
            for (size_t i = 0; i < values_.size(); ++i) {
                if (i) out.push_back(',');
                values_[i].dumpTo(out);
            }
            out.push_back(']');
            break;
        case Type::Object:
            out.push_back('{');
            for (size_t i = 0; i < values_.size(); ++i) {
                if (i) out.push_back(',');
                escapeTo(keys_[i], out);
                out.push_back(':');
                values_[i].dumpTo(out);
            }
            out.push_back('}');
            break;
    }
}

std::string Value::dump() const {
    std::string out;
    dumpTo(out);
    return out;
}

// ---------- разбор ----------

namespace {

class Parser {
public:
    explicit Parser(const std::string& text) : s_(text) {}

    std::optional<Value> run() {
        skipWs();
        auto v = parseValue();
        if (!v) return std::nullopt;
        skipWs();
        if (i_ != s_.size()) return std::nullopt;  // мусор после значения
        return v;
    }

private:
    static constexpr int kMaxDepth = 32;
    const std::string& s_;
    size_t i_ = 0;
    int depth_ = 0;

    bool eof() const { return i_ >= s_.size(); }
    void skipWs() {
        while (!eof() && (s_[i_] == ' ' || s_[i_] == '\t' || s_[i_] == '\n' || s_[i_] == '\r')) ++i_;
    }

    std::optional<Value> literal(const char* word, Value v) {
        const std::string w(word);
        if (s_.compare(i_, w.size(), w) != 0) return std::nullopt;
        i_ += w.size();
        return v;
    }

    std::optional<Value> parseValue() {
        if (eof()) return std::nullopt;
        const char c = s_[i_];
        if (c == '{') return parseObject();
        if (c == '[') return parseArray();
        if (c == '"') {
            auto str = parseString();
            if (!str) return std::nullopt;
            return Value(std::move(*str));
        }
        if (c == 't') return literal("true", Value(true));
        if (c == 'f') return literal("false", Value(false));
        if (c == 'n') return literal("null", Value());
        return parseNumber();
    }

    std::optional<Value> parseNumber() {
        const size_t start = i_;
        while (!eof() && (std::isdigit(static_cast<unsigned char>(s_[i_])) || s_[i_] == '-' ||
                          s_[i_] == '+' || s_[i_] == '.' || s_[i_] == 'e' || s_[i_] == 'E'))
            ++i_;
        if (start == i_) return std::nullopt;
        const std::string tok = s_.substr(start, i_ - start);
        char* end = nullptr;
        const double d = std::strtod(tok.c_str(), &end);
        if (end != tok.c_str() + tok.size()) return std::nullopt;
        return Value(d);
    }

    static int hexVal(char c) {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    }

    bool parseHex4(char32_t& out) {
        if (i_ + 4 > s_.size()) return false;
        char32_t v = 0;
        for (int k = 0; k < 4; ++k) {
            const int h = hexVal(s_[i_ + k]);
            if (h < 0) return false;
            v = (v << 4) | static_cast<char32_t>(h);
        }
        i_ += 4;
        out = v;
        return true;
    }

    std::optional<std::string> parseString() {
        ++i_;  // открывающая кавычка
        std::string out;
        while (!eof()) {
            const char c = s_[i_++];
            if (c == '"') return out;
            if (static_cast<unsigned char>(c) < 0x20) return std::nullopt;
            if (c != '\\') { out.push_back(c); continue; }
            if (eof()) return std::nullopt;
            const char e = s_[i_++];
            switch (e) {
                case '"': out.push_back('"'); break;
                case '\\': out.push_back('\\'); break;
                case '/': out.push_back('/'); break;
                case 'b': out.push_back('\b'); break;
                case 'f': out.push_back('\f'); break;
                case 'n': out.push_back('\n'); break;
                case 'r': out.push_back('\r'); break;
                case 't': out.push_back('\t'); break;
                case 'u': {
                    char32_t cp = 0;
                    if (!parseHex4(cp)) return std::nullopt;
                    if (cp >= 0xD800 && cp <= 0xDBFF) {  // суррогатная пара
                        if (i_ + 2 > s_.size() || s_[i_] != '\\' || s_[i_ + 1] != 'u') return std::nullopt;
                        i_ += 2;
                        char32_t lo = 0;
                        if (!parseHex4(lo) || lo < 0xDC00 || lo > 0xDFFF) return std::nullopt;
                        cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                    } else if (cp >= 0xDC00 && cp <= 0xDFFF) {
                        return std::nullopt;
                    }
                    out += utf8::encode(std::u32string(1, cp));
                    break;
                }
                default: return std::nullopt;
            }
        }
        return std::nullopt;  // строка не закрыта
    }

    std::optional<Value> parseArray() {
        if (++depth_ > kMaxDepth) return std::nullopt;
        ++i_;  // [
        Value arr = Value::array();
        skipWs();
        if (!eof() && s_[i_] == ']') { ++i_; --depth_; return arr; }
        while (true) {
            skipWs();
            auto v = parseValue();
            if (!v) return std::nullopt;
            arr.push(std::move(*v));
            skipWs();
            if (eof()) return std::nullopt;
            if (s_[i_] == ',') { ++i_; continue; }
            if (s_[i_] == ']') { ++i_; break; }
            return std::nullopt;
        }
        --depth_;
        return arr;
    }

    std::optional<Value> parseObject() {
        if (++depth_ > kMaxDepth) return std::nullopt;
        ++i_;  // {
        Value obj = Value::object();
        skipWs();
        if (!eof() && s_[i_] == '}') { ++i_; --depth_; return obj; }
        while (true) {
            skipWs();
            if (eof() || s_[i_] != '"') return std::nullopt;
            auto key = parseString();
            if (!key) return std::nullopt;
            skipWs();
            if (eof() || s_[i_] != ':') return std::nullopt;
            ++i_;
            skipWs();
            auto v = parseValue();
            if (!v) return std::nullopt;
            obj.set(*key, std::move(*v));
            skipWs();
            if (eof()) return std::nullopt;
            if (s_[i_] == ',') { ++i_; continue; }
            if (s_[i_] == '}') { ++i_; break; }
            return std::nullopt;
        }
        --depth_;
        return obj;
    }
};

} // namespace

std::optional<Value> Value::parse(const std::string& text) {
    return Parser(text).run();
}

} // namespace wordle::json
