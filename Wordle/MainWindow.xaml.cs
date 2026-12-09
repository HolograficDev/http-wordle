using System;
using System.Collections.Generic;
using System.Linq;
using System.Threading.Tasks;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Input;
using System.Windows.Media;
using WordleClient.Logic;
using WordleClient.Network;

namespace WordleClient
{
    public partial class MainWindow : Window
    {
        // Состояние игры (вся логика здесь)
        private GameSession _session;

        // Сеть
        private WordleApiClient _api;
        private string _gameId;

        // UI-ссылки
        private readonly TextBlock[,] _tiles = new TextBlock[6, 5];
        private readonly Border[,] _tileBorders = new Border[6, 5];
        private readonly Dictionary<char, Button> _keyButtons = new();

        private bool _isSubmitting;

        private string _serverHost;
        private int _serverPort;

        public MainWindow(string host = "127.0.0.1", int port = 8080)
        {
            InitializeComponent();
            Closing += MainWindow_Closing;
            _serverHost = host;
            _serverPort = port;
            BuildBoard();
            BuildKeyboard();
            _ = ConnectAndStartGameAsync();
        }

        private async void MainWindow_Closing(object? sender, System.ComponentModel.CancelEventArgs e)
        {
            // Отменяем стандартное закрытие — мы сами завершим приложение после очистки
            e.Cancel = true;

            // 1. Удаляем игру на сервере (с таймаутом, чтобы не висеть вечно)
            if (_api != null && !string.IsNullOrEmpty(_gameId))
            {
                try
                {
                    using var cts = new System.Threading.CancellationTokenSource(TimeSpan.FromSeconds(3));
                    var deleteTask = _api.DeleteGameAsync(_gameId);
                    await Task.WhenAny(deleteTask, Task.Delay(3000, cts.Token));
                }
                catch
                {
                    // Игнорируем — сервер мог уже быть недоступен
                }
            }

            // 2. Закрываем сокет
            _api?.Dispose();

            // 3. Явно завершаем приложение
            Application.Current.Shutdown();
        }

        #region Подключение к серверу

        private async Task ConnectAndStartGameAsync()
        {
            try
            {
                _api = new WordleApiClient(_serverHost, _serverPort);
                var game = await _api.StartGameAsync();

                _gameId = game.Id;
                _session = new GameSession(game.WordLength, game.MaxAttempts);

                Title = $"Wordle — игра {_gameId[..Math.Min(4, _gameId.Length)]}";
            }
            catch (Exception ex)
            {
                MessageBox.Show(
                    $"Не удалось подключиться к серверу:\n{ex.Message}\n\n" +
                    "Убедитесь, что WordleServer.exe запущен.",
                    "Ошибка подключения", MessageBoxButton.OK, MessageBoxImage.Error);
            }
        }

        #endregion

        #region Построение UI

        private void BuildBoard()
        {
            for (int r = 0; r < 6; r++)
            {
                for (int c = 0; c < 5; c++)
                {
                    var border = new Border { Style = (Style)FindResource("TileStyle") };
                    var tb = new TextBlock { Style = (Style)FindResource("LetterStyle") };
                    border.Child = tb;
                    Board.Items.Add(border);

                    _tiles[r, c] = tb;
                    _tileBorders[r, c] = border;
                }
            }
        }

        private void BuildKeyboard()
        {
            string[] rows = { "ЙЦУКЕНГШЩЗХЪ", "ФЫВАПРОЛДЖЭ", "ENTERЯЧСМИТЬБЮBACK" };
            var containers = new[] { KeyboardRow1, KeyboardRow2, KeyboardRow3 };

            for (int i = 0; i < rows.Length; i++)
            {
                var tokens = TokenizeRow(rows[i]);
                foreach (var token in tokens)
                {
                    var btn = new Button { Style = (Style)FindResource("KeyButtonStyle") };

                    if (token == "ENTER")
                    {
                        btn.Content = "⏎";
                        btn.MinWidth = 35;
                        btn.Click += (_, __) => HandleEnter();
                    }
                    else if (token == "BACK")
                    {
                        btn.Content = "⌫";
                        btn.MinWidth = 35;
                        btn.Click += (_, __) => HandleBackspace();
                    }
                    else
                    {
                        char ch = token[0];
                        btn.Content = ch;
                        btn.Click += (_, __) => HandleLetter(ch);
                        _keyButtons[ch] = btn;
                    }

                    containers[i].Items.Add(btn);
                }
            }
        }

