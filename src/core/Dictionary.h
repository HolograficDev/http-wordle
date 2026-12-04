#pragma once
// Словарь допустимых слов. Из него же выбирается загаданное слово.
// Формат файла: одно слово на строку, UTF-8. Строки, начинающиеся с '#', — комментарии.

#include <random>
#include <string>
#include <unordered_set>
#include <vector>

namespace wordle {

class Dictionary {
public:
    // Загружает слова из текста. Слова неподходящей длины или с мусором пропускаются.
    // Возвращает количество принятых слов.
    size_t loadFromText(const std::string& text, size_t wordLength);

    // Читает файл целиком и вызывает loadFromText. При ошибке чтения возвращает 0 и заполняет error.
    size_t loadFromFile(const std::string& path, size_t wordLength, std::string* error = nullptr);

    bool contains(const std::u32string& word) const { return set_.count(word) != 0; }
    size_t size() const { return words_.size(); }
    size_t wordLength() const { return wordLength_; }
    size_t skipped() const { return skipped_; }
    bool empty() const { return words_.empty(); }

    // Случайное слово. Словарь не должен быть пустым.
    const std::u32string& randomWord(std::mt19937_64& rng) const;

private:
    std::vector<std::u32string> words_;
    std::unordered_set<std::u32string> set_;
    size_t wordLength_ = 0;
    size_t skipped_ = 0;
};

} // namespace wordle
