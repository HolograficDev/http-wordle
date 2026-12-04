#pragma once
// TCP-сервер на QTcpServer: принимает подключения и создаёт HttpConnection для каждого.

#include <QObject>
#include <QSet>
#include <QString>
#include <QTcpServer>

namespace wordle::app { class WordleBackend; }
class HttpConnection;

class TcpHttpServer : public QObject {
    Q_OBJECT
public:
    explicit TcpHttpServer(wordle::app::WordleBackend& backend, QObject* parent = nullptr);
    ~TcpHttpServer() override;

    bool start(quint16 port, QString* error = nullptr);  // слушает на всех интерфейсах
    void stop();
    bool isRunning() const { return server_.isListening(); }
    quint16 port() const { return server_.serverPort(); }
    int connectionCount() const { return connections_.size(); }

signals:
    void logMessage(const QString& text);
    void connectionCountChanged(int count);

private slots:
    void onNewConnection();
    void onConnectionClosed(HttpConnection* connection);

private:
    wordle::app::WordleBackend& backend_;
    QTcpServer server_;
    QSet<HttpConnection*> connections_;
};