        private IEnumerable<string> TokenizeRow(string row)
        {
            var result = new List<string>();
            int i = 0;
            while (i < row.Length)
            {
                if (row.Substring(i).StartsWith("ENTER")) { result.Add("ENTER"); i += 5; }
                else if (row.Substring(i).StartsWith("BACK")) { result.Add("BACK"); i += 4; }
                else { result.Add(row[i].ToString()); i++; }
            }
            return result;
        }

        #endregion

        #region Обработка ввода (теперь просто делегирует в GameSession)

        private void Window_KeyDown(object sender, KeyEventArgs e)
        {
            if (_isSubmitting) return;

            var ch = KeyToChar(e.Key);
            if (ch.HasValue) { HandleLetter(ch.Value); e.Handled = true; return; }

            switch (e.Key)
            {
                case Key.Enter: HandleEnter(); e.Handled = true; break;
                case Key.Back:
                case Key.Delete: HandleBackspace(); e.Handled = true; break;
            }
        }

        private char? KeyToChar(Key key)
        {
            var map = new Dictionary<Key, char>
            {
                { Key.Q, 'Й' }, { Key.W, 'Ц' }, { Key.E, 'У' }, { Key.R, 'К' },
                { Key.T, 'Е' }, { Key.Y, 'Н' }, { Key.U, 'Г' }, { Key.I, 'Ш' },
                { Key.O, 'Щ' }, { Key.P, 'З' },
                { Key.OemOpenBrackets, 'Х' }, { Key.OemCloseBrackets, 'Ъ' },
                { Key.A, 'Ф' }, { Key.S, 'Ы' }, { Key.D, 'В' }, { Key.F, 'А' },
                { Key.G, 'П' }, { Key.H, 'Р' }, { Key.J, 'О' }, { Key.K, 'Л' },
                { Key.L, 'Д' },
                { Key.OemSemicolon, 'Ж' }, { Key.OemQuotes, 'Э' },
                { Key.Z, 'Я' }, { Key.X, 'Ч' }, { Key.C, 'С' }, { Key.V, 'М' },
                { Key.B, 'И' }, { Key.N, 'Т' }, { Key.M, 'Ь' },
                { Key.OemComma, 'Б' }, { Key.OemPeriod, 'Ю' }
            };
            return map.TryGetValue(key, out var c) ? c : (char?)null;
        }

        private void HandleLetter(char ch)
        {
            if (_session == null || !_session.CanInput) return;

            _session.AddLetter(ch);

            // Обновляем только что добавленную букву
            int col = _session.CurrentCol - 1;
            _tiles[_session.CurrentRow, col].Text = ch.ToString();
            AnimateTile(_tileBorders[_session.CurrentRow, col]);
        }

        private void HandleBackspace()
        {
            if (_session == null || !_session.CanInput) return;

            int colBefore = _session.CurrentCol;
            _session.RemoveLetter();

            // Если буква реально удалилась — очистить ячейку
            if (_session.CurrentCol < colBefore)
            {
                _tiles[_session.CurrentRow, _session.CurrentCol].Text = string.Empty;
            }
        }

