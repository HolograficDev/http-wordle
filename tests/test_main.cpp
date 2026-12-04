// Тесты без внешних библиотек. Запуск: см. README.md (CMake) или команду g++ из docs.
// WORDS_PATH задаётся при компиляции: путь к data/words.txt.

#include <cstdio>
#include <functional>
#include <fstream>
#include <sstream>
#include <vector>

#include "../src/app/WordleBackend.h"
#include "../src/core/Utf8.h"
#include "../src/http/HttpParser.h"

#ifndef WORDS_PATH
#define WORDS_PATH "data/words.txt"
#endif

using namespace wordle;

static int g_checks = 0, g_failed = 0;
#define CHECK(cond)                                                          \
    do {                                                                     \
        ++g_checks;                                                          \
        if (!(cond)) {                                                       \
            ++g_failed;                                                      \
            std::printf("  FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);    \
        }                                                                    \
    } while (0)

struct TestCase { const char* name; std::function<void()> fn; };
static std::vector<TestCase>& registry() { static std::vector<TestCase> r; return r; }
struct Registrar { Registrar(const char* n, std::function<void()> f) { registry().push_back({n, std::move(f)}); } };
#define TEST(name) static void name(); static Registrar reg_##name(#name, name); static void name()

static std::u32string U(const char* s) { return utf8::decode(s); }
static std::string readFile(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    std::ostringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

// ---------------- Utf8 ----------------
TEST(utf8_roundtrip_and_normalize) {
    bool ok = false;
    CHECK(utf8::encode(utf8::decode("Привет, мир!", &ok)) == "Привет, мир!" && ok);
    CHECK(utf8::normalize("  АРБУЗ \n", &ok) == U("арбуз") && ok);
    CHECK(utf8::normalize("Ёлка", &ok) == U("елка"));      // Ё -> е
    CHECK(utf8::normalize("Hello", &ok) == U("hello"));
    utf8::decode("\xD0", &ok);        CHECK(!ok);           // оборванная последовательность
    utf8::decode("\xFF\xFF", &ok);    CHECK(!ok);
    utf8::decode("\xC0\x80", &ok);    CHECK(!ok);           // "укороченная" кодировка NUL
}

// ---------------- Json ----------------
TEST(json_build_and_dump) {
    json::Value o = json::Value::object();
    o.set("a", 1).set("b", "x\"y\n").set("c", true).set("d", json::Value());
    json::Value arr = json::Value::array();
    arr.push(1.5).push("z");
    o.set("e", std::move(arr));
    CHECK(o.dump() == "{\"a\":1,\"b\":\"x\\\"y\\n\",\"c\":true,\"d\":null,\"e\":[1.5,\"z\"]}");
    o.set("a", 2);                                           // перезапись ключа
    CHECK(o.find("a")->asNumber() == 2);
}

TEST(json_parse) {
    auto v = json::Value::parse(" {\"word\" : \"\\u0430\\u0431\", \"n\": -12.5e1, \"l\":[true,null,{}]} ");
    CHECK(v && v->isObject());
    CHECK(v->find("word")->asString() == "аб");
    CHECK(v->find("n")->asNumber() == -125);
    CHECK(v->find("l")->items().size() == 3);
    auto emoji = json::Value::parse("\"\\ud83d\\ude00\"");  // суррогатная пара
    CHECK(emoji && emoji->asString() == "\xF0\x9F\x98\x80");
    CHECK(!json::Value::parse(""));
    CHECK(!json::Value::parse("{"));
    CHECK(!json::Value::parse("{\"a\":1,}"));
    CHECK(!json::Value::parse("{\"a\":1} x"));
    CHECK(!json::Value::parse("\"abc"));
    CHECK(!json::Value::parse(std::string(100, '[')));       // слишком глубокая вложенность
}

// ---------------- WordleEngine ----------------
static std::string show(const std::vector<LetterState>& v) {
    std::string s;
    for (auto x : v) s += x == LetterState::Correct ? 'C' : x == LetterState::Present ? 'P' : 'A';
    return s;
}

TEST(engine_duplicate_letters) {
    CHECK(show(evaluateGuess(U("apple"), U("apple"))) == "CCCCC");
    CHECK(show(evaluateGuess(U("apple"), U("paper"))) == "PPCPA");
    CHECK(show(evaluateGuess(U("hello"), U("llama"))) == "PPAAA");
    CHECK(show(evaluateGuess(U("speed"), U("erase"))) == "PAAPP");
    CHECK(show(evaluateGuess(U("абвгд"), U("еёжзи"))) == "AAAAA");
    CHECK(show(evaluateGuess(U("арбуз"), U("зубра"))) == "PPCPP");   // «б» совпала по месту
}

// ---------------- Dictionary ----------------
TEST(dictionary_loading) {
    Dictionary d;
    const size_t n = d.loadFromText("\xEF\xBB\xBF# комментарий\nАрбуз\n\nбанан\nарбуз\nкот\nслишкомдлинное\nab1de\n", 5);
    CHECK(n == 2);
    CHECK(d.contains(U("арбуз")) && d.contains(U("банан")));
    CHECK(d.skipped() == 3);
    std::mt19937_64 rng(1);
    CHECK(d.contains(d.randomWord(rng)));
}

TEST(words_file_is_valid) {
    Dictionary d;
    std::string err;
    const size_t n = d.loadFromFile(WORDS_PATH, 5, &err);
    CHECK(err.empty());
    CHECK(n >= 100);
    CHECK(d.skipped() == 0);   // в data/words.txt нет "мусорных" строк
    d.loadFromFile("no/such/file.txt", 5, &err);
    CHECK(!err.empty());
}

// ---------------- GameService ----------------
static Dictionary makeDict(const std::string& text) { Dictionary d; d.loadFromText(text, 5); return d; }

TEST(service_full_flow_and_errors) {
    Dictionary d = makeDict("арбуз\nбанан\n");
    Config cfg; cfg.maxAttempts = 2;
    GameService svc(d, cfg);

    bool seenWon = false, seenLost = false;
    for (int i = 0; i < 200 && !(seenWon && seenLost); ++i) {
        auto created = svc.createGame();
        CHECK(created.error == CreateError::None);
        CHECK(!created.game.secret.has_value());           // секрет скрыт
        CHECK(created.game.status == GameStatus::InProgress);
        const std::string id = created.game.id;

        auto r1 = svc.submitGuess(id, "АРБУЗ");              // регистр не важен
        CHECK(r1.error == GuessError::None);
        if (r1.game.status == GameStatus::Won) {
            seenWon = true;
            CHECK(r1.game.secret && *r1.game.secret == U("арбуз"));
        } else {
            auto r2 = svc.submitGuess(id, "арбуз");
            CHECK(r2.game.status == GameStatus::Lost);
            seenLost = true;
            CHECK(r2.game.secret && *r2.game.secret == U("банан"));
            CHECK(r2.game.guesses.size() == 2);
        }
        CHECK(svc.submitGuess(id, "арбуз").error == GuessError::GameFinished);
        CHECK(svc.deleteGame(id));
        CHECK(!svc.deleteGame(id));
    }
    CHECK(seenWon && seenLost);

    const std::string id = svc.createGame().game.id;
    CHECK(svc.submitGuess("nope", "арбуз").error == GuessError::GameNotFound);
    CHECK(svc.submitGuess(id, "кот").error == GuessError::WrongLength);
    CHECK(svc.submitGuess(id, "ёжики").error == GuessError::NotInDictionary);
    CHECK(svc.submitGuess(id, "\xFF\xFE").error == GuessError::InvalidCharacters);
    CHECK(svc.getGame(id)->guesses.empty());                 // неудачные попытки не засчитываются
    CHECK(svc.isValidWord("Банан") && !svc.isValidWord("zzzzz"));
}

TEST(service_limits_and_purge) {
    Dictionary empty;
    CHECK(GameService(empty, Config()).createGame().error == CreateError::DictionaryEmpty);

    Dictionary d = makeDict("арбуз\n");
    Config cfg; cfg.maxActiveGames = 2; cfg.gameTtlMinutes = 10;
    GameService svc(d, cfg);
    svc.createGame(); svc.createGame();
    CHECK(svc.createGame().error == CreateError::TooManyGames);
    CHECK(svc.purgeExpired() == 0);
    CHECK(svc.purgeExpired(GameService::Clock::now() + std::chrono::minutes(11)) == 2);
    CHECK(svc.stats().activeGames == 0 && svc.stats().totalCreated == 2);
}

// ---------------- HTTP: парсер и маршрутизатор ----------------
TEST(http_parser_incremental_and_pipelining) {
    const std::string req1 = "POST /api/games/abc/guesses?x=%D0%B0&y=1+2 HTTP/1.1\r\nHost: h\r\nContent-Length: 16\r\n\r\n{\"word\":\"abcde\"}";
    const std::string req2 = "GET /api/health HTTP/1.1\r\nConnection: close\r\n\r\n";
    const std::string all = req1 + req2;

    http::HttpParser p;
    for (size_t i = 0; i + 1 < req1.size(); ++i)             // по одному байту
        CHECK(p.feed(&all[i], 1) == http::HttpParser::State::NeedMore);
    CHECK(p.feed(&all[req1.size() - 1], 1) == http::HttpParser::State::Complete);
    http::HttpRequest r = p.takeRequest();
    CHECK(r.method == "POST" && r.path == "/api/games/abc/guesses");
    CHECK(r.query["x"] == "а" && r.query["y"] == "1 2");
    CHECK(r.body == "{\"word\":\"abcde\"}" && r.keepAlive());

    CHECK(p.feed(req2) == http::HttpParser::State::Complete);  // второй запрос из того же потока
    http::HttpRequest r2 = p.takeRequest();
    CHECK(r2.path == "/api/health" && !r2.keepAlive());
}

TEST(http_parser_errors) {
    { http::HttpParser p; CHECK(p.feed("GARBAGE\r\n\r\n") == http::HttpParser::State::Error && p.errorStatus() == 400); }
    { http::HttpParser p; CHECK(p.feed("GET / HTTP/2.0\r\n\r\n") == http::HttpParser::State::Error); }
    { http::HttpParser p; CHECK(p.feed("GET x HTTP/1.1\r\n\r\n") == http::HttpParser::State::Error); }
    { http::HttpParser p; CHECK(p.feed("POST / HTTP/1.1\r\nContent-Length: 999999\r\n\r\n") == http::HttpParser::State::Error && p.errorStatus() == 413); }
    { http::HttpParser p; CHECK(p.feed("POST / HTTP/1.1\r\nContent-Length: abc\r\n\r\n") == http::HttpParser::State::Error); }
    { http::HttpParser p; CHECK(p.feed("POST / HTTP/1.1\r\nTransfer-Encoding: chunked\r\n\r\n") == http::HttpParser::State::Error && p.errorStatus() == 501); }
    { http::HttpParser p; CHECK(p.feed("GET / HTTP/1.1\r\n" + std::string(20000, 'a')) == http::HttpParser::State::Error && p.errorStatus() == 431); }
}

TEST(router_matching) {
    http::Router router;
    router.add("GET", "/items/:id", [](const http::HttpRequest& r) {
        return http::HttpResponse::json(200, json::Value(r.params.at("id")));
    });
    router.add("DELETE", "/items/:id", [](const http::HttpRequest&) { return http::HttpResponse::noContent(); });
    router.add("GET", "/boom", [](const http::HttpRequest&) -> http::HttpResponse { throw std::runtime_error("x"); });

    http::HttpRequest r; r.method = "GET"; r.path = "/items/42";
    CHECK(router.handle(r).body == "\"42\"");
    r.path = "/nothing";            CHECK(router.handle(r).status == 404);
    r.path = "/items/42"; r.method = "PUT";
    auto m = router.handle(r);      CHECK(m.status == 405 && m.headers["Allow"] == "GET, DELETE, OPTIONS");
    r.method = "OPTIONS";           CHECK(router.handle(r).status == 204);
    r.method = "GET"; r.path = "/boom";  CHECK(router.handle(r).status == 500);
}

// ---------------- Сквозной тест: байты запроса -> байты ответа ----------------
struct Reply { int status = 0; std::string raw, body; json::Value json; };

static Reply call(app::WordleBackend& be, const std::string& method, const std::string& target,
                  const std::string& body = "") {
    std::string raw = method + " " + target + " HTTP/1.1\r\nHost: test\r\n";
    if (!body.empty()) raw += "Content-Length: " + std::to_string(body.size()) + "\r\n";
    raw += "\r\n" + body;

    http::HttpParser p;
    Reply out;
    if (p.feed(raw) != http::HttpParser::State::Complete) return out;
    http::HttpRequest req = p.takeRequest();
    out.raw = be.handle(req).serialize(true);
    out.status = std::atoi(out.raw.c_str() + 9);                 // "HTTP/1.1 200 ..."
    out.body = out.raw.substr(out.raw.find("\r\n\r\n") + 4);
    if (auto j = json::Value::parse(out.body)) out.json = *j;
    return out;
}

TEST(api_end_to_end) {
    app::WordleBackend be;
    CHECK(be.loadDictionary(readFile(WORDS_PATH)) >= 100);

    Reply h = call(be, "GET", "/api/health");
    CHECK(h.status == 200 && h.json.find("status")->asString() == "ok");
    CHECK(h.raw.find("Access-Control-Allow-Origin: *") != std::string::npos);

    Reply c = call(be, "POST", "/api/games");
    CHECK(c.status == 201);
    const std::string id = c.json.find("id")->asString();
    CHECK(id.size() == 16 && c.raw.find("Location: /api/games/" + id) != std::string::npos);
    CHECK(c.json.find("secret")->isNull());
    CHECK(c.json.find("attemptsLeft")->asNumber() == 6);

    CHECK(call(be, "GET", "/api/games/" + id).status == 200);
    CHECK(call(be, "GET", "/api/games/unknown").status == 404);

    Reply v = call(be, "GET", "/api/words/validate?word=%D0%90%D0%A0%D0%91%D0%A3%D0%97");
    CHECK(v.status == 200 && v.json.find("valid")->asBool());
    CHECK(!call(be, "GET", "/api/words/validate?word=zzzzz").json.find("valid")->asBool());
    CHECK(call(be, "GET", "/api/words/validate").status == 400);

    const std::string path = "/api/games/" + id + "/guesses";
    CHECK(call(be, "POST", path, "not json").status == 400);
    CHECK(call(be, "POST", path, "{\"x\":1}").status == 400);
    CHECK(call(be, "POST", path, "{\"word\":\"кот\"}").status == 422);
    CHECK(call(be, "POST", path, "{\"word\":\"ёжики\"}").status == 422);

    Reply g = call(be, "POST", path, "{\"word\":\"Арбуз\"}");       // регистр не важен
    CHECK(g.status == 200);
    CHECK(g.json.find("attemptsUsed")->asNumber() == 1);
    CHECK(g.json.find("lastGuess")->find("result")->items().size() == 5);
    CHECK(g.json.find("lastGuess")->find("word")->asString() == "арбуз");

    CHECK(call(be, "GET", "/api/stats").json.find("activeGames")->asNumber() == 1);
    CHECK(call(be, "POST", "/api/stats").status == 405);
    CHECK(call(be, "OPTIONS", path).status == 204);
    CHECK(call(be, "DELETE", "/api/games/" + id).status == 204);
    CHECK(call(be, "DELETE", "/api/games/" + id).status == 404);
}

TEST(api_full_game_until_end) {
    app::WordleBackend be;
    be.loadDictionary(readFile(WORDS_PATH));
    const std::string id = call(be, "POST", "/api/games").json.find("id")->asString();
    const std::string path = "/api/games/" + id + "/guesses";
    Reply last;
    for (int i = 0; i < 6; ++i) last = call(be, "POST", path, "{\"word\":\"арбуз\"}");
    CHECK(last.status == 200);
    const std::string st = last.json.find("status")->asString();
    CHECK(st == "won" || st == "lost");
    CHECK(last.json.find("secret")->isString());                   // секрет раскрыт после конца игры
    CHECK(call(be, "POST", path, "{\"word\":\"арбуз\"}").status == 409);
}

int main() {
    for (const auto& t : registry()) {
        const int before = g_failed;
        t.fn();
        std::printf("[%s] %s\n", g_failed == before ? " ok " : "FAIL", t.name);
    }
    std::printf("\nchecks: %d, failed: %d\n", g_checks, g_failed);
    return g_failed == 0 ? 0 : 1;
}
