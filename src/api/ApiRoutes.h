#pragma once
// Регистрация всех HTTP-эндпоинтов Wordle. Чтобы добавить новый эндпоинт,
// достаточно дописать одну строку router.add(...) и небольшую функцию-обработчик.

#include <string>

#include "../core/GameService.h"
#include "../http/Router.h"

namespace wordle::api {

void registerRoutes(http::Router& router, GameService& games, const std::string& serverVersion);

} // namespace wordle::api