        private async void HandleEnter()
        {
            if (_session == null || !_session.CanInput) return;
            if (_session.CurrentCol != _session.WordLength)
            {
                ShakeRow(_session.CurrentRow);
                return;
            }

            _isSubmitting = true;
            string guess = _session.GetCurrentWord();

            try
            {
                var game = await _api.GuessAsync(_gameId, guess);
                var result = ParseResult(game.LastGuess.Result);

                _session.ApplyResult(result);
                await ApplyResultToUi(_session.CurrentRow - 1, result);

                // Проверяем конец игры
                if (game.Status == "won")
                {
                    await Task.Delay(1600);
                    MessageBox.Show($"Победа! Слово: {game.Secret}", "Wordle",
                        MessageBoxButton.OK, MessageBoxImage.Information);
                    await NewGameAsync();
                }
                else if (game.Status == "lost")
                {
                    await Task.Delay(1600);
                    MessageBox.Show($"Попытки закончились. Слово: {game.Secret}",
                        "Wordle", MessageBoxButton.OK, MessageBoxImage.Warning);
                    await NewGameAsync();
                }
            }
            catch (WordleApiException ex) when (ex.Code == "not_in_dictionary")
            {
                ShakeRow(_session.CurrentRow);
                ShowToast("Нет такого слова");
            }
            catch (WordleApiException ex) when (ex.Code == "wrong_length")
            {
                ShakeRow(_session.CurrentRow);
                ShowToast($"Слово должно быть {_session.WordLength} букв");
            }
            catch (WordleApiException ex) when (ex.Code == "game_not_found" ||
                                                  ex.Code == "game_finished")
            {
                MessageBox.Show(ex.Code == "game_not_found"
                    ? "Партия устарела. Начинаем новую."
                    : "Игра уже закончена.", "Wordle");
                await NewGameAsync();
            }
            catch (TimeoutException)
            {
                ShowToast("Сервер не отвечает");
            }
            catch (Exception ex)
            {
                ShowToast($"Ошибка: {ex.Message}");
            }
            finally
            {
                _isSubmitting = false;
            }
        }

        private LetterState[] ParseResult(string[] serverResult)
        {
            return serverResult.Select(s => s switch
            {
                "correct" => LetterState.Correct,
                "present" => LetterState.Present,
                _ => LetterState.Absent
            }).ToArray();
        }

        #endregion

        #region Анимации и раскраска

        private void AnimateTile(Border border)
        {
            var scale = new ScaleTransform(1, 1);
            border.RenderTransform = scale;
            border.RenderTransformOrigin = new Point(0.5, 0.5);

            var sb = new System.Windows.Media.Animation.Storyboard();
            var xAnim = new System.Windows.Media.Animation.DoubleAnimation
            { From = 0.8, To = 1.0, Duration = TimeSpan.FromMilliseconds(100) };
            var yAnim = new System.Windows.Media.Animation.DoubleAnimation
            { From = 0.8, To = 1.0, Duration = TimeSpan.FromMilliseconds(100) };
            System.Windows.Media.Animation.Storyboard.SetTarget(xAnim, scale);
            System.Windows.Media.Animation.Storyboard.SetTargetProperty(xAnim,
                new PropertyPath(ScaleTransform.ScaleXProperty));
            System.Windows.Media.Animation.Storyboard.SetTarget(yAnim, scale);
            System.Windows.Media.Animation.Storyboard.SetTargetProperty(yAnim,
                new PropertyPath(ScaleTransform.ScaleYProperty));
            sb.Children.Add(xAnim);
            sb.Children.Add(yAnim);
            border.BeginStoryboard(sb);
        }

        private void ShakeRow(int row)
        {
            var sb = new System.Windows.Media.Animation.Storyboard();
            var anim = new System.Windows.Media.Animation.DoubleAnimationUsingKeyFrames();
            anim.KeyFrames.Add(new System.Windows.Media.Animation.LinearDoubleKeyFrame(0,
                System.Windows.Media.Animation.KeyTime.FromTimeSpan(TimeSpan.FromSeconds(0))));
            anim.KeyFrames.Add(new System.Windows.Media.Animation.LinearDoubleKeyFrame(-10,
                System.Windows.Media.Animation.KeyTime.FromTimeSpan(TimeSpan.FromSeconds(0.05))));
            anim.KeyFrames.Add(new System.Windows.Media.Animation.LinearDoubleKeyFrame(10,
                System.Windows.Media.Animation.KeyTime.FromTimeSpan(TimeSpan.FromSeconds(0.1))));
            anim.KeyFrames.Add(new System.Windows.Media.Animation.LinearDoubleKeyFrame(-5,
                System.Windows.Media.Animation.KeyTime.FromTimeSpan(TimeSpan.FromSeconds(0.15))));
            anim.KeyFrames.Add(new System.Windows.Media.Animation.LinearDoubleKeyFrame(0,
                System.Windows.Media.Animation.KeyTime.FromTimeSpan(TimeSpan.FromSeconds(0.2))));

            for (int c = 0; c < 5; c++)
            {
                var translate = new TranslateTransform();
                _tileBorders[row, c].RenderTransform = translate;
                var copy = anim.Clone();
                System.Windows.Media.Animation.Storyboard.SetTarget(copy, translate);
                System.Windows.Media.Animation.Storyboard.SetTargetProperty(copy,
                    new PropertyPath(TranslateTransform.XProperty));
                sb.Children.Add(copy);
            }
            sb.Begin();
        }

