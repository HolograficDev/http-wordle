using Microsoft.VisualStudio.TestTools.UnitTesting;
using WordliClient.Logic;

namespace WordliClient.Tests
{
    [TestClass]
    public class GameSessionTests
    {
        private GameSession _session;

        [TestInitialize]
        public void Setup()
        {
            _session = new GameSession(wordLength: 5, maxAttempts: 6);
        }

        [TestMethod]
        public void AddLetter_ShouldFillCurrentRow()
        {
            _session.AddLetter('А');
            _session.AddLetter('Р');
            _session.AddLetter('Б');
            _session.AddLetter('У');
            _session.AddLetter('З');

            Assert.AreEqual("АРБУЗ", _session.GetCurrentWord());
            Assert.AreEqual(5, _session.CurrentCol);
        }

        [TestMethod]
        public void AddLetter_ShouldNotExceedWordLength()
        {
            for (int i = 0; i < 6; i++)
                _session.AddLetter('А');

            Assert.AreEqual(5, _session.CurrentCol);
        }

        [TestMethod]
        public void RemoveLetter_ShouldDeleteLastLetter()
        {
            _session.AddLetter('А');
            _session.AddLetter('Б');
            _session.RemoveLetter();

            Assert.AreEqual("А", _session.GetCurrentWord());
            Assert.AreEqual(1, _session.CurrentCol);
        }

        [TestMethod]
        public void RemoveLetter_ShouldNotGoBelowZero()
        {
            _session.RemoveLetter();
            Assert.AreEqual(0, _session.CurrentCol);
        }

        [TestMethod]
        public void ApplyResult_ShouldMoveToNextRow()
        {
            _session.AddLetter('А');
            _session.AddLetter('Р');
            _session.AddLetter('Б');
            _session.AddLetter('У');
            _session.AddLetter('З');

            var result = new[] {
                LetterState.Correct,
                LetterState.Present,
                LetterState.Absent,
                LetterState.Absent,
                LetterState.Absent
            };
            _session.ApplyResult(result);

            Assert.AreEqual(1, _session.CurrentRow);
            Assert.AreEqual(0, _session.CurrentCol);
        }

        [TestMethod]
        public void GetResult_ShouldReturnAppliedResults()
        {
            _session.AddLetter('А');
            _session.AddLetter('Р');
            _session.AddLetter('Б');
            _session.AddLetter('У');
            _session.AddLetter('З');

            var result = new[] {
                LetterState.Correct,
                LetterState.Present,
                LetterState.Absent,
                LetterState.Absent,
                LetterState.Absent
            };
            _session.ApplyResult(result);

            Assert.AreEqual(LetterState.Correct, _session.GetResult(0, 0));
            Assert.AreEqual(LetterState.Present, _session.GetResult(0, 1));
            Assert.AreEqual(LetterState.Absent, _session.GetResult(0, 2));
        }

        [TestMethod]
        public void Finish_ShouldSetIsFinished()
        {
            _session.Finish("арбуз");

            Assert.IsTrue(_session.IsFinished);
            Assert.AreEqual("арбуз", _session.Secret);
        }

        [TestMethod]
        public void CanInput_ShouldBeFalseWhenFinished()
        {
            _session.Finish();

            Assert.IsFalse(_session.CanInput);
        }

        [TestMethod]
        public void CanInput_ShouldBeFalseWhenMaxAttemptsReached()
        {
            for (int i = 0; i < 6; i++)
            {
                for (int c = 0; c < 5; c++)
                    _session.AddLetter('А');
                _session.ApplyResult(new[] {
                    LetterState.Absent, LetterState.Absent,
                    LetterState.Absent, LetterState.Absent,
                    LetterState.Absent
                });
            }

            Assert.IsFalse(_session.CanInput);
        }

        [TestMethod]
        public void Reset_ShouldClearAllState()
        {
            _session.AddLetter('А');
            _session.ApplyResult(new[] {
                LetterState.Correct, LetterState.Absent,
                LetterState.Absent, LetterState.Absent,
                LetterState.Absent
            });
            _session.Finish("тест");

            _session.Reset();

            Assert.AreEqual(0, _session.CurrentRow);
            Assert.AreEqual(0, _session.CurrentCol);
            Assert.IsFalse(_session.IsFinished);
            Assert.IsNull(_session.Secret);
            Assert.AreEqual("", _session.GetCurrentWord());
        }

        [TestMethod]
        public void GetLetter_ShouldReturnNullForEmptyCell()
        {
            Assert.IsNull(_session.GetLetter(0, 0));
        }

        [TestMethod]
        public void GetLetter_ShouldReturnLetterForFilledCell()
        {
            _session.AddLetter('К');
            Assert.AreEqual('К', _session.GetLetter(0, 0));
        }

        [TestMethod]
        public void GetLetter_ShouldReturnNullForOutOfBounds()
        {
            Assert.IsNull(_session.GetLetter(-1, 0));
            Assert.IsNull(_session.GetLetter(0, -1));
            Assert.IsNull(_session.GetLetter(6, 0));
            Assert.IsNull(_session.GetLetter(0, 5));
        }
    }
}