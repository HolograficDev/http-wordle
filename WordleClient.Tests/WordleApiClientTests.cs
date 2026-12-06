using Microsoft.VisualStudio.TestTools.UnitTesting;
using WordliClient.Network;
using System.Threading.Tasks;

namespace WordliClient.Tests
{
    [TestClass]
    public class WordleApiClientTests
    {
        private WordleApiClient _client;
        private const string ServerUrl = "http://localhost:8080";

        [TestInitialize]
        public void Setup()
        {
            _client = new WordleApiClient("127.0.0.1", 8080);
        }

        private string _lastGameId;

        [TestCleanup]
        public async Task Cleanup()
        {
            // Удаляем последнюю созданную игру, если тест не сделал это сам
            if (_client != null && !string.IsNullOrEmpty(_lastGameId))
            {
                try
                {
                    await _client.DeleteGameAsync(_lastGameId);
                }
                catch { /* игра могла быть уже удалена тестом */ }
            }

            _client?.Dispose();
            _client = null;
            _lastGameId = null;
        }

        [TestMethod]
        public async Task StartGameAsync_ShouldReturnValidGame()
        {
            var game = await _client.StartGameAsync();
            _lastGameId = game.Id;

            Assert.IsNotNull(game);
            Assert.IsNotNull(game.Id);
            Assert.AreEqual(16, game.Id.Length);
            Assert.AreEqual("in_progress", game.Status);
            Assert.AreEqual(5, game.WordLength);
            Assert.AreEqual(6, game.MaxAttempts);
            Assert.AreEqual(0, game.AttemptsUsed);
            Assert.AreEqual(6, game.AttemptsLeft);
            Assert.IsNull(game.Secret);
        }

        [TestMethod]
        public async Task GuessAsync_ShouldReturnResult()
        {
            var game = await _client.StartGameAsync();
            _lastGameId = game.Id;
            var result = await _client.GuessAsync(game.Id, "арбуз");

            Assert.IsNotNull(result);
            Assert.IsNotNull(result.LastGuess);
            Assert.AreEqual("арбуз", result.LastGuess.Word);
            Assert.AreEqual(5, result.LastGuess.Result.Length);
            Assert.AreEqual(1, result.AttemptsUsed);
            Assert.AreEqual(5, result.AttemptsLeft);
        }

        [TestMethod]
        public async Task GuessAsync_InvalidWord_ShouldThrowNotInDictionary()
        {
            var game = await _client.StartGameAsync();
            _lastGameId = game.Id;

            await Assert.ThrowsExceptionAsync<WordleApiException>(async () =>
            {
                await _client.GuessAsync(game.Id, "ёжики");
            });
        }

        [TestMethod]
        public async Task GuessAsync_WrongLength_ShouldThrowWrongLength()
        {
            var game = await _client.StartGameAsync();
            _lastGameId = game.Id;

            await Assert.ThrowsExceptionAsync<WordleApiException>(async () =>
            {
                await _client.GuessAsync(game.Id, "кот");
            });
        }

        [TestMethod]
        public async Task IsValidWordAsync_ValidWord_ShouldReturnTrue()
        {
            var isValid = await _client.IsValidWordAsync("арбуз");
            Assert.IsTrue(isValid);
        }

        [TestMethod]
        public async Task IsValidWordAsync_InvalidWord_ShouldReturnFalse()
        {
            var isValid = await _client.IsValidWordAsync("zzzzz");
            Assert.IsFalse(isValid);
        }

        [TestMethod]
        public async Task DeleteGameAsync_ShouldSucceed()
        {
            var game = await _client.StartGameAsync();
            _lastGameId = game.Id;
            await _client.DeleteGameAsync(game.Id);

            // После удаления игра не должна находиться
            await Assert.ThrowsExceptionAsync<WordleApiException>(async () =>
            {
                await _client.GuessAsync(game.Id, "арбуз");
            });
        }

        [TestMethod]
        public async Task FullGame_ShouldEndInWonOrLost()
        {
            var game = await _client.StartGameAsync();
            _lastGameId = game.Id;
            var lastResult = game;

            for (int i = 0; i < 6; i++)
            {
                lastResult = await _client.GuessAsync(game.Id, "арбуз");
                if (lastResult.Status == "won" || lastResult.Status == "lost")
                    break;
            }

            Assert.IsTrue(lastResult.Status == "won" || lastResult.Status == "lost");
            Assert.IsNotNull(lastResult.Secret);
        }
    }
}