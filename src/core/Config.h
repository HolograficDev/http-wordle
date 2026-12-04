#pragma once
// Настройки игры. Единое место, чтобы не раскидывать "магические числа" по коду.

namespace wordle {

struct Config {
    int wordLength = 5;          // длина загаданного слова
    int maxAttempts = 6;         // максимум попыток на игру
    int gameTtlMinutes = 60;     // через сколько минут бездействия игра удаляется
    int maxActiveGames = 10000;  // защита от переполнения памяти
};

} // namespace wordle
