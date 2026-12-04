#pragma once
// Маршрутизатор: связывает "метод + шаблон пути" с функцией-обработчиком.
// Шаблон: "/api/games/:id/guesses" — сегмент с двоеточием попадает в request.params["id"].

#include <functional>
#include <string>
#include <vector>

#include "HttpMessage.h"

namespace wordle::http {

using Handler = std::function<HttpResponse(const HttpRequest&)>;

class Router {
public:
    void add(const std::string& method, const std::string& pattern, Handler handler);

    // Находит обработчик и вызывает его.
    //   путь не найден              -> 404
    //   путь есть, метода нет       -> 405 + заголовок Allow
    //   OPTIONS на существующий путь -> 204 + Allow
    //   исключение в обработчике    -> 500
    HttpResponse handle(HttpRequest& request) const;

private:
    struct Route {
        std::string method;
        std::vector<std::string> segments;
        Handler handler;
    };

    static std::vector<std::string> split(const std::string& path);
    static bool match(const Route& route, const std::vector<std::string>& pathSegments,
                      std::map<std::string, std::string>& params);

    std::vector<Route> routes_;
};

} // namespace wordle::http
