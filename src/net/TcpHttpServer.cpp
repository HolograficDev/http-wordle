#include "TcpHttpServer.h"

#include <QHostAddress>
#include <QTcpSocket>

#include "HttpConnection.h"

TcpHttpServer::TcpHttpServer(wordle::app::WordleBackend& backend, QObject* parent)
    : QObject(parent), backend_(backend) {
    connect(&server_, &QTcpServer::newConnection, this, &TcpHttpServer::onNewConnection);
}

TcpHttpServer::~TcpHttpServer() {
    stop();
}

bool TcpHttpServer::start(quint16 port, QString* error) {
    if (server_.isListening()) return true;
    if (!server_.listen(QHostAddress::Any, port)) {
        if (error) *error = server_.errorString();
        return false;
    }
    emit logMessage(QStringLiteral("Сервер запущен, порт %1").arg(server_.serverPort()));
    return true;
}

void TcpHttpServer::stop() {
    if (!server_.isListening() && connections_.isEmpty()) return;
    server_.close();

    const QSet<HttpConnection*> copy = connections_;
    connections_.clear();
    for (HttpConnection* c : copy) {
        c->abort();
        delete c;
    }
    emit connectionCountChanged(0);
    emit logMessage(QStringLiteral("Сервер остановлен"));
}

void TcpHttpServer::onNewConnection() {
    while (server_.hasPendingConnections()) {
        QTcpSocket* socket = server_.nextPendingConnection();
        auto* connection = new HttpConnection(socket, backend_, this);
        connections_.insert(connection);
        connect(connection, &HttpConnection::closed, this, &TcpHttpServer::onConnectionClosed);
    }
    emit connectionCountChanged(connections_.size());
}

void TcpHttpServer::onConnectionClosed(HttpConnection* connection) {
    connections_.remove(connection);
    emit connectionCountChanged(connections_.size());
}
