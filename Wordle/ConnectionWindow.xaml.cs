using System;
using System.Text.RegularExpressions;
using System.Threading.Tasks;
using System.Windows;
using System.Windows.Input;
using WordleClient.Network;

namespace wordleClient
{
    public partial class ConnectionWindow : Window
    {
        public string Host { get; private set; } = "127.0.0.1";
        public int Port { get; private set; } = 8080;

        public ConnectionWindow()
        {
            InitializeComponent();
            HostBox.Text = AppSettings.ServerHost;
            PortBox.Text = AppSettings.ServerPort.ToString();
        }

        private void PortBox_PreviewTextInput(object sender, TextCompositionEventArgs e)
        {
            e.Handled = !Regex.IsMatch(e.Text, "^[0-9]+$");
        }

        private void Window_KeyDown(object sender, KeyEventArgs e)
        {
            if (e.Key == Key.Enter) Connect_Click(this, null);
            if (e.Key == Key.Escape) Cancel_Click(this, null);
        }

        private async void Connect_Click(object sender, RoutedEventArgs e)
        {
            var host = HostBox.Text.Trim();
            if (string.IsNullOrEmpty(host))
            {
                ShowStatus("Введите адрес сервера", isError: true);
                return;
            }

            if (!int.TryParse(PortBox.Text.Trim(), out int port) || port < 1 || port > 65535)
            {
                ShowStatus("Порт должен быть числом от 1 до 65535", isError: true);
                return;
            }

            AppSettings.ServerHost = host;
            AppSettings.ServerPort = port;

            ConnectBtn.IsEnabled = false;
            ShowStatus("Подключение...", isError: false);

            try
            {
                using var client = new WordleApiClient(host, port);
                var health = await Task.Run(() =>
                {
                    var socket = new HttpSocketClient(host, port, timeoutMs: 5000);
                    socket.Connect();
                    var resp = socket.SendAsync(new HttpRequest
                    {
                        Method = "GET",
                        Path = "/api/health"
                    }).GetAwaiter().GetResult();
                    socket.Dispose();
                    return resp;
                });

                if (health.IsSuccess)
                {
                    Host = host;
                    Port = port;
                    DialogResult = true;
                    Close();
                }
                else
                {
                    ShowStatus($"Сервер ответил ошибкой: {health.StatusCode}", isError: true);
                }
            }
            catch (TimeoutException)
            {
                ShowStatus("Превышено время ожидания. Проверьте адрес и порт.", isError: true);
            }
            catch (Exception ex)
            {
                ShowStatus($"Не удалось подключиться: {ex.Message}", isError: true);
            }
            finally
            {
                ConnectBtn.IsEnabled = true;
            }
        }

        private void Cancel_Click(object sender, RoutedEventArgs e)
        {
            DialogResult = false;
            Close();
        }

        private void ShowStatus(string message, bool isError)
        {
            StatusText.Text = message;
            StatusText.Foreground = isError
                ? System.Windows.Media.Brushes.IndianRed
                : System.Windows.Media.Brushes.LightGreen;
        }
    }
}