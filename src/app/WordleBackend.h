#pragma once
// Склейка всех модулей без Qt: словарь + игровой сервис + маршрутизатор.
// Qt-слой (TcpHttpServer) знает только про этот класс: передал HttpRequest — получил HttpResponse.
// Благодаря этому весь сервер можно тестировать без сети и без Qt.

#include <functional>
#include <string>

#include "../core/Config.h"
#include "../core/Dictionary.h"
#include "../core/GameService.h"
#include "../http/Router.h"

namespace wordle::app {

class WordleBackend {
public:
    static constexpr const char* kVersion = "1.0.0";
    using LogFn = std::function<void(const std::string&)>;

    explicit WordleBackend(Config config = Config());
    WordleBackend(const WordleBackend&) = delete;
    WordleBackend& operator=(const WordleBackend&) = delete;

    // Загрузка словаря из текста (содержимое words.txt). Возвращает число принятых слов.
    size_t loadDictionary(const std::string& text);
    bool ready() const { return !dictionary_.empty(); }
    const Dictionary& dictionary() const { return dictionary_; }

    // Обработка запроса: маршрутизация + CORS-заголовки + журнал.
    http::HttpResponse handle(http::HttpRequest& request);

    // Ответ на запрос, который не удалось разобрать (400/413/431/...). Тоже с CORS.
    http::HttpResponse parseError(int status, const std::string& message);

    GameService& games() { return games_; }
    size_t requestsHandled() const { return requests_; }
    void setLogger(LogFn logger) { logger_ = std::move(logger); }

private:
    void log(const std::string& line) const { if (logger_) logger_(line); }
    static void addCors(http::HttpResponse& response);

    Config config_;
    Dictionary dictionary_;    // объявлен раньше games_: games_ хранит ссылку на него
    GameService games_;
    http::Router router_;
    size_t requests_ = 0;
    LogFn logger_;
};

} // namespace wordle::app
