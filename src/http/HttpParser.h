#pragma once
// Инкрементальный разбор HTTP/1.1-запросов из потока байт TCP.
// TCP не гарантирует, что запрос придёт одним куском, поэтому парсер копит данные
// и сообщает, когда запрос собран целиком. Поддерживает keep-alive (несколько запросов подряд).

#include <string>

#include "HttpMessage.h"

namespace wordle::http {

class HttpParser {
public:
    enum class State { NeedMore, Complete, Error };

    struct Limits {
        size_t maxHeaderBytes = 16 * 1024;
        size_t maxBodyBytes = 64 * 1024;
        size_t maxHeaderCount = 100;
    };

    HttpParser() = default;
    explicit HttpParser(Limits limits) : limits_(limits) {}

    // Добавляет байты и пытается разобрать запрос.
    State feed(const char* data, size_t len);
    State feed(const std::string& data) { return feed(data.data(), data.size()); }

    // Пытается разобрать уже накопленные байты (после takeRequest могла остаться часть следующего запроса).
    State poll();

    // Забирает готовый запрос и сбрасывает состояние для следующего.
    HttpRequest takeRequest();

    // При State::Error: какой HTTP-статус вернуть клиенту и почему.
    int errorStatus() const { return errorStatus_; }
    const std::string& errorMessage() const { return errorMessage_; }

private:
    State fail(int status, const std::string& message);
    bool parseHead(const std::string& head);

    Limits limits_;
    std::string buffer_;
    HttpRequest request_;
    bool headParsed_ = false;
    size_t bodyStart_ = 0;
    size_t contentLength_ = 0;
    State state_ = State::NeedMore;
    int errorStatus_ = 0;
    std::string errorMessage_;
};

} // namespace wordle::http
