#include "WordleEngine.h"

#include <map>

namespace wordle {

const char* toString(LetterState s) {
    switch (s) {
        case LetterState::Correct: return "correct";
        case LetterState::Present: return "present";
        case LetterState::Absent: return "absent";
    }
    return "absent";
}

std::vector<LetterState> evaluateGuess(const std::u32string& secret, const std::u32string& guess) {
    const size_t n = guess.size();
    std::vector<LetterState> result(n, LetterState::Absent);
    if (secret.size() != n) return result;

    // Проход 1: зелёные. Оставшиеся буквы секрета считаем в "пуле".
    std::map<char32_t, int> pool;
    for (size_t i = 0; i < n; ++i) {
        if (guess[i] == secret[i]) result[i] = LetterState::Correct;
        else ++pool[secret[i]];
    }
    // Проход 2: жёлтые — только если в пуле ещё есть такая буква.
    for (size_t i = 0; i < n; ++i) {
        if (result[i] == LetterState::Correct) continue;
        auto it = pool.find(guess[i]);
        if (it != pool.end() && it->second > 0) {
            result[i] = LetterState::Present;
            --it->second;
        }
    }
    return result;
}

} // namespace wordle
