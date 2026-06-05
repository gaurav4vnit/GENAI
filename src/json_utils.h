#pragma once

#include <cctype>
#include <map>
#include <stdexcept>
#include <string>
#include <variant>
#include <vector>

namespace json {

class JsonValue {
public:
    enum class Type { Null, Bool, Number, String, Array, Object };

    JsonValue() = default;
    explicit JsonValue(bool value) : type_(Type::Bool), bool_value_(value) {}
    explicit JsonValue(double value) : type_(Type::Number), number_value_(value) {}
    explicit JsonValue(std::string value) : type_(Type::String), string_value_(std::move(value)) {}

    bool is_null() const noexcept { return type_ == Type::Null; }
    bool is_bool() const noexcept { return type_ == Type::Bool; }
    bool is_number() const noexcept { return type_ == Type::Number; }
    bool is_string() const noexcept { return type_ == Type::String; }
    bool is_array() const noexcept { return type_ == Type::Array; }
    bool is_object() const noexcept { return type_ == Type::Object; }

    bool as_bool() const {
        if (!is_bool()) {
            throw std::runtime_error("JSON value is not a bool");
        }
        return bool_value_;
    }

    double as_number() const {
        if (!is_number()) {
            throw std::runtime_error("JSON value is not a number");
        }
        return number_value_;
    }

    const std::string& as_string() const {
        if (!is_string()) {
            throw std::runtime_error("JSON value is not a string");
        }
        return string_value_;
    }

    const std::vector<JsonValue>& as_array() const {
        if (!is_array()) {
            throw std::runtime_error("JSON value is not an array");
        }
        return array_value_;
    }

    const std::map<std::string, JsonValue>& as_object() const {
        if (!is_object()) {
            throw std::runtime_error("JSON value is not an object");
        }
        return object_value_;
    }

    const JsonValue& operator[](const std::string& key) const {
        if (!is_object()) {
            throw std::runtime_error("JSON value is not an object");
        }
        auto it = object_value_.find(key);
        if (it == object_value_.end()) {
            static const JsonValue null_value;
            return null_value;
        }
        return it->second;
    }

    const JsonValue& operator[](std::size_t index) const {
        if (!is_array()) {
            throw std::runtime_error("JSON value is not an array");
        }
        return array_value_.at(index);
    }

    std::optional<std::string> get_string(const std::string& key) const {
        if (!is_object()) {
            return std::nullopt;
        }
        auto it = object_value_.find(key);
        if (it == object_value_.end() || !it->second.is_string()) {
            return std::nullopt;
        }
        return it->second.string_value_;
    }

    std::optional<double> get_number(const std::string& key) const {
        if (!is_object()) {
            return std::nullopt;
        }
        auto it = object_value_.find(key);
        if (it == object_value_.end()) {
            return std::nullopt;
        }
        if (it->second.is_number()) {
            return it->second.number_value_;
        }
        if (it->second.is_string()) {
            try {
                return std::stod(it->second.string_value_);
            } catch (...) {
                return std::nullopt;
            }
        }
        return std::nullopt;
    }

    std::optional<bool> get_bool(const std::string& key) const {
        if (!is_object()) {
            return std::nullopt;
        }
        auto it = object_value_.find(key);
        if (it == object_value_.end() || !it->second.is_bool()) {
            return std::nullopt;
        }
        return it->second.bool_value_;
    }

    static JsonValue parse(const std::string& text);

private:
    Type type_ = Type::Null;
    std::string string_value_;
    double number_value_ = 0.0;
    bool bool_value_ = false;
    std::vector<JsonValue> array_value_;
    std::map<std::string, JsonValue> object_value_;

