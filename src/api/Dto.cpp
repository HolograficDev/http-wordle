#include "Dto.h"

#include "../core/Utf8.h"

namespace wordle::api {

json::Value toJson(const GuessResult& g) {
    json::Value letters = json::Value::array();
    for (LetterState s : g.letters) letters.push(toString(s));

    json::Value o = json::Value::object();
    o.set("word", utf8::encode(g.word));
    o.set("result", std::move(letters));
    return o;
}

json::Value toJson(const GameSnapshot& g) {
    json::Value guesses = json::Value::array();
    for (const GuessResult& r : g.guesses) guesses.push(toJson(r));

    json::Value o = json::Value::object();
    o.set("id", g.id);
    o.set("status", toString(g.status));
    o.set("wordLength", g.wordLength);
    o.set("maxAttempts", g.maxAttempts);
    o.set("attemptsUsed", static_cast<int>(g.guesses.size()));
    o.set("attemptsLeft", g.maxAttempts - static_cast<int>(g.guesses.size()));
    o.set("guesses", std::move(guesses));
    // secret присутствует (строкой) только когда игра окончена, иначе null
    if (g.secret) o.set("secret", utf8::encode(*g.secret));
    else o.set("secret", json::Value());
    return o;
}

json::Value toJson(const ServiceStats& s) {
    json::Value o = json::Value::object();
    o.set("activeGames", s.activeGames);
    o.set("totalCreated", s.totalCreated);
    o.set("totalWon", s.totalWon);
    o.set("totalLost", s.totalLost);
    o.set("dictionarySize", s.dictionarySize);
    return o;
}

} // namespace wordle::api
