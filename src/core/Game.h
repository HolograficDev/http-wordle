#pragma once
// Одна партия Wordle: загаданное слово, история попыток, статус.
// Класс ничего не знает про словарь и сеть — только применяет попытки.

#include <string>
#include <vector>

#include "WordleEngine.h"

namespace wordle {

enum class GameStatus { InProgress, Won, Lost };

const char* toString(GameStatus s);  // "in_progress" / "won" / "lost"

struct GuessResult {
    std::u32string word;
    std::vector<LetterState> letters;
};

class Game {
public:
    Game(std::string id, std::u32string secret, int maxAttempts);

    const std::string& id() const { return id_; }
    GameStatus status() const { return status_; }
    bool finished() const { return status_ != GameStatus::InProgress; }
    int maxAttempts() const { return maxAttempts_; }
    int attemptsUsed() const { return static_cast<int>(guesses_.size()); }
    int wordLength() const { return static_cast<int>(secret_.size()); }
    const std::u32string& secret() const { return secret_; }
    const std::vector<GuessResult>& guesses() const { return guesses_; }

    // Применяет попытку и обновляет статус. Вызывать только если !finished()
    // и длина попытки равна длине секрета (это проверяет GameService).
    const GuessResult& applyGuess(const std::u32string& guess);

private:
    std::string id_;
    std::u32string secret_;
    int maxAttempts_;
    GameStatus status_ = GameStatus::InProgress;
    std::vector<GuessResult> guesses_;
};

} // namespace wordle
