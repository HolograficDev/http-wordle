#include "GameService.h"

#include <cstdio>

#include "Utf8.h"

namespace wordle {

GameService::GameService(const Dictionary& dictionary, Config config)
    : dictionary_(dictionary), config_(config) {
    std::random_device rd;
    rng_.seed((static_cast<uint64_t>(rd()) << 32) ^ rd());
}

GameSnapshot GameService::snapshotOf(const Game& g) {
    GameSnapshot s;
    s.id = g.id();
    s.status = g.status();
    s.maxAttempts = g.maxAttempts();
    s.wordLength = g.wordLength();
    s.guesses = g.guesses();
    if (g.finished()) s.secret = g.secret();
    return s;
}

std::string GameService::generateId() {
    for (;;) {
        char buf[17];
        std::snprintf(buf, sizeof buf, "%016llx", static_cast<unsigned long long>(rng_()));
        std::string id(buf);
        if (games_.find(id) == games_.end()) return id;
    }
}

CreateOutcome GameService::createGame() {
    std::lock_guard<std::mutex> lock(mutex_);
    CreateOutcome out;
    if (dictionary_.empty()) { out.error = CreateError::DictionaryEmpty; return out; }
    if (static_cast<int>(games_.size()) >= config_.maxActiveGames) {
        out.error = CreateError::TooManyGames;
        return out;
    }
    const std::string id = generateId();
    auto it = games_.emplace(id, Entry{Game(id, dictionary_.randomWord(rng_), config_.maxAttempts),
                                       Clock::now()}).first;
    ++totalCreated_;
    out.game = snapshotOf(it->second.game);
    return out;
}

std::optional<GameSnapshot> GameService::getGame(const std::string& id) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = games_.find(id);
    if (it == games_.end()) return std::nullopt;
    it->second.lastActivity = Clock::now();
    return snapshotOf(it->second.game);
}

GuessOutcome GameService::submitGuess(const std::string& id, const std::string& wordUtf8) {
    std::lock_guard<std::mutex> lock(mutex_);
    GuessOutcome out;

    auto it = games_.find(id);
    if (it == games_.end()) { out.error = GuessError::GameNotFound; return out; }
    Game& game = it->second.game;
    if (game.finished()) { out.error = GuessError::GameFinished; return out; }

    bool ok = false;
    const std::u32string word = utf8::normalize(wordUtf8, &ok);
    if (!ok) { out.error = GuessError::InvalidCharacters; return out; }
    if (static_cast<int>(word.size()) != game.wordLength()) { out.error = GuessError::WrongLength; return out; }
    if (!dictionary_.contains(word)) { out.error = GuessError::NotInDictionary; return out; }

    it->second.lastActivity = Clock::now();
    game.applyGuess(word);
    if (game.status() == GameStatus::Won) ++totalWon_;
    else if (game.status() == GameStatus::Lost) ++totalLost_;

    out.game = snapshotOf(game);
    return out;
}

bool GameService::deleteGame(const std::string& id) {
    std::lock_guard<std::mutex> lock(mutex_);
    return games_.erase(id) != 0;
}

bool GameService::isValidWord(const std::string& wordUtf8) const {
    bool ok = false;
    const std::u32string w = utf8::normalize(wordUtf8, &ok);
    return ok && static_cast<int>(w.size()) == config_.wordLength && dictionary_.contains(w);
}

size_t GameService::purgeExpired(Clock::time_point now) {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto ttl = std::chrono::minutes(config_.gameTtlMinutes);
    size_t removed = 0;
    for (auto it = games_.begin(); it != games_.end();) {
        if (now - it->second.lastActivity > ttl) { it = games_.erase(it); ++removed; }
        else ++it;
    }
    return removed;
}

ServiceStats GameService::stats() const {
    std::lock_guard<std::mutex> lock(mutex_);
    ServiceStats s;
    s.activeGames = games_.size();
    s.totalCreated = totalCreated_;
    s.totalWon = totalWon_;
    s.totalLost = totalLost_;
    s.dictionarySize = dictionary_.size();
    return s;
}

} // namespace wordle
