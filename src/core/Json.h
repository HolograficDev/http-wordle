#pragma once
// Минимальный JSON без внешних библиотек: сборка, разбор, сериализация.
// Нужен и для формирования ответов, и для разбора тел запросов.

#include <optional>
#include <string>
#include <type_traits>
#include <vector>

namespace wordle::json {

class Value {
public:
    enum class Type { Null, Bool, Number, String, Array, Object };

    Value() = default;                                   // null
    Value(bool b) : type_(Type::Bool), bool_(b) {}
    Value(const char* s) : type_(Type::String), str_(s) {}
    Value(std::string s) : type_(Type::String), str_(std::move(s)) {}
    template <typename T,
              typename = std::enable_if_t<std::is_arithmetic_v<T> && !std::is_same_v<T, bool>>>
    Value(T n) : type_(Type::Number), num_(static_cast<double>(n)) {}

    static Value array();
    static Value object();

    Type type() const { return type_; }
    bool isNull() const { return type_ == Type::Null; }
    bool isString() const { return type_ == Type::String; }
    bool isNumber() const { return type_ == Type::Number; }
    bool isBool() const { return type_ == Type::Bool; }
    bool isArray() const { return type_ == Type::Array; }
    bool isObject() const { return type_ == Type::Object; }

    // Заполнение. set() работает для объекта, push() — для массива.
    Value& set(const std::string& key, Value v);
    Value& push(Value v);

    // Чтение. find() возвращает nullptr, если ключа нет или это не объект.
    const Value* find(const std::string& key) const;
    const std::vector<Value>& items() const { return values_; }

    const std::string& asString() const { return str_; }
    double asNumber() const { return num_; }
    bool asBool() const { return bool_; }

    std::string dump() const;
    static std::optional<Value> parse(const std::string& text);

private:
    void dumpTo(std::string& out) const;

    Type type_ = Type::Null;
    bool bool_ = false;
    double num_ = 0;
    std::string str_;
    std::vector<std::string> keys_;   // только для объекта
    std::vector<Value> values_;       // элементы массива / значения объекта
};

} // namespace wordle::json
