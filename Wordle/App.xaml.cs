using System;
using System.Windows;
using wordleClient;
using WordleClient;

namespace Wordle
{
    public partial class App : Application
    {
        private void Application_Startup(object sender, StartupEventArgs e)
        {
            try
            {
                var connectWindow = new ConnectionWindow();

                if (connectWindow.ShowDialog() == true)
                {
                    var mainWindow = new MainWindow(
                        connectWindow.Host,
                        connectWindow.Port);
                    mainWindow.Show();
                }
                else
                {
                    Shutdown();
                }
            }
            catch (Exception ex)
            {
                MessageBox.Show(
                    $"Ошибка при старте:\n{ex.Message}\n\n{ex.StackTrace}",
                    "Критическая ошибка",
                    MessageBoxButton.OK, MessageBoxImage.Error);
                Shutdown();
            }
        }
    }
}