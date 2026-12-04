#pragma once
// Структуры HTTP-запроса и ответа. Никакого Qt — только стандартная библиотека.

#include <map>
#include <string>

#include "../core/Json.h"

namespace wordle::http {

struct HttpRequest {
    std::string method;                              // "GET", "POST", ...
    std::string target;                              // как пришло: "/api/words/validate?word=%D0%BA"
    std::string path;                                // "/api/words/validate"
    std::map<std::string, std::string> query;        // раскодированные параметры строки запроса
    std::map<std::string, std::string> headers;      // ключи в нижнем регистре
    std::map<std::string, std::string> params;       // параметры маршрута (:id), заполняет Router
    std::string body;
    std::string version;                             // "HTTP/1.1"

    // Нужно ли держать соединение открытым после ответа.
    bool keepAlive() const;
    const std::string* header(const std::string& lowerName) const;
};

struct HttpResponse {
    int status = 200;
    std::map<std::string, std::string> headers;
    std::string body;

    // Фабрики — единственный способ собирать ответы, чтобы не дублировать код.
    static HttpResponse json(int status, const json::Value& value);
    static HttpResponse error(int status, const std::string& code, const std::string& message);
    static HttpResponse noContent();

    static const char* reasonPhrase(int status);

    // Готовые к отправке байты: строка статуса, заголовки, тело.
    std::string serialize(bool keepAlive) const;
};

// Раскодирование %XX и '+' (в строке запроса). Некорректные последовательности остаются как есть.
std::string urlDecode(const std::string& s, bool plusAsSpace = true);
std::string toLowerAscii(std::string s);

} // namespace wordle::http
