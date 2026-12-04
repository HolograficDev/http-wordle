#include "Utf8.h"

namespace wordle::utf8 {

std::u32string decode(const std::string& s, bool* ok) {
    std::u32string out;
    out.reserve(s.size());
    size_t i = 0;
    const size_t n = s.size();
    auto fail = [&]() {
        if (ok) *ok = false;
        return std::u32string();
    };
    while (i < n) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        char32_t cp = 0;
        int extra = 0;
        if (c < 0x80) { cp = c; extra = 0; }
        else if ((c >> 5) == 0x6) { cp = c & 0x1F; extra = 1; }
        else if ((c >> 4) == 0xE) { cp = c & 0x0F; extra = 2; }
        else if ((c >> 3) == 0x1E) { cp = c & 0x07; extra = 3; }
        else return fail();
        for (int k = 1; k <= extra; ++k) {
            if (i + static_cast<size_t>(k) >= n) return fail();
            const unsigned char cc = static_cast<unsigned char>(s[i + k]);
            if ((cc >> 6) != 0x2) return fail();
            cp = (cp << 6) | (cc & 0x3F);
        }
        // защита от "укороченных" кодировок и недопустимых значений
        if ((extra == 1 && cp < 0x80) || (extra == 2 && cp < 0x800) ||
            (extra == 3 && cp < 0x10000) || cp > 0x10FFFF ||
            (cp >= 0xD800 && cp <= 0xDFFF)) {
            return fail();
        }
        out.push_back(cp);
        i += static_cast<size_t>(extra) + 1;
    }
    if (ok) *ok = true;
    return out;
}

std::string encode(const std::u32string& s) {
    std::string out;
    out.reserve(s.size() * 2);
    for (char32_t cp : s) {
        if (cp < 0x80) {
            out.push_back(static_cast<char>(cp));
        } else if (cp < 0x800) {
            out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        } else if (cp < 0x10000) {
            out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        } else {
            out.push_back(static_cast<char>(0xF0 | (cp >> 18)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        }
    }
    return out;
}

char32_t toLower(char32_t c) {
    if (c >= U'A' && c <= U'Z') return c + 32;
    if (c >= 0x0410 && c <= 0x042F) return c + 32;  // А-Я -> а-я
    if (c == 0x0401) return 0x0451;                 // Ё -> ё
    return c;
}

std::u32string normalize(const std::string& s, bool* ok) {
    bool decoded = false;
    std::u32string w = decode(s, &decoded);
    if (ok) *ok = decoded;
    if (!decoded) return {};

    size_t b = 0, e = w.size();
    auto isSpace = [](char32_t c) { return c == U' ' || c == U'\t' || c == U'\r' || c == U'\n'; };
    while (b < e && isSpace(w[b])) ++b;
    while (e > b && isSpace(w[e - 1])) --e;

    std::u32string out;
    out.reserve(e - b);
    for (size_t i = b; i < e; ++i) {
        char32_t c = toLower(w[i]);
        if (c == 0x0451) c = 0x0435;  // ё -> е
        out.push_back(c);
    }
    return out;
}

} // namespace wordle::utf8
