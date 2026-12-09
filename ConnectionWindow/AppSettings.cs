using System;
using System.IO;
using System.Text.Json;

namespace WordliClient
{
    public static class AppSettings
    {
        private static readonly string SettingsPath =
            Path.Combine(
                Environment.GetFolderPath(Environment.SpecialFolder.ApplicationData),
                "WordliClient",
                "settings.json");

        private static SettingsData _data;

        static AppSettings()
        {
            Load();
        }

        public static string ServerHost
        {
            get => _data.ServerHost;
            set { _data.ServerHost = value; Save(); }
        }

        public static int ServerPort
        {
            get => _data.ServerPort;
            set { _data.ServerPort = value; Save(); }
        }

        private static void Load()
        {
            try
            {
                if (File.Exists(SettingsPath))
                {
                    var json = File.ReadAllText(SettingsPath);
                    _data = JsonSerializer.Deserialize<SettingsData>(json)
                            ?? new SettingsData();
                }
                else
                {
                    _data = new SettingsData();
                }
            }
            catch
            {
                _data = new SettingsData();
            }
        }

        private static void Save()
        {
            try
            {
                var dir = Path.GetDirectoryName(SettingsPath);
                if (!Directory.Exists(dir))
                    Directory.CreateDirectory(dir);

                var json = JsonSerializer.Serialize(_data, new JsonSerializerOptions
                {
                    WriteIndented = true
                });
                File.WriteAllText(SettingsPath, json);
            }
            catch { /* игнорируем ошибки записи */ }
        }
    }

    public class SettingsData
    {
        public string ServerHost { get; set; } = "127.0.0.1";
        public int ServerPort { get; set; } = 8080;
    }
}