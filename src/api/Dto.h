#pragma once
// Преобразование игровых структур в JSON. Формат описан в docs/API.md (будет сгенерирован отдельно).
// Все ответы API собираются только через эти функции — формат меняется в одном месте.

#include "../core/GameService.h"
#include "../core/Json.h"

namespace wordle::api {

json::Value toJson(const GuessResult& g);
json::Value toJson(const GameSnapshot& g);
json::Value toJson(const ServiceStats& s);

} // namespace wordle::api
