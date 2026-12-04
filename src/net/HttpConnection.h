#pragma once
// Одно TCP-соединение с клиентом. Читает байты, отдаёт их HTTP-парсеру,
// готовые запросы передаёт в WordleBackend, ответ пишет обратно в сокет.
// Никакой игровой логики здесь нет — только транспорт.

#include <QObject>
#include <QTimer>

#include "../http/HttpParser.h"

class QTcpSocket;

namespace wordle::app { class WordleBackend; }

class HttpConnection : public QObject {
    Q_OBJECT
public:
    HttpConnection(QTcpSocket* socket, wordle::app::WordleBackend& backend, QObject* parent = nullptr);

    // Немедленно оборвать соединение (при остановке сервера).
    void abort();

signals:
    void closed(HttpConnection* self);

private slots:
    void onReadyRead();
    void onDisconnected();
    void onIdleTimeout();

private:
    void send(const wordle::http::HttpResponse& response, bool keepAlive);

    QTcpSocket* socket_;
    wordle::app::WordleBackend& backend_;
    wordle::http::HttpParser parser_;
    QTimer idleTimer_;
};
