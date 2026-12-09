using System;
using System.Collections.Generic;
using System.Net;
using System.Net.Sockets;
using System.Text;
using System.Threading.Tasks;

namespace WordleClient.Network
{
    /// <summary>
    /// HTTP-клиент, реализованный на сырых TCP-сокетах (System.Net.Sockets.Socket).
    /// 
    /// Поддерживает keep-alive: одно TCP-соединение переиспользуется для нескольких
    /// HTTP-запросов, что снижает накладные расходы на установление соединения.
    /// </summary>
    public class HttpSocketClient : IDisposable
    {
        private Socket _socket;
        private readonly string _host;
        private readonly int _port;
        private readonly int _timeoutMs;

        public HttpSocketClient(string host, int port, int timeoutMs = 10000)
        {
            _host = host;
            _port = port;
            _timeoutMs = timeoutMs;
        }

        /// <summary>
        /// Проверяет, установлено ли TCP-соединение.
        /// </summary>
        public bool IsConnected => _socket?.Connected == true;

        /// <summary>
        /// Устанавливает TCP-соединение с сервером.
        /// Если соединение уже есть — сначала закрывает его (Disconnect).
        /// </summary>
        public void Connect()
        {
            Disconnect();

            // Создаём TCP-сокет (AddressFamily.InterNetwork = IPv4)
            _socket = new Socket(AddressFamily.InterNetwork, SocketType.Stream, ProtocolType.Tcp);

            // Таймауты на операции чтения/записи (в миллисекундах)
            // Если сервер не отвечает в течение этого времени — будет SocketException
            _socket.ReceiveTimeout = _timeoutMs;
            _socket.SendTimeout = _timeoutMs;

            // Адрес сервера (IP + порт)
            var endpoint = new IPEndPoint(IPAddress.Parse(_host), _port);

            // Устанавливаем соединение (трёхстороннее рукопожатие TCP)
            _socket.Connect(endpoint);
        }

        /// <summary>
        /// Закрывает TCP-соединение.
        /// </summary>
        public void Disconnect()
        {
            if (_socket != null)
            {
                try
                {
                    // SocketShutdown.Both — запрещаем и отправку, и получение данных.
                    // Это отправляет FIN-пакет серверу (корректное завершение TCP-соединения).
                    _socket.Shutdown(SocketShutdown.Both);
                }
                catch { }

                try
                {
                    _socket.Close();
                }
                catch { }

                _socket = null;
            }
        }

        /// <summary>
        /// Отправляет HTTP-запрос и возвращает разобранный ответ.
        /// 
        /// Алгоритм:
        /// 1. Если нет соединения — устанавливаем.
        /// 2. Сериализуем HttpRequest в байты (текст HTTP/1.1 + тело).
        /// 3. Отправляем байты через сокет.
        /// 4. Читаем ответ до тех пор, пока не получим полный HTTP-ответ.
        /// 5. Парсим ответ (статус, заголовки, тело).
        /// 
        /// </summary>
        public async Task<HttpResponse> SendAsync(HttpRequest request)
        {
            if (!IsConnected) Connect();

            var requestBytes = SerializeRequest(request);

            try
            {
                await SendBytesAsync(requestBytes);
                var responseBytes = await ReceiveFullResponseAsync();
                return HttpResponse.Parse(responseBytes);
            }
            catch (SocketException)
            {
                // Соединение разорвалось (например, сервер закрыл его по таймауту 30 секунд).
                // Переподключаемся и повторяем запрос.
                Connect();
                await SendBytesAsync(requestBytes);
                var responseBytes = await ReceiveFullResponseAsync();
                return HttpResponse.Parse(responseBytes);
            }
        }

        /// <summary>
        /// Формирует байты HTTP-запроса в формате HTTP/1.1.
        /// 
        /// Формат запроса:
        /// POST /api/games/abc/guesses HTTP/1.1\r\n
        /// Host: 127.0.0.1:8080\r\n
        /// Connection: keep-alive\r\n
        /// Accept: application/json\r\n
        /// Content-Type: application/json; charset=utf-8\r\n
        /// Content-Length: 16\r\n
        /// \r\n
        /// {"word":"арбуз"}
        /// 
        /// \r\n — разделитель строк в HTTP (CRLF).
        /// Пустая строка \r\n отделяет заголовки от тела.
        /// </summary>
        private byte[] SerializeRequest(HttpRequest request)
        {
            var sb = new StringBuilder();

            // Строка запроса: метод + путь + версия HTTP
            sb.Append($"{request.Method} {request.Path} HTTP/1.1\r\n");

            // Заголовок Host — обязателен в HTTP/1.1
            sb.Append($"Host: {_host}:{_port}\r\n");

            // Keep-alive: просим сервер не закрывать соединение после ответа
            sb.Append("Connection: keep-alive\r\n");

            // Говорим серверу, что хотим получить JSON
            sb.Append("Accept: application/json\r\n");

            if (request.Body != null && request.Body.Length > 0)
            {
                // Если есть тело — указываем тип контента и его длину
                sb.Append("Content-Type: application/json; charset=utf-8\r\n");
                sb.Append($"Content-Length: {request.Body.Length}\r\n");
            }
            else
            {
                // Если тела нет — Content-Length: 0
                sb.Append("Content-Length: 0\r\n");
            }

            // Пустая строка — конец заголовков
            sb.Append("\r\n");

            var headerBytes = Encoding.UTF8.GetBytes(sb.ToString());

            if (request.Body != null && request.Body.Length > 0)
            {
                // Копируем заголовки + тело в один массив байт
                var result = new byte[headerBytes.Length + request.Body.Length];
                Buffer.BlockCopy(headerBytes, 0, result, 0, headerBytes.Length);
                Buffer.BlockCopy(request.Body, 0, result, headerBytes.Length, request.Body.Length);
                return result;
            }

            return headerBytes;
        }

