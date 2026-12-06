using System;
using System.Text;
using System.Text.Json;
using System.Threading.Tasks;

namespace WordliClient.Network
{
    public class WordleApiClient : IDisposable
    {
        private readonly HttpSocketClient _socket;
        private static readonly JsonSerializerOptions JsonOpts =
            new(JsonSerializerDefaults.Web); // camelCase

        public WordleApiClient(string host = "127.0.0.1", int port = 8080)
        {
            _socket = new HttpSocketClient(host, port, timeoutMs: 10000);
        }

        /// <summary>Создать новую игру.</summary>
        public async Task<GameDto> StartGameAsync()
        {
            var response = await _socket.SendAsync(new HttpRequest
            {
                Method = "POST",
                Path = "/api/games"
            });
            EnsureSuccess(response);
            return JsonSerializer.Deserialize<GameDto>(response.BodyAsString, JsonOpts);
        }

        /// <summary>Отправить попытку угадать слово.</summary>
        public async Task<GameDto> GuessAsync(string gameId, string word)
        {
            var body = JsonSerializer.Serialize(new { word }, JsonOpts);
            var response = await _socket.SendAsync(new HttpRequest
            {
                Method = "POST",
                Path = $"/api/games/{gameId}/guesses",
                Body = Encoding.UTF8.GetBytes(body)
            });
            EnsureSuccess(response);
            return JsonSerializer.Deserialize<GameDto>(response.BodyAsString, JsonOpts);
        }

        /// <summary>Проверить, есть ли слово в словаре (не тратит попытку).</summary>
        public async Task<bool> IsValidWordAsync(string word)
        {
            var encoded = Uri.EscapeDataString(word);
            var response = await _socket.SendAsync(new HttpRequest
            {
                Method = "GET",
                Path = $"/api/words/validate?word={encoded}"
            });
            EnsureSuccess(response);
            using var doc = JsonDocument.Parse(response.BodyAsString);
            return doc.RootElement.GetProperty("valid").GetBoolean();
        }

        /// <summary>Удалить игру (необязательно).</summary>
        public async Task DeleteGameAsync(string gameId)
        {
            var response = await _socket.SendAsync(new HttpRequest
            {
                Method = "DELETE",
                Path = $"/api/games/{gameId}"
            });
            if (!response.IsSuccess)
                throw new WordleApiException(response.StatusCode, "unknown",
                    response.BodyAsString);
        }

        private void EnsureSuccess(HttpResponse response)
        {
            if (response.IsSuccess) return;

            string code = "unknown";
            string message = response.BodyAsString;

            try
            {
                using var doc = JsonDocument.Parse(response.BodyAsString);
                if (doc.RootElement.TryGetProperty("error", out var error))
                {
                    code = error.GetProperty("code").GetString() ?? "unknown";
                    message = error.GetProperty("message").GetString() ?? message;
                }
            }
            catch { /* не JSON — оставляем как есть */ }

            throw new WordleApiException(response.StatusCode, code, message);
        }

        public void Dispose()
        {
            _socket?.Dispose();
        }
    }

    public class WordleApiException : Exception
    {
        public int HttpStatus { get; }
        public string Code { get; }

        public WordleApiException(int status, string code, string message)
            : base(message)
        {
            HttpStatus = status;
            Code = code;
        }
    }

    // DTO — должны совпадать с форматом сервера (API.md раздел 5)
    public record GuessDto(string Word, string[] Result);

    public record GameDto(
        string Id,
        string Status,
        int WordLength,
        int MaxAttempts,
        int AttemptsUsed,
        int AttemptsLeft,
        GuessDto[] Guesses,
        string Secret,
        GuessDto LastGuess);
}