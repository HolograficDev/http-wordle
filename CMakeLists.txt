cmake_minimum_required(VERSION 3.16)
project(WordleServerCore LANGUAGES CXX)

# Этот файл собирает ТОЛЬКО ядро (без Qt) и тесты — их можно запускать на любом компьютере
# с компилятором C++17. Сам сервер с окном собирается через WordleServer.pro в Qt Creator.

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

file(GLOB CORE_SOURCES
    src/core/*.cpp
    src/http/*.cpp
    src/api/*.cpp
    src/app/*.cpp)

add_library(wordle_core STATIC ${CORE_SOURCES})
target_include_directories(wordle_core PUBLIC src)

add_executable(wordle_tests tests/test_main.cpp)
target_link_libraries(wordle_tests PRIVATE wordle_core)
target_compile_definitions(wordle_tests PRIVATE WORDS_PATH="${CMAKE_SOURCE_DIR}/data/words.txt")

enable_testing()
add_test(NAME wordle_tests COMMAND wordle_tests)
