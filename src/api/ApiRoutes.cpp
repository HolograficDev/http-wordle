#include "ApiRoutes.h"

#include "Dto.h"

namespace wordle::api {

using http::HttpRequest;
using http::HttpResponse;

namespace {

// ----- общие помощники (используются несколькими обработчиками) -----

HttpResponse gameNotFound(const std::string& id) {
    return HttpResponse::error(404, "game_not_found", "game not found: " + id);
}

// Разбирает тело запроса как JSON-объект. При ошибке заполняет errorResponse.
bool parseJsonObject(const HttpRequest& req, json::Value& out, HttpResponse& errorResponse) {
    auto parsed = json::Value::parse(req.body);
    if (!parsed || !parsed->isObject()) {
        errorResponse = HttpResponse::error(400, "invalid_json", "request body must be a JSON object");
        return false;
    }
    out = std::move(*parsed);
    return true;
}

HttpResponse toResponse(CreateError e) {
    switch (e) {
        case CreateError::DictionaryEmpty:
            return HttpResponse::error(503, "dictionary_empty", "server dictionary is empty");
        case CreateError::TooManyGames:
            return HttpResponse::error(503, "too_many_games", "too many active games, try later");
        case CreateError::None: break;
    }
    return HttpResponse::error(500, "internal_error", "unexpected state");
}

HttpResponse toResponse(GuessError e, const std::string& id) {
    switch (e) {
        case GuessError::GameNotFound: return gameNotFound(id);
        case GuessError::GameFinished:
            return HttpResponse::error(409, "game_finished", "the game is already finished");
        case GuessError::InvalidCharacters:
            return HttpResponse::error(422, "invalid_characters", "word contains invalid characters");
        case GuessError::WrongLength:
            return HttpResponse::error(422, "wrong_length", "word has wrong length");
        case GuessError::NotInDictionary:
            return HttpResponse::error(422, "not_in_dictionary", "word is not in the dictionary");
        case GuessError::None: break;
    }
    return HttpResponse::error(500, "internal_error", "unexpected state");
}

} // namespace

void registerRoutes(http::Router& router, GameService& games, const std::string& serverVersion) {
    router.add("GET", "/api/health", [serverVersion](const HttpRequest&) {
        json::Value o = json::Value::object();
        o.set("status", "ok").set("version", serverVersion);
        return HttpResponse::json(200, o);
    });

    router.add("GET", "/api/stats", [&games](const HttpRequest&) {
        return HttpResponse::json(200, toJson(games.stats()));
    });

    // Новая игра
    router.add("POST", "/api/games", [&games](const HttpRequest&) {
        const CreateOutcome out = games.createGame();
        if (out.error != CreateError::None) return toResponse(out.error);
        HttpResponse r = HttpResponse::json(201, toJson(out.game));
        r.headers["Location"] = "/api/games/" + out.game.id;
        return r;
    });

    // Состояние игры
    router.add("GET", "/api/games/:id", [&games](const HttpRequest& req) {
        const std::string& id = req.params.at("id");
        const auto game = games.getGame(id);
        if (!game) return gameNotFound(id);
        return HttpResponse::json(200, toJson(*game));
    });

    // Попытка угадать слово
    router.add("POST", "/api/games/:id/guesses", [&games](const HttpRequest& req) {
        const std::string& id = req.params.at("id");

        json::Value body;
        HttpResponse err;
        if (!parseJsonObject(req, body, err)) return err;
        const json::Value* word = body.find("word");
        if (!word || !word->isString())
            return HttpResponse::error(400, "missing_field", "field \"word\" (string) is required");

        const GuessOutcome out = games.submitGuess(id, word->asString());
        if (out.error != GuessError::None) return toResponse(out.error, id);

        json::Value result = toJson(out.game);
        result.set("lastGuess", toJson(out.game.guesses.back()));
        return HttpResponse::json(200, result);
    });

    // Завершить/удалить игру
    router.add("DELETE", "/api/games/:id", [&games](const HttpRequest& req) {
        const std::string& id = req.params.at("id");
        if (!games.deleteGame(id)) return gameNotFound(id);
        return HttpResponse::noContent();
    });

    // Проверка слова по словарю (чтобы клиент мог не тратить попытку на несуществующее слово)
    router.add("GET", "/api/words/validate", [&games](const HttpRequest& req) {
        auto it = req.query.find("word");
        if (it == req.query.end())
            return HttpResponse::error(400, "missing_parameter", "query parameter \"word\" is required");
        json::Value o = json::Value::object();
        o.set("word", it->second).set("valid", games.isValidWord(it->second));
        return HttpResponse::json(200, o);
    });
}

} // namespace wordle::api
