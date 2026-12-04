#include "Dictionary.h"

#include <fstream>
#include <sstream>

#include "Utf8.h"

namespace wordle {

size_t Dictionary::loadFromText(const std::string& text, size_t wordLength) {
    words_.clear();
    set_.clear();
    wordLength_ = wordLength;
    skipped_ = 0;

    std::istringstream in(text);
    std::string line;
    bool first = true;
    while (std::getline(in, line)) {
        // убираем BOM в начале файла
        if (first && line.size() >= 3 && line.compare(0, 3, "\xEF\xBB\xBF") == 0) line.erase(0, 3);
        first = false;

        bool ok = false;
        const std::u32string w = utf8::normalize(line, &ok);
        if (ok && w.empty()) continue;                   // пустая строка
        if (ok && w[0] == U'#') continue;                // комментарий
        if (!ok || w.size() != wordLength) { ++skipped_; continue; }

        bool letters = true;
        for (char32_t c : w) {
            const bool latin = (c >= U'a' && c <= U'z');
            const bool cyr = (c >= 0x0430 && c <= 0x044F);
            if (!latin && !cyr) { letters = false; break; }
        }
        if (!letters) { ++skipped_; continue; }

        if (set_.insert(w).second) words_.push_back(w);  // дубликаты игнорируются
    }
    return words_.size();
}

size_t Dictionary::loadFromFile(const std::string& path, size_t wordLength, std::string* error) {
    std::ifstream f(path, std::ios::binary);
    if (!f) {
        if (error) *error = "cannot open file: " + path;
        return 0;
    }
    std::ostringstream ss;
    ss << f.rdbuf();
    return loadFromText(ss.str(), wordLength);
}

const std::u32string& Dictionary::randomWord(std::mt19937_64& rng) const {
    std::uniform_int_distribution<size_t> dist(0, words_.size() - 1);
    return words_[dist(rng)];
}

} // namespace wordle
