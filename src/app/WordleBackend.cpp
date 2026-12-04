#include "WordleBackend.h"

#include "../api/ApiRoutes.h"

namespace wordle::app {

WordleBackend::WordleBackend(Config config)
    : config_(config), games_(dictionary_, config) {
    api::registerRoutes(router_, games_, kVersion);
}

size_t WordleBackend::loadDictionary(const std::string& text) {
    const size_t n = dictionary_.loadFromText(text, static_cast<size_t>(config_.wordLength));
    log("Словарь загружен: слов=" + std::to_string(n) +
        ", пропущено=" + std::to_string(dictionary_.skipped()));
    return n;
}

void WordleBackend::addCors(http::HttpResponse& r) {
    r.headers["Access-Control-Allow-Origin"] = "*";
    r.headers["Access-Control-Allow-Methods"] = "GET, POST, DELETE, OPTIONS";
    r.headers["Access-Control-Allow-Headers"] = "Content-Type";
}

http::HttpResponse WordleBackend::handle(http::HttpRequest& request) {
    ++requests_;
    http::HttpResponse response = router_.handle(request);
    addCors(response);
    log(request.method + " " + request.target + " -> " + std::to_string(response.status));
    return response;
}

http::HttpResponse WordleBackend::parseError(int status, const std::string& message) {
    ++requests_;
    http::HttpResponse response = http::HttpResponse::error(status, "bad_request", message);
    addCors(response);
    log("Некорректный запрос -> " + std::to_string(status) + " (" + message + ")");
    return response;
}

} // namespace wordle::app
