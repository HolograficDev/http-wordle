#include "HttpConnection.h"

#include <QTcpSocket>

#include "../app/WordleBackend.h"

namespace {
constexpr int kIdleTimeoutMs = 30 * 1000;  // закрываем соединение, если клиент молчит 30 секунд
}

HttpConnection::HttpConnection(QTcpSocket* socket, wordle::app::WordleBackend& backend, QObject* parent)
    : QObject(parent), socket_(socket), backend_(backend) {
    socket_->setParent(this);  // сокет умрёт вместе с соединением
    connect(socket_, &QTcpSocket::readyRead, this, &HttpConnection::onReadyRead);
    connect(socket_, &QTcpSocket::disconnected, this, &HttpConnection::onDisconnected);

    idleTimer_.setSingleShot(true);
    idleTimer_.setInterval(kIdleTimeoutMs);
    connect(&idleTimer_, &QTimer::timeout, this, &HttpConnection::onIdleTimeout);
    idleTimer_.start();
}

void HttpConnection::onReadyRead() {
    idleTimer_.start();
    const QByteArray data = socket_->readAll();

    using State = wordle::http::HttpParser::State;
    State state = parser_.feed(data.constData(), static_cast<size_t>(data.size()));

    // В одном пакете может прийти несколько запросов подряд (pipelining) — обрабатываем все.
    while (true) {
        if (state == State::Error) {
            send(backend_.parseError(parser_.errorStatus(), parser_.errorMessage()), false);
            return;
        }
        if (state != State::Complete) return;  // ждём остальные байты

        wordle::http::HttpRequest request = parser_.takeRequest();
        const bool keepAlive = request.keepAlive();
        send(backend_.handle(request), keepAlive);
        if (!keepAlive) return;
        state = parser_.poll();
    }
}

void HttpConnection::send(const wordle::http::HttpResponse& response, bool keepAlive) {
    const std::string bytes = response.serialize(keepAlive);
    socket_->write(bytes.data(), static_cast<qint64>(bytes.size()));
    if (!keepAlive) socket_->disconnectFromHost();  // закроется после отправки буфера
}

void HttpConnection::onIdleTimeout() {
    socket_->disconnectFromHost();
    if (socket_->state() == QAbstractSocket::UnconnectedState) onDisconnected();
}

void HttpConnection::abort() {
    disconnect(socket_, nullptr, this, nullptr);
    socket_->abort();
}

void HttpConnection::onDisconnected() {
    emit closed(this);
    deleteLater();
}