        /// <summary>
        /// Отправляет байты через сокет.
        /// 
        /// Метод Send может отправить не все байты за один вызов (особенно для больших данных).
        /// Поэтому используем цикл: отправляем порциями, пока не отправим всё.
        /// 
        /// Если Send вернул 0 — соединение разорвано.
        /// </summary>
        private async Task SendBytesAsync(byte[] data)
        {
            int sent = 0;
            while (sent < data.Length)
            {
                // Task.Run — чтобы не блокировать UI-поток (WPF)
                int n = await Task.Run(() =>
                    _socket.Send(data, sent, data.Length - sent, SocketFlags.None));

                if (n == 0)
                    throw new SocketException((int)SocketError.ConnectionAborted);

                sent += n;
            }
        }

        /// <summary>
        /// Читает полный HTTP-ответ из сокета.
        /// 
        /// Проблема: TCP — потоковый протокол. Данные могут приходить частями.
        /// Нужно понять, когда ответ получен полностью.
        /// 
        /// Способы определения полноты ответа:
        /// 1. Заголовок Content-Length — читаем, пока не получим указанное число байт тела.
        /// 2. Статусы 204, 304, 1xx — тела нет по спецификации HTTP, ответ полный после заголовков.
        /// 3. Transfer-Encoding: chunked — читаем до маркера "0\r\n\r\n" (не реализовано, сервер не использует).
        /// 4. Сервер закрыл соединение (Receive вернул 0) — если заголовки уже получены, считаем ответ полным.
        /// 
        /// Цикл: читаем порциями по 4096 байт, пока не определим полноту ответа.
        /// </summary>
        private async Task<byte[]> ReceiveFullResponseAsync()
        {
            var received = new List<byte>();
            var buffer = new byte[4096];

            while (true)
            {
                // Читаем порцию данных из сокета
                int n = await Task.Run(() =>
                {
                    try
                    {
                        return _socket.Receive(buffer, 0, buffer.Length, SocketFlags.None);
                    }
                    catch (SocketException ex) when (ex.SocketErrorCode == SocketError.TimedOut)
                    {
                        // Таймаут: сервер не отвечает в течение ReceiveTimeout
                        throw new TimeoutException("Превышено время ожидания ответа от сервера");
                    }
                });

                if (n == 0)
                {
                    // Сервер закрыл соединение (отправил FIN).
                    // Если заголовки уже получены — считаем ответ полным (для ответов без Content-Length).
                    var raw = received.ToArray();
                    if (HasCompleteHeaders(raw))
                        return raw;

                    throw new SocketException((int)SocketError.ConnectionAborted);
                }

                // Добавляем прочитанные байты в буфер
                received.AddRange(new ArraySegment<byte>(buffer, 0, n));

                // Проверяем, получен ли ответ полностью
                if (IsCompleteHttpResponse(received.ToArray()))
                    break;
            }

            return received.ToArray();
        }

        /// <summary>
        /// Проверяет, получены ли заголовки HTTP-ответа полностью.
        /// Заголовки заканчиваются последовательностью \r\n\r\n.
        /// </summary>
        private bool HasCompleteHeaders(byte[] raw)
        {
            var text = Encoding.ASCII.GetString(raw, 0, Math.Min(raw.Length, 8192));
            return text.IndexOf("\r\n\r\n") >= 0;
        }

