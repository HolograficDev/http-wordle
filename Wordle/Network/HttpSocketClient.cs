using System;
using System.Collections.Generic;
using System.Net;
using System.Net.Sockets;
using System.Text;
using System.Threading.Tasks;

namespace WordliClient.Network
{
    /// <summary>
    /// HTTP-клиент на сырых TCP-сокетах (System.Net.Sockets.Socket).
    /// Поддерживает keep-alive: одно соединение переиспользуется для нескольких запросов.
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

        public bool IsConnected => _socket?.Connected == true;

        public void Connect()
        {
            Disconnect();

            _socket = new Socket(AddressFamily.InterNetwork, SocketType.Stream, ProtocolType.Tcp);
            _socket.ReceiveTimeout = _timeoutMs;
            _socket.SendTimeout = _timeoutMs;

            var endpoint = new IPEndPoint(IPAddress.Parse(_host), _port);
            _socket.Connect(endpoint);
        }

        public void Disconnect()
        {
            if (_socket != null)
            {
                try
                {
                    // Graceful shutdown: запрещаем дальнейшую отправку и получение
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
        /// При разрыве соединения пытается переподключиться один раз.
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
                // Соединение разорвалось — переподключаемся и пробуем ещё раз
                Connect();
                await SendBytesAsync(requestBytes);
                var responseBytes = await ReceiveFullResponseAsync();
                return HttpResponse.Parse(responseBytes);
            }
        }

        private byte[] SerializeRequest(HttpRequest request)
        {
            var sb = new StringBuilder();
            sb.Append($"{request.Method} {request.Path} HTTP/1.1\r\n");
            sb.Append($"Host: {_host}:{_port}\r\n");
            sb.Append("Connection: keep-alive\r\n");
            sb.Append("Accept: application/json\r\n");

            if (request.Body != null && request.Body.Length > 0)
            {
                sb.Append("Content-Type: application/json; charset=utf-8\r\n");
                sb.Append($"Content-Length: {request.Body.Length}\r\n");
            }
            else
            {
                sb.Append("Content-Length: 0\r\n");
            }

            sb.Append("\r\n"); // конец заголовков

            var headerBytes = Encoding.UTF8.GetBytes(sb.ToString());

            if (request.Body != null && request.Body.Length > 0)
            {
                var result = new byte[headerBytes.Length + request.Body.Length];
                Buffer.BlockCopy(headerBytes, 0, result, 0, headerBytes.Length);
                Buffer.BlockCopy(request.Body, 0, result, headerBytes.Length, request.Body.Length);
                return result;
            }

            return headerBytes;
        }

        private async Task SendBytesAsync(byte[] data)
        {
            int sent = 0;
            while (sent < data.Length)
            {
                int n = await Task.Run(() =>
                    _socket.Send(data, sent, data.Length - sent, SocketFlags.None));
                if (n == 0)
                    throw new SocketException((int)SocketError.ConnectionAborted);
                sent += n;
            }
        }

        private async Task<byte[]> ReceiveFullResponseAsync()
        {
            var received = new List<byte>();
            var buffer = new byte[4096];

            while (true)
            {
                int n = await Task.Run(() =>
                {
                    try
                    {
                        return _socket.Receive(buffer, 0, buffer.Length, SocketFlags.None);
                    }
                    catch (SocketException ex) when (ex.SocketErrorCode == SocketError.TimedOut)
                    {
                        throw new TimeoutException("Превышено время ожидания ответа от сервера");
                    }
                });

                if (n == 0)
                {
                    // Сервер закрыл соединение. Если заголовки уже получены —
                    // считаем ответ полным (для ответов без Content-Length).
                    var raw = received.ToArray();
                    if (HasCompleteHeaders(raw))
                        return raw;
                    throw new SocketException((int)SocketError.ConnectionAborted);
                }

                received.AddRange(new ArraySegment<byte>(buffer, 0, n));

                if (IsCompleteHttpResponse(received.ToArray()))
                    break;
            }

            return received.ToArray();
        }

        private bool HasCompleteHeaders(byte[] raw)
        {
            var text = Encoding.ASCII.GetString(raw, 0, Math.Min(raw.Length, 8192));
            return text.IndexOf("\r\n\r\n") >= 0;
        }

        private bool IsCompleteHttpResponse(byte[] raw)
        {
            var text = Encoding.ASCII.GetString(raw, 0, Math.Min(raw.Length, 8192));

            int headerEnd = text.IndexOf("\r\n\r\n");
            if (headerEnd < 0) return false;

            var headers = text.Substring(0, headerEnd);
            int lineEnd = headers.IndexOf("\r\n");
            var firstLine = lineEnd >= 0 ? headers.Substring(0, lineEnd) : headers;

            // Определяем статус-код из первой строки "HTTP/1.1 204 No Content"
            int statusCode = 0;
            var statusParts = firstLine.Split(new[] { ' ' }, 3);
            if (statusParts.Length >= 2)
                int.TryParse(statusParts[1], out statusCode);

            // Для 1xx, 204, 304 тела нет по спецификации HTTP
            if (statusCode == 204 || statusCode == 304 ||
                (statusCode >= 100 && statusCode < 200))
            {
                return true;
            }

            // Ищем Content-Length
            foreach (var line in headers.Split(new[] { "\r\n" }, StringSplitOptions.None))
            {
                var parts = line.Split(new[] { ':' }, 2);
                if (parts.Length == 2 &&
                    parts[0].Trim().Equals("Content-Length", StringComparison.OrdinalIgnoreCase))
                {
                    if (int.TryParse(parts[1].Trim(), out int contentLength))
                    {
                        return raw.Length >= headerEnd + 4 + contentLength;
                    }
                }
            }

            // Chunked: ищем конечный маркер
            if (text.EndsWith("0\r\n\r\n"))
                return true;

            // Если заголовки есть, но Content-Length нет и не chunked —
            // считаем ответ полным только после закрытия соединения (n==0 в Receive).
            // Возвращаем false, чтобы клиент продолжал читать.
            return false;
        }

        public void Dispose()
        {
            Disconnect();
            GC.SuppressFinalize(this);
        }
    }

    public class HttpRequest
    {
        public string Method { get; set; }
        public string Path { get; set; }
        public byte[] Body { get; set; }
    }

    public class HttpResponse
    {
        public int StatusCode { get; set; }
        public string StatusMessage { get; set; }
        public Dictionary<string, string> Headers { get; set; }
            = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
        public byte[] Body { get; set; }

        public string BodyAsString =>
            Encoding.UTF8.GetString(Body ?? Array.Empty<byte>());

        public bool IsSuccess => StatusCode >= 200 && StatusCode < 300;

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

            // Заголовки
            int i = 1;
            while (i < lines.Length && !string.IsNullOrEmpty(lines[i]))
            {
                var parts = lines[i].Split(new[] { ':' }, 2);
                if (parts.Length == 2)
                    response.Headers[parts[0].Trim()] = parts[1].Trim();
                i++;
            }

            // Тело (после \r\n\r\n)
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