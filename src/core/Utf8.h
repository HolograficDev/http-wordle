#pragma once
// Работа с UTF-8: русские буквы занимают 2 байта, поэтому слова
// внутри сервера хранятся как std::u32string (1 символ = 1 элемент).

#include <string>

namespace wordle::utf8 {

// UTF-8 -> UTF-32. Если строка некорректна, *ok = false и возвращается пустая строка.
std::u32string decode(const std::string& s, bool* ok = nullptr);

// UTF-32 -> UTF-8.
std::string encode(const std::u32string& s);

// Нижний регистр для латиницы и кириллицы.
char32_t toLower(char32_t c);

// decode + обрезка пробелов + нижний регистр + замена ё -> е.
std::u32string normalize(const std::string& s, bool* ok = nullptr);

} // namespace wordle::utf8
