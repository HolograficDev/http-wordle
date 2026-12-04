#pragma once
// Чистая логика оценки слова — без состояния, без сети, без Qt.

#include <string>
#include <vector>

namespace wordle {

enum class LetterState {
    Absent,   // буквы нет в слове (серая)
    Present,  // буква есть, но на другом месте (жёлтая)
    Correct   // буква на своём месте (зелёная)
};

// Имя состояния для передачи по сети: "absent" / "present" / "correct".
const char* toString(LetterState s);

// Сравнивает попытку с загаданным словом. Длины должны совпадать.
// Учитывает повторяющиеся буквы так же, как оригинальный Wordle:
// сначала отмечаются зелёные, затем жёлтые — только пока остались неиспользованные буквы.
std::vector<LetterState> evaluateGuess(const std::u32string& secret, const std::u32string& guess);

} // namespace wordle
