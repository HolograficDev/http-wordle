#include "Game.h"

namespace wordle {

const char* toString(GameStatus s) {
    switch (s) {
        case GameStatus::InProgress: return "in_progress";
        case GameStatus::Won: return "won";
        case GameStatus::Lost: return "lost";
    }
    return "in_progress";
}

Game::Game(std::string id, std::u32string secret, int maxAttempts)
    : id_(std::move(id)), secret_(std::move(secret)), maxAttempts_(maxAttempts) {}

const GuessResult& Game::applyGuess(const std::u32string& guess) {
    GuessResult r;
    r.word = guess;
    r.letters = evaluateGuess(secret_, guess);
    guesses_.push_back(std::move(r));

    if (guess == secret_) status_ = GameStatus::Won;
    else if (attemptsUsed() >= maxAttempts_) status_ = GameStatus::Lost;
    return guesses_.back();
}

} // namespace wordle
