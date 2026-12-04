#pragma once
// Сервис игр: создание партий, приём попыток, очистка устаревших.
// Единственная точка входа в игровую логику для сетевого слоя — HTTP-обработчики
// не обращаются к Game / Dictionary напрямую.

#include <chrono>
#include <map>
#include <mutex>
#include <optional>
#include <random>
#include <string>
#include <vector>

#include "Config.h"
#include "Dictionary.h"
#include "Game.h"

namespace wordle {

// Копия состояния партии для передачи наружу. Секрет раскрывается только после окончания игры.
struct GameSnapshot {
    std::string id;
    GameStatus status = GameStatus::InProgress;
    int maxAttempts = 0;
    int wordLength = 0;
    std::vector<GuessResult> guesses;
    std::optional<std::u32string> secret;
};

enum class CreateError { None, DictionaryEmpty, TooManyGames };
enum class GuessError { None, GameNotFound, GameFinished, InvalidCharacters, WrongLength, NotInDictionary };

struct CreateOutcome {
    CreateError error = CreateError::None;
    GameSnapshot game;
};

struct GuessOutcome {
    GuessError error = GuessError::None;
    GameSnapshot game;  // заполнен, если error == None
};

struct ServiceStats {
    size_t activeGames = 0;
    size_t totalCreated = 0;
    size_t totalWon = 0;
    size_t totalLost = 0;
    size_t dictionarySize = 0;
};

class GameService {
public:
    using Clock = std::chrono::steady_clock;

    GameService(const Dictionary& dictionary, Config config);

    CreateOutcome createGame();
    std::optional<GameSnapshot> getGame(const std::string& id);
    GuessOutcome submitGuess(const std::string& id, const std::string& wordUtf8);
    bool deleteGame(const std::string& id);

    // Проверка слова по словарю (без привязки к партии).
    bool isValidWord(const std::string& wordUtf8) const;

    // Удаляет партии, к которым не обращались дольше gameTtlMinutes. Возвращает число удалённых.
    size_t purgeExpired(Clock::time_point now = Clock::now());

    ServiceStats stats() const;
    const Config& config() const { return config_; }

private:
    struct Entry {
        Game game;
        Clock::time_point lastActivity;
    };

    static GameSnapshot snapshotOf(const Game& g);
    std::string generateId();  // вызывать под мьютексом

    const Dictionary& dictionary_;
    Config config_;
    mutable std::mutex mutex_;
    std::map<std::string, Entry> games_;
    std::mt19937_64 rng_;
    size_t totalCreated_ = 0, totalWon_ = 0, totalLost_ = 0;
};

} // namespace wordle