    static void skipWhitespace(const std::string& text, std::size_t& pos);
    static JsonValue parseValue(const std::string& text, std::size_t& pos);
    static JsonValue parseObject(const std::string& text, std::size_t& pos);
    static JsonValue parseArray(const std::string& text, std::size_t& pos);
    static JsonValue parseString(const std::string& text, std::size_t& pos);
    static JsonValue parseNumber(const std::string& text, std::size_t& pos);
    static JsonValue parseLiteral(const std::string& text, std::size_t& pos, const std::string& token, JsonValue::Type type, double number = 0.0, bool boolean = false);
};

inline void JsonValue::skipWhitespace(const std::string& text, std::size_t& pos) {
    while (pos < text.size() && std::isspace(static_cast<unsigned char>(text[pos]))) {
        ++pos;
    }
}

inline JsonValue JsonValue::parse(const std::string& text) {
    std::size_t pos = 0;
    JsonValue value = parseValue(text, pos);
    skipWhitespace(text, pos);
    if (pos != text.size()) {
        throw std::runtime_error("Invalid JSON text: trailing garbage");
    }
    return value;
}

inline JsonValue JsonValue::parseValue(const std::string& text, std::size_t& pos) {
    skipWhitespace(text, pos);
    if (pos >= text.size()) {
        throw std::runtime_error("Unexpected end of JSON text");
    }

    char c = text[pos];
    if (c == '{') {
        return parseObject(text, pos);
    }
    if (c == '[') {
        return parseArray(text, pos);
    }
    if (c == '"') {
        return parseString(text, pos);
    }
    if (c == '-' || std::isdigit(static_cast<unsigned char>(c))) {
        return parseNumber(text, pos);
    }
    if (c == 't') {
        return parseLiteral(text, pos, "true", Type::Bool, 0.0, true);
    }
    if (c == 'f') {
        return parseLiteral(text, pos, "false", Type::Bool, 0.0, false);
    }
    if (c == 'n') {
        return parseLiteral(text, pos, "null", Type::Null);
    }

    throw std::runtime_error(std::string("Unexpected JSON token: ") + c);
}

inline JsonValue JsonValue::parseObject(const std::string& text, std::size_t& pos) {
    JsonValue result;
    result.type_ = Type::Object;
    ++pos;
    skipWhitespace(text, pos);
    if (pos < text.size() && text[pos] == '}') {
        ++pos;
        return result;
    }

    while (true) {
        skipWhitespace(text, pos);
        if (pos >= text.size() || text[pos] != '"') {
            throw std::runtime_error("Expected string key in JSON object");
        }
        JsonValue key = parseString(text, pos);
        skipWhitespace(text, pos);
        if (pos >= text.size() || text[pos] != ':') {
            throw std::runtime_error("Expected ':' after key in JSON object");
        }
        ++pos;
        JsonValue value = parseValue(text, pos);
        result.object_value_.emplace(key.string_value_, std::move(value));
        skipWhitespace(text, pos);
        if (pos >= text.size()) {
            throw std::runtime_error("Unexpected end of JSON object");
        }
        if (text[pos] == '}') {
            ++pos;
            break;
        }
        if (text[pos] != ',') {
            throw std::runtime_error("Expected ',' between JSON object entries");
        }
        ++pos;
    }

    return result;
}

inline JsonValue JsonValue::parseArray(const std::string& text, std::size_t& pos) {
    JsonValue result;
    result.type_ = Type::Array;
    ++pos;
    skipWhitespace(text, pos);
    if (pos < text.size() && text[pos] == ']') {
        ++pos;
        return result;
    }

    while (true) {
        JsonValue value = parseValue(text, pos);
        result.array_value_.push_back(std::move(value));
        skipWhitespace(text, pos);
        if (pos >= text.size()) {
            throw std::runtime_error("Unexpected end of JSON array");
        }
        if (text[pos] == ']') {
            ++pos;
            break;
        }
        if (text[pos] != ',') {
            throw std::runtime_error("Expected ',' between JSON array entries");
        }
        ++pos;
    }

    return result;
}

inline JsonValue JsonValue::parseString(const std::string& text, std::size_t& pos) {
    JsonValue result;
    result.type_ = Type::String;
    ++pos;
    std::string value;
    while (pos < text.size()) {
        char c = text[pos++];
        if (c == '"') {
            result.string_value_ = std::move(value);
            return result;
        }
        if (c == '\\') {
            if (pos >= text.size()) {
                throw std::runtime_error("Invalid escape sequence in JSON string");
            }
            char escaped = text[pos++];
            switch (escaped) {
                case '"': value.push_back('"'); break;
                case '\\': value.push_back('\\'); break;
                case '/': value.push_back('/'); break;
                case 'b': value.push_back('\b'); break;
                case 'f': value.push_back('\f'); break;
                case 'n': value.push_back('\n'); break;
                case 'r': value.push_back('\r'); break;
                case 't': value.push_back('\t'); break;
                default:
                    throw std::runtime_error("Unsupported escape sequence in JSON string");
            }
            continue;
        }
        value.push_back(c);
    }
    throw std::runtime_error("Unterminated JSON string");
}

inline JsonValue JsonValue::parseNumber(const std::string& text, std::size_t& pos) {
    std::size_t start = pos;
    if (text[pos] == '-') {
        ++pos;
    }
    while (pos < text.size() && std::isdigit(static_cast<unsigned char>(text[pos]))) {
        ++pos;
    }
    if (pos < text.size() && text[pos] == '.') {
        ++pos;
        while (pos < text.size() && std::isdigit(static_cast<unsigned char>(text[pos]))) {
            ++pos;
        }
    }
    if (pos < text.size() && (text[pos] == 'e' || text[pos] == 'E')) {
        ++pos;
        if (pos < text.size() && (text[pos] == '+' || text[pos] == '-')) {
            ++pos;
        }
        while (pos < text.size() && std::isdigit(static_cast<unsigned char>(text[pos]))) {
            ++pos;
        }
    }
    std::string number = text.substr(start, pos - start);
    JsonValue result;
    result.type_ = Type::Number;
    result.number_value_ = std::stod(number);
    return result;
}

inline JsonValue JsonValue::parseLiteral(const std::string& text, std::size_t& pos, const std::string& token, JsonValue::Type type, double number, bool boolean) {
    if (text.compare(pos, token.size(), token) != 0) {
        throw std::runtime_error("Invalid JSON literal: " + token);
    }
    pos += token.size();
    JsonValue result;
    result.type_ = type;
    if (type == Type::Bool) {
        result.bool_value_ = boolean;
    } else if (type == Type::Number) {
        result.number_value_ = number;
    }
    return result;
}

inline std::string escapeString(const std::string& value) {
    std::string result;
    result.reserve(value.size() + 10);
    for (char c : value) {
        switch (c) {
            case '"': result += "\\\""; break;
            case '\\': result += "\\\\"; break;
            case '\b': result += "\\b"; break;
            case '\f': result += "\\f"; break;
            case '\n': result += "\\n"; break;
            case '\r': result += "\\r"; break;
            case '\t': result += "\\t"; break;
            default:
                if (static_cast<unsigned char>(c) < 0x20) {
                    char buffer[8];
                    std::snprintf(buffer, sizeof(buffer), "\\u%04x", static_cast<unsigned char>(c));
                    result += buffer;
                } else {
                    result.push_back(c);
                }
                break;
        }
    }
    return result;
}

} // namespace json