        private async Task ApplyResultToUi(int row, LetterState[] result)
        {
            for (int c = 0; c < result.Length; c++)
            {
                var border = _tileBorders[row, c];
                var color = result[c] switch
                {
                    LetterState.Correct => new SolidColorBrush((Color)ColorConverter.ConvertFromString("#6AAA64")),
                    LetterState.Present => new SolidColorBrush((Color)ColorConverter.ConvertFromString("#C9B458")),
                    _ => new SolidColorBrush((Color)ColorConverter.ConvertFromString("#3A3A3C"))
                };

                await FlipTile(border, color);

                if (_session.GetLetter(row, c) is char letter)
                    UpdateKeyColor(letter, result[c]);

                await Task.Delay(150);
            }
        }

        private async Task FlipTile(Border border, SolidColorBrush color)
        {
            var scale = (ScaleTransform)border.RenderTransform ?? new ScaleTransform(1, 1);
            border.RenderTransform = scale;

            var yAnim = new System.Windows.Media.Animation.DoubleAnimation
            { To = 0, Duration = TimeSpan.FromMilliseconds(250) };
            scale.BeginAnimation(ScaleTransform.ScaleYProperty, yAnim);
            await Task.Delay(250);

            border.Background = color;
            border.BorderBrush = color;

            var yAnim2 = new System.Windows.Media.Animation.DoubleAnimation
            { From = 0, To = 1, Duration = TimeSpan.FromMilliseconds(250) };
            scale.BeginAnimation(ScaleTransform.ScaleYProperty, yAnim2);
            await Task.Delay(250);
        }

        private void UpdateKeyColor(char letter, LetterState state)
        {
            if (!_keyButtons.TryGetValue(letter, out var btn)) return;

            var current = btn.Tag is LetterState s ? s : LetterState.Absent;
            bool shouldUpdate = btn.Tag == null || state > current;

            if (shouldUpdate)
            {
                var color = state switch
                {
                    LetterState.Correct => new SolidColorBrush((Color)ColorConverter.ConvertFromString("#6AAA64")),
                    LetterState.Present => new SolidColorBrush((Color)ColorConverter.ConvertFromString("#B59F3B")),
                    _ => new SolidColorBrush((Color)ColorConverter.ConvertFromString("#3A3A3C"))
                };
                btn.Background = color;
                btn.Tag = state;
            }
        }

        #endregion

        #region Новая игра

        private async Task NewGameAsync()
        {
            try
            {
                // Удаляем старую игру на сервере, если она есть
                if (_api != null && !string.IsNullOrEmpty(_gameId))
                {
                    try
                    {
                        await _api.DeleteGameAsync(_gameId);
                    }
                    catch
                    {
                        // Игнорируем ошибки удаления — игра могла уже исчезнуть
                    }
                }

                // Сброс UI
                for (int r = 0; r < 6; r++)
                    for (int c = 0; c < 5; c++)
                    {
                        _tiles[r, c].Text = string.Empty;
                        _tileBorders[r, c].Background = Brushes.Transparent;
                        _tileBorders[r, c].BorderBrush = Brushes.DarkGray;
                        _tileBorders[r, c].RenderTransform = null;
                    }

                foreach (var btn in _keyButtons.Values)
                {
                    btn.Background = Brushes.Gray;
                    btn.Tag = null;
                }

                // Новая игра на сервере
                var game = await _api.StartGameAsync();
                _gameId = game.Id;
                _session = new GameSession(game.WordLength, game.MaxAttempts);

                Title = $"Wordle — игра {_gameId[..Math.Min(4, _gameId.Length)]}";
            }
            catch (Exception ex)
            {
                MessageBox.Show($"Не удалось начать новую игру: {ex.Message}");
            }
        }

        private void ShowToast(string message)
        {
            MessageBox.Show(message, "Wordle", MessageBoxButton.OK, MessageBoxImage.Information);
        }

        #endregion
    }
}