        /// <summary>
        /// Определяет, получен ли HTTP-ответ полностью.
        /// 
        /// Алгоритм:
        /// 1. Находим конец заголовков (\r\n\r\n).
        /// 2. Парсим статус-код из первой строки (например, "HTTP/1.1 200 OK" → 200).
        /// 3. Для статусов 204, 304, 1xx — тела нет, ответ полный.
        /// 4. Ищем заголовок Content-Length — если найден, проверяем, что получено достаточно байт.
        /// 5. Для chunked — ищем маркер конца "0\r\n\r\n" (не используется сервером).
        /// </summary>
        private bool IsCompleteHttpResponse(byte[] raw)
        {
            // Берём первые 8192 байт для анализа (этого достаточно для заголовков)
            var text = Encoding.ASCII.GetString(raw, 0, Math.Min(raw.Length, 8192));

            // Находим конец заголовков
            int headerEnd = text.IndexOf("\r\n\r\n");
            if (headerEnd < 0) return false; // заголовки ещё не получены полностью

            var headers = text.Substring(0, headerEnd);

            // Первая строка заголовков: "HTTP/1.1 200 OK"
            int lineEnd = headers.IndexOf("\r\n");
            var firstLine = lineEnd >= 0 ? headers.Substring(0, lineEnd) : headers;

            // Парсим статус-код
            int statusCode = 0;
            var statusParts = firstLine.Split(new[] { ' ' }, 3);
            if (statusParts.Length >= 2)
                int.TryParse(statusParts[1], out statusCode);

            // Для статусов 204 (No Content), 304 (Not Modified), 1xx (Informational)
            // тела нет по спецификации HTTP — ответ полный после заголовков
            if (statusCode == 204 || statusCode == 304 ||
                (statusCode >= 100 && statusCode < 200))
            {
                return true;
            }

            // Ищем заголовок Content-Length
            foreach (var line in headers.Split(new[] { "\r\n" }, StringSplitOptions.None))
            {
                var parts = line.Split(new[] { ':' }, 2);
                if (parts.Length == 2 &&
                    parts[0].Trim().Equals("Content-Length", StringComparison.OrdinalIgnoreCase))
                {
                    if (int.TryParse(parts[1].Trim(), out int contentLength))
                    {
                        // Проверяем, что получили все байты: заголовки + 4 байта \r\n\r\n + тело
                        return raw.Length >= headerEnd + 4 + contentLength;
                    }
                }
            }

            // Chunked transfer encoding: ищем конечный маркер "0\r\n\r\n"
            // (сервер Wordle не использует chunked, но для полноты реализации)
            if (text.EndsWith("0\r\n\r\n"))
                return true;

            // Если заголовки есть, но Content-Length нет и не chunked —
            // продолжаем читать (ответ полный только после закрытия соединения).
            return false;
        }

        /// <summary>
        /// Освобождает ресурсы (закрывает сокет).
        /// Вызывается автоматически при использовании using или вручную.
        /// </summary>
        public void Dispose()
        {
            Disconnect();
            GC.SuppressFinalize(this); // сообщаем GC, что финализатор не нужен
        }
    }

    /// <summary>
    /// Структура HTTP-запроса.
    /// Method: GET, POST, DELETE и т.д.
    /// Path: путь ресурса (например, "/api/games")
    /// Body: тело запроса в байтах (для POST/PUT)
    /// </summary>
    public class HttpRequest
    {
        public string Method { get; set; }
        public string Path { get; set; }
        public byte[] Body { get; set; }
    }

    /// <summary>
    /// Структура HTTP-ответа.
    /// StatusCode: 200, 404, 500 и т.д.
    /// StatusMessage: "OK", "Not Found" и т.д.
    /// Headers: словарь заголовков (регистронезависимый)
    /// Body: тело ответа в байтах
    /// </summary>
    public class HttpResponse
    {
        public int StatusCode { get; set; }
        public string StatusMessage { get; set; }
        public Dictionary<string, string> Headers { get; set; }
            = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
        public byte[] Body { get; set; }

        /// <summary>
        /// Тело ответа как строка UTF-8.
        /// </summary>
        public string BodyAsString =>
            Encoding.UTF8.GetString(Body ?? Array.Empty<byte>());

        /// <summary>
        /// Проверяет, является ли ответ успешным (2xx).
        /// </summary>
        public bool IsSuccess => StatusCode >= 200 && StatusCode < 300;

        /// <summary>
        /// Парсит сырые байты HTTP-ответа в структуру HttpResponse.
        /// 
        /// Формат ответа:
        /// HTTP/1.1 200 OK\r\n
        /// Content-Type: application/json\r\n
        /// Content-Length: 123\r\n
        /// \r\n
        /// {"id":"abc","status":"in_progress",...}
        /// </summary>
        public static HttpResponse Parse(byte[] raw)
        {
            var text = Encoding.UTF8.GetString(raw);
            var lines = text.Split(new[] { "\r\n" }, StringSplitOptions.None);

            // Первая строка: "HTTP/1.1 200 OK"
            var statusParts = lines[0].Split(new[] { ' ' }, 3);
            var response = new HttpResponse
            {
                StatusCode = int.Parse(statusParts[1]),
                StatusMessage = statusParts.Length > 2 ? statusParts[2] : ""
            };

            // Парсим заголовки (до пустой строки)
            int i = 1;
            while (i < lines.Length && !string.IsNullOrEmpty(lines[i]))
            {
                var parts = lines[i].Split(new[] { ':' }, 2);
                if (parts.Length == 2)
                    response.Headers[parts[0].Trim()] = parts[1].Trim();
                i++;
            }

            // Тело ответа (после \r\n\r\n)
            int headerEnd = text.IndexOf("\r\n\r\n");
            if (headerEnd >= 0)
            {
                var bodyStart = headerEnd + 4;
                response.Body = new byte[raw.Length - bodyStart];
                Buffer.BlockCopy(raw, bodyStart, response.Body, 0, response.Body.Length);
            }
            else
            {
                response.Body = Array.Empty<byte>();
            }

            return response;
        }
    }
}