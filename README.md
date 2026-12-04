# WORDLE — серверная часть

Курсовая работа: «Разработка серверной части игры WORDLE с передачей данных на основе протокола HTTP».

Сервер на C++17 + Qt (QtCreator). Принимает HTTP/1.1 по TCP, хранит партии в памяти и отвечает JSON.
Клиент (WPF, C#) живёт в отдельной ветке `client` и общается с сервером только по HTTP.

## Быстрый старт

### 1. Запуск сервера (Qt Creator)

1. Qt Creator → **Файл → Открыть файл или проект…** → выберите `WordleServer.pro`.
2. Выберите комплект (Kit) — Qt 5.15 или Qt 6, любой компилятор (MinGW / MSVC).
3. **Сборка → Собрать проект**, затем **Запуск** (Ctrl+R).
4. В окне нажмите **Запустить** (порт по умолчанию 8080).

Словарь `data/words.txt` копируется рядом с исполняемым файлом при сборке. Если при запуске появилось
предупреждение «Словарь не найден» — скопируйте папку `data` в папку, где лежит `WordleServer.exe`.

### 2. Проверка запросами

В PowerShell используйте `curl.exe` (а не `curl`), в Git Bash / Linux — просто `curl`.

```
curl.exe http://localhost:8080/api/health
curl.exe -X POST http://localhost:8080/api/games
curl.exe "http://localhost:8080/api/words/validate?word=арбуз"
```

Ответ на `POST /api/games` содержит `id` партии. Попытка угадать слово:

```
curl.exe -X POST http://localhost:8080/api/games/<id>/guesses -H "Content-Type: application/json" -d "{\"word\":\"арбуз\"}"
```

(В PowerShell кавычки внутри JSON удобнее экранировать как выше или использовать Postman.)

### 3. Тесты ядра (без Qt)

Нужен только компилятор C++17.

```
cmake -S . -B build-tests
cmake --build build-tests
ctest --test-dir build-tests --output-on-failure
```

или одной командой g++ (Linux / MinGW):

```
g++ -std=c++17 -DWORDS_PATH='"data/words.txt"' -Isrc src/core/*.cpp src/http/*.cpp src/api/*.cpp src/app/*.cpp tests/test_main.cpp -o wordle_tests && ./wordle_tests
```

## Структура

```
src/core/   игровая логика, не знает ни про HTTP, ни про Qt
              Utf8, Json, Dictionary, WordleEngine (оценка слова), Game (партия), GameService (все партии)
src/http/   HTTP без Qt: HttpMessage (запрос/ответ), HttpParser (разбор потока байт), Router (маршруты)
src/api/    эндпоинты Wordle: ApiRoutes (маршруты), Dto (игровые объекты -> JSON)
src/app/    WordleBackend — склеивает словарь, сервис игр и маршрутизатор
src/net/    Qt: TcpHttpServer (приём подключений), HttpConnection (одно соединение)
src/ui/     Qt: MainWindow (окно управления)
data/       words.txt — словарь
tests/      тесты ядра, HTTP и API целиком (без сети)
docs/       документация (инструкция по Git и т. д.)
.githooks/  git-хуки (запрет слияния веток server и client)
```

Зависимости направлены строго вниз: `ui/net → app → api → http / core`. Всё, что ниже `net`, собирается и
тестируется без Qt.

## Настройка

- Длина слова, число попыток, время жизни партии: `src/core/Config.h`.
- Словарь: `data/words.txt` (одно слово на строку, UTF-8, `ё` → `е`). Чем больше слов, тем интереснее игра.

## Git

Репозиторий устроен нестандартно: две независимые ветки `server` и `client`, без `master`/`main`,
слияние между ними запрещено. Пошаговая инструкция: [docs/GIT_GUIDE.md](docs/GIT_GUIDE.md).
