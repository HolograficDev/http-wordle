namespace WordleClient.Logic
{
    public enum LetterState
    {
        Absent = 0,
        Present = 1,
        Correct = 2
    }

    public class GameSession
    {
        public int WordLength { get; }
        public int MaxAttempts { get; }
        public int CurrentRow { get; private set; }
        public int CurrentCol { get; private set; }
        public bool IsFinished { get; private set; }
        public string? Secret { get; private set; }

        private readonly char?[,] _board;
        private readonly LetterState[,] _results;

        public GameSession(int wordLength = 5, int maxAttempts = 6)
        {
            WordLength = wordLength;
            MaxAttempts = maxAttempts;
            _board = new char?[maxAttempts, wordLength];
            _results = new LetterState[maxAttempts, wordLength];
        }

        public bool CanInput => !IsFinished && CurrentRow < MaxAttempts;

        public void AddLetter(char letter)
        {
            if (!CanInput || CurrentCol >= WordLength) return;
            _board[CurrentRow, CurrentCol] = letter;
            CurrentCol++;
        }

        public void RemoveLetter()
        {
            if (CurrentCol == 0) return;
            CurrentCol--;
            _board[CurrentRow, CurrentCol] = null;
        }

        public string GetCurrentWord()
        {
            var chars = new char[WordLength];
            for (int c = 0; c < WordLength; c++)
                chars[c] = _board[CurrentRow, c] ?? ' ';
            return new string(chars).Trim();
        }

        public char? GetLetter(int row, int col)
        {
            if (row < 0 || row >= MaxAttempts || col < 0 || col >= WordLength)
                return null;
            return _board[row, col];
        }

        public void ApplyResult(LetterState[] result)
        {
            if (result.Length != WordLength) return;
            for (int c = 0; c < WordLength; c++)
                _results[CurrentRow, c] = result[c];
            CurrentRow++;
            CurrentCol = 0;
        }

        public LetterState GetResult(int row, int col)
        {
            if (row < 0 || row >= MaxAttempts || col < 0 || col >= WordLength)
                return LetterState.Absent;
            return _results[row, col];
        }

        public void Finish(string? secret = null)
        {
            IsFinished = true;
            Secret = secret;
        }

        public void Reset()
        {
            for (int r = 0; r < MaxAttempts; r++)
                for (int c = 0; c < WordLength; c++)
                {
                    _board[r, c] = null;
                    _results[r, c] = LetterState.Absent;
                }
            CurrentRow = 0;
            CurrentCol = 0;
            IsFinished = false;
            Secret = null;
        }
    }
